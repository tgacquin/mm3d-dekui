// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include "mm3d/atlas_render.h"
#include "mm3d/diagnostics.h"
#include "mm3d/keyboard_texture.h"
#include "mm3d/camera_live.h"
#include "mm3d/pause_control.h"
#include "mm3d/pause_quit.h"
#include "mm3d/native_menu_rate.h"
#include "mm3d/native_inventory.h"
#include "mm3d/draw_probe.h"
#include "mm3d/settings.h"
#include "mm3d/classic_boss_warps.h"
#include "mm3d/restoration_presets.h"
#include "mm3d/difficulty_presets.h"
#include "mm3d/hud_preset.h"
#include "mm3d/layout_units.h"
#include "mm3d/game_folder.h"
#include "mm3d/notebook_paths.h"
#include "mm3d/widescreen.h"
#include "mm3d/trace.h"
#include "mm3d/camera_writer.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
static void Require(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

static void DifficultyPresetChecks() {
    namespace P = MM3D::DifficultyPresets;
    const auto& [defaults, hero] = P::Choices;
    MM3D::Settings profile;
    Require(P::Current(profile.difficulty) == &defaults, "fresh difficulty is Default");
    Require(std::string_view(defaults.name) == "Default", "Default is the difficulty reset");
    for (bool gilded : {false, true}) {
        for (bool fairy : {false, true}) {
            profile.difficulty.weaker_gilded_sword = gilded;
            profile.difficulty.weaker_great_fairy_sword = fairy;
            MM3D::Settings loaded;
            Require(loaded.Load(profile.Values()) && loaded.difficulty == profile.difficulty,
                    "sword damage choices persist independently");
            Require(P::Current(loaded.difficulty) == (gilded || fairy ? nullptr : &defaults),
                    "sword damage changes show Custom");
        }
    }
    auto expected = defaults.settings;
    expected.damage_multiplier = 2;
    expected.heart_drop_rate = 0;
    Require(hero.settings == expected, "Hero changes only damage and heart drops");

    // Older profiles store the individual options, including those of retired presets.
    const auto check_custom = [&](const MM3D::DifficultySettings& options) {
        profile.difficulty = options;
        MM3D::Settings restored;
        Require(restored.Load(profile.Values()) && restored.difficulty == options &&
                !P::Current(restored.difficulty), "retired preset keeps its settings as Custom");
    };
    expected.damage_multiplier = 4;
    expected.weaker_enhanced_defense = true;
    expected.quick_spin_magic_units = 4;
    expected.magic_consumption_multiplier = 1.25f;
    expected.red_potion_hearts = expected.blue_potion_hearts = 5;
    expected.bottled_fairy_hearts = expected.temple_fairy_hearts = 1;
    expected.disable_fairy_drops = true;
    expected.rupee_drop_rate = 3;
    expected.special_rupee_drop_rate = 2;
    expected.limit_repeat_chest_rupees = expected.reduce_curiosity_payouts = true;
    expected.reduce_light_arrow_rewards = expected.lose_rupees_on_death = true;
    expected.double_prices = true;
    expected.harder_minigames.SetEnabled(true);
    check_custom(expected);

    expected.quick_spin_magic_units = 2;
    expected.boss_damage_multiplier = 6;
    expected.world_ends_on_death = expected.fast_time = true;
    expected.red_potion_hearts = expected.blue_potion_hearts = 3;
    expected.temple_fairy_hearts = 0;
    expected.magic_drop_rate = expected.ammo_drop_rate = 5;
    expected.special_rupee_drop_rate = 1;
    check_custom(expected);

    profile.classic_bank = profile.fast_target_recenter = true;
    for (const auto& preset : P::Choices) {
        Require(!preset.settings.weaker_gilded_sword && !preset.settings.weaker_great_fairy_sword,
                "presets keep normal sword damage");
        profile.difficulty = preset.settings;
        MM3D::Settings loaded;
        Require(loaded.Load(profile.Values()) && P::Current(loaded.difficulty) == &preset,
                "difficulty preset recognized after reload");
        loaded.difficulty.damage_multiplier = 7;
        Require(!P::Current(loaded.difficulty), "manual difficulty shows Custom");
        loaded.difficulty.damage_multiplier = preset.settings.damage_multiplier;
        Require(P::Current(loaded.difficulty) == &preset, "matching settings restore preset label");
    }
    profile.difficulty = defaults.settings;
    Require(profile.difficulty == MM3D::DifficultySettings{} && profile.classic_bank &&
            profile.fast_target_recenter, "Default clears difficulty without changing other tabs");
}

static void BannerDarknessChecks() {
    namespace H = MM3D::HudAdjustments;
    MM3D::Settings profile;
    QJsonObject legacy{{"version", 1}, {"banner_0_brightness", .64}, {"banner_1_brightness", .64},
                       {"player_hud_banner_darkness", 0}};
    const auto brightness = [&](unsigned i) {
        return H::BannerBrightness(profile.player_hud.banner_darkness, profile.banners.parts[i].brightness);
    };
    Require(profile.Load(legacy) && brightness(0) == .64f && brightness(1) == .64f,
            "both unchanged banners retain 36% darkness");
    Require(profile.player_hud.time_banner_height == .88f && profile.player_hud.time_banner_text_scale == .95f,
            "missing day/night settings use the release dimensions");
    legacy["player_hud_banner_darkness"] = .5;
    legacy["banner_1_brightness"] = .8;
    Require(profile.Load(legacy) && std::abs(brightness(0) - .32f) < .0001f && brightness(1) == brightness(0),
            "legacy location adjustment applies to both banners");
    legacy = profile.Values();
    legacy["player_hud_location_banner_darkness"] = 1.;
    legacy["player_hud_time_banner_darkness"] = 0.;
    Require(profile.Load(legacy) && brightness(0) == 1.f && brightness(1) == 1.f,
            "explicit day/night zero takes precedence over old location darkness");
    for (float darkness : {0.f, .4f, 1.f}) {
        profile.player_hud.banner_darkness = darkness;
        const auto values = profile.Values();
        Require(values["player_hud_location_banner_darkness"] == values["player_hud_time_banner_darkness"] &&
                profile.Load(values) && brightness(0) == 1.f - darkness && brightness(1) == brightness(0),
                "both banners retain shared darkness");
    }
    H::Reset(profile.player_hud, true);
    Require(brightness(0) == .64f && brightness(1) == .8f, "reset follows authored colors");
}

static void FileParticleColorChecks() {
    namespace F=MM3D::FileParticles;
    F::Settings settings;
    F::Animation animation;
    MM3D::Atlas::Uniforms uniforms;
    const auto& colors=uniforms.hud.colors;
    auto secondary=settings;
    auto& layer=uniforms.secondary_particles;
    animation.Prepare(layer.regions,layer,secondary,400.f,F::MaxParticles);
    animation.Prepare(uniforms.regions,uniforms.hud,settings,400.f);
    Require(layer.regions!=uniforms.regions,"second layer uses independent trajectories");
    // Both 32-bit halves must survive, including index 63. The light halo
    // crosses tile edges even when the particle center is outside the view.
    MM3D::Atlas::Uniforms edge;
    edge.hud.meter={64,400,0,1};
    edge.hud.softness[0]=1;
    edge.regions[32]={-2,30,1,1};
    edge.regions[63]={100,120,1,1};
    edge.secondary_particles.meter={64,400,1,0};
    edge.secondary_particles.regions[63]={100,120,1,1};
    edge.BuildParticleGrid();
    Require((edge.particle_columns[0][1]&edge.particle_rows[0][1])==1u,
            "visible halo from an offscreen particle");
    for(unsigned row:{3u,4u})for(unsigned col:{2u,3u})for(unsigned word:{1u,3u})
        Require((edge.particle_columns[col][word]&edge.particle_rows[row][word])==0x80000000u,
                "highest index in both layers spans every adjacent tile");
    edge.secondary_particles.meter[0]=0;
    edge.BuildParticleGrid();
    Require(edge.particle_columns[3][3]==0,"disabled layer clears prior cell masks");
    secondary=F::SecondaryDefaults;
    animation.Prepare(layer.regions,layer,secondary,400.f,F::MaxParticles);
    Require(layer.meter[0]==0 && uniforms.hud.meter[0]==24,"second layer can be disabled independently");
    settings.enabled=false;
    secondary.enabled=true;
    animation.Prepare(layer.regions,layer,secondary,400.f,F::MaxParticles);
    animation.Prepare(uniforms.regions,uniforms.hud,settings,400.f);
    Require(layer.meter[0]==18 && layer.colors[0][2]==secondary.color[2] && uniforms.hud.meter[0]==0,
            "secondary particles also draw alone");
    settings.enabled=true;
    animation.Prepare(uniforms.regions,uniforms.hud,settings,400.f);
    for(unsigned i=0;i<F::Palette.size();++i)
        Require(std::equal(F::Palette[i].begin(),F::Palette[i].end(),colors[i].begin()),"stock particle colors");
    settings.custom_color=true;
    settings.color={1.f,0.f,.63f};
    animation.Prepare(uniforms.regions,uniforms.hud,settings,400.f);
    Require(colors[0]==std::array<float,4>{1.f,0.f,.63f,1.f},"particle picker sets base color");
    Require(colors[0]!=colors[1] && colors[0]!=colors[2] && colors[1]!=colors[2],"distinct particle tints");
    for(unsigned i=0;i<3;++i)
        Require(colors[i][0]>colors[i][2] && colors[i][2]>colors[i][1],"pink particle variants stay pink");
    settings.variations=false;
    animation.Prepare(uniforms.regions,uniforms.hud,settings,400.f);
    Require(uniforms.hud.softness[1]==0 && colors[0][2]==.63f,"uniform particles use the chosen color");
}
struct LayoutMemory {
    using U32=std::uint32_t;
    std::map<U32,U32> words;
    std::optional<U32> Read(U32 at) const {
        auto it=words.find(at);if(it==words.end())return {};return it->second;
    }
    void Write(U32 at,U32 value){words.at(at)=value;}
};
static void FileSongChecks() {
    using U32=std::uint32_t;
    LayoutMemory m;
    MM3D::NativeInventory::Hook hook;
    constexpr U32 layout=0x100000,list=0x200000,pane=0x300000,geo=0x400000;
    m.words[layout+0x154]=list;m.words[layout+0x158]=1;
    m.words[list]=pane;m.words[pane+0x28]=geo;m.words[geo+4]=6;
    const auto bits=[](float f){return std::bit_cast<U32>(f);};
    m.words[geo+0x20]=m.words[geo+0x24]=bits(16);
    m.words[geo+0x30]=bits(16.f/512);m.words[geo+0x34]=bits(16.f/256);
    m.words[geo+0x2c]=bits(196.f/256);
    const auto check=[&](unsigned height,float x,float top,float bottom){
        MM3D::HudSampling::file_art_height=height;
        m.words[geo+0x28]=bits(x/512);
        const auto original=m.words;
        hook.frames.emplace_back();
        hook.InsetFileSprites(m,layout,true);
        Require(m.Read(geo+0x2c)==bits((196+top)/256) &&
                m.Read(geo+0x34)==bits((16-top-bottom)/256),"file note vertical sampling");
        Require(m.Read(geo+0x28)==bits((x+.5f)/512) && m.Read(geo+0x30)==bits(15.f/512),
                "file note horizontal sampling unchanged");
        hook.End(m);
        Require(m.words==original,"file sprite UVs restored after draw");
    };
    check(2048,96,.5f/8,1.5f/8);
    check(2048,112,.5f,.5f);
    check(1024,96,.5f/4,1.5f/4);
    check(256,96,.5f,.5f);
}
static void TextboxIndicatorChecks() {
    namespace I=MM3D::TextboxIndicator;
    using U32=I::U32;
    LayoutMemory m;
    constexpr U32 window=0x100000,icon=0x200000,art=0x300000,game=0x400000;
    auto bits=[](float f){return std::bit_cast<U32>(f);};
    for(U32 node:{icon,art}) {
        for(unsigned i=0;i<20;++i)m.words[node+0x8c+4*i]=0;
        m.words[node+0x98]=m.words[node+0x9c]=bits(1);
        m.words[node+0xd4]=1;
    }
    I::State state;I::Options opts;opts.stable=true;opts.stable_y=-2;I::Set(opts);
    m.words[0x6b3724]=window;m.words[window+0x310]=art;m.words[art+8]=icon;
    m.words[window+0x444]=game;m.words[game+0x148]=12;
    m.words[window+0x3dc]=4;m.words[window+0x3f4]=10;m.words[window+0x404]=0;
    m.words[art+0x134]=bits(.8f);
    const auto draw=[&](int time,float expected_y,float sx,float sy,float opacity) {
        const auto native=m.words;I::Draw undo;
        state.Prepare(m,undo,window,icon,art,time,12,5);
        Require(m.words.at(icon+0x90)==bits(expected_y),"stable-only Y and general offset");
        Require(std::abs(std::bit_cast<float>(m.words.at(icon+0x98))-sx)<.0001f&&
            std::abs(std::bit_cast<float>(m.words.at(icon+0x9c))-sy)<.0001f,"advance spring scale");
        undo.Restore(m);
        Require(m.words==native,"restore icon after calculating its pose");
        I::RenderEdits render;
        state.Render(m,render,window,time);
        const bool visible=(m.words.at(icon+0xd4)&1)&&(m.words.at(art+0xd4)&1);
        const float actual=visible?std::bit_cast<float>(m.words.at(art+0x134)):0.f;
        Require(std::abs(actual-opacity)<.0001f,"native draw-time indicator visibility and alpha");
        render.Restore(m);
        Require(m.words==native,"restore native visibility and opacity after drawing");
    };
    const float base=opts.scale;
    for(int y:{3,4,5}) {
        m.words[icon+0x90]=bits(float(y));draw((y-3)*40000,6,base,base,(y-3)*.4f);
    }
    state.Press(window,100000,opts);
    ++m.words[window+0x404];m.words[window+0x3dc]=3;
    m.words[icon+0xd4]=m.words[art+0xd4]=0;
    draw(145000,6,base*opts.small,base*opts.small,.8f);
    draw(217000,6,base,base*opts.big,.8f);
    draw(280000,6,base,base,.8f);
    draw(320000,6,base,base,.4f);
    draw(360000,6,base,base,0);
    m.words[window+0x3dc]=5;m.words[icon+0xd4]=m.words[art+0xd4]=1;
    draw(400000,6,base,base,0);draw(440000,6,base,base,.4f);draw(480000,6,base,base,.8f);
    // An already-ready chained page still gets the outgoing spring and both fades.
    ++m.words[window+0x3f4];
    draw(500000,6,base,base,.8f);draw(680000,6,base,base,.8f);
    draw(720000,6,base,base,.4f);draw(760000,6,base,base,0);
    draw(800000,6,base,base,.4f);
    opts.spring=false;I::Set(opts);
    draw(805000,6,base,base,.8f);
    opts.stable=false;I::Set(opts);
    m.words[window+0x3dc]=3;m.words[art+0xd4]=0;
    state.Press(window,810000,opts);
    draw(820000,10,base,base,0);
    m.words[window+0x3dc]=4;m.words[art+0xd4]=1;
    draw(830000,10,base,base,.8f);
    opts.spring=true;opts.speed=3;I::Set(opts);
    draw(840000,10,base,base,0);draw(920000,10,base,base,.8f);
    ++m.words[window+0x3f4];m.words[window+0x3dc]=2;m.words[art+0xd4]=0;
    draw(930000,10,base,base,.8f);
    draw(945000,10,base*opts.small,base*opts.small,.8f);
    m.words[window+0x3dc]=3;
    draw(1030000,10,base,base,.4f);
    // A close or choice prompt cannot resurrect the retained advance icon.
    m.words[window+0x3dc]=9;
    draw(1040000,10,base,base,0);
    // Script-managed keyWait pages use 7/8 and can advance the page index
    // without changing the message ID. Model both native callbacks and the
    // extra calculation that can occur before the page is replaced.
    for(U32 phase:{7u,8u}) {
        state={};
        m.words[window+0x3dc]=phase;m.words[window+0x404]=0;m.words[art+0xd4]=1;
        draw(1100000,10,base,base,0);draw(1180000,10,base,base,.8f);
        if(phase==7) {
            state.Press(window,1200000,opts);
            draw(1200000,10,base,base,.8f);
        } else {
            m.words[art+0xd4]=0;
            draw(1190000,10,base,base,0);
        }
        ++m.words[window+0x404];
        state.Press(window,phase==7?1207000:1200000,opts);
        m.words[window+0x3dc]=1;m.words[art+0xd4]=0;
        draw(1215000,10,base*opts.small,base*opts.small,.8f);
        m.words[window+0x3dc]=3;
        draw(1300000,10,base,base,.4f);
        draw(1340000,10,base,base,0);
        m.words[window+0x3dc]=phase;m.words[art+0xd4]=1;
        draw(1400000,10,base,base,0);draw(1480000,10,base,base,.8f);
    }
    // An A/B dismissal can spring while the box closes, but idle has no icon.
    m.words[window+0x3dc]=13;m.words[game+0x34]=1;m.words[art+0xd4]=0;
    draw(1500000,10,base,base,.8f);m.words[game+0x34]=0;
    draw(1515000,10,base*opts.small,base*opts.small,.8f);
    m.words[window+0x3dc]=0;draw(1520000,10,base,base,0);
    constexpr U32 plate=0x500000,front=0x600000,all=0x700000;
    m.words[icon+8]=front;m.words[plate+8]=m.words[front+8]=all;
    m.words[front+0x8c]=bits(2);m.words[front+0x90]=bits(6);
    m.words[plate+0x8c]=bits(10);m.words[plate+0x90]=bits(-2);
    m.words[front+0x98]=m.words[front+0x9c]=bits(2);
    m.words[plate+0x98]=bits(2); // Editor width is separate from the native animation.
    opts.stable=true;I::Set(opts);
    for(float scale:{1.f,.5f,0.f}) {
        m.words[plate+0x9c]=bits(scale);
        const auto native=m.words;I::Draw undo;
        state.Prepare(m,undo,window,icon,art,1530000,12,5,plate,scale);
        Require(m.words[icon+0x8c]==bits(4+8*scale) && m.words[icon+0x90]==bits(-4+10*scale),
                "stable indicator moves toward the textbox pivot");
        Require(m.words[icon+0x98]==bits(base*scale) && m.words[icon+0x9c]==bits(base*scale),
                "stable indicator follows textbox size");
        undo.Restore(m);Require(m.words==native,"restore after textbox shrink");
    }
    I::Set({});
}
static void HudPresetChecks() {
    namespace P = MM3D::HudPreset;
    namespace H = MM3D::HudAdjustments;
    QTemporaryDir temp;
    const auto path = temp.filePath("DekUI-HUD.json");
    const auto profile = temp.filePath("presentation.json");
    MM3D::Settings source;
    source.player_hud.player.parts[H::Clock] = {5.25f,-3.f,1.125f};
    source.player_hud.use_n64_clock = true;
    source.player_hud.player.n64_carrots_y = -3.25f;
    source.player_hud.player.n64_clock = {3.5f,-7.25f,.75f};
    source.player_hud.player.padding_all = 2.25f;
    source.player_hud.player.left = -6;
    source.player_hud.player.textbox_scale = .875f;
    source.player_hud.player.button_y[2] = 9;
    source.player_hud.magic_border_scale = .65f;
    source.player_hud.banner_darkness = .75f;
    source.player_hud.time_banner_height = .7f;
    source.player_hud.time_banner_text_scale = 1.125f;
    source.player_hud.filtering = MM3D::HudSampling::Mode::Nearest;
    source.hd_text_scale = 1.5f;
    source.hd_text_types &= ~MM3D::HDFont::Group::Map;
    source.minimap_opacity = .25f;
    source.minimap_parchment.enabled = true;
    Require(P::Export(source, path).isEmpty(), "export HUD preset");
    const auto read = [](const QString& name) {
        QFile file(name);
        Require(file.open(QIODevice::ReadOnly), "read HUD test file");
        return file.readAll();
    };
    const auto preset = QJsonDocument::fromJson(read(path)).object();
    auto values = preset.value("settings").toObject();
    Require(preset.value("format") == "DekUI-HUD" && !values.contains("magic_border_thickness") &&
            !values.contains("hud_authored_layout") && !values.contains("camera_distance"),
            "preset contains player HUD controls only");
    MM3D::Settings target;
    target.magic_border.thickness = 1.75f;
    target.player_hud.authored.parts[H::Clock].x = 13;
    target.player_hud.hide_menu_prompts = true;
    target.camera_distance = 1.25f;
    const auto origin = target.LayoutOrigin();
    target.player_hud.player.top = 10;
    Require(P::Import(target, path, profile).isEmpty(), "import HUD preset");
    MM3D::Settings loaded;
    Require(loaded.Load(profile) && target.LayoutOrigin() == origin, "HUD import keeps the reset reference");
    for (auto* s : {&target, &loaded}) {
        Require(s->player_hud.use_n64_clock && s->player_hud.player == source.player_hud.player && s->player_hud.magic_border_scale == .65f &&
                s->player_hud.banner_darkness == source.player_hud.banner_darkness &&
                s->player_hud.time_banner_height == .7f && s->player_hud.time_banner_text_scale == 1.125f &&
                s->player_hud.filtering == source.player_hud.filtering && s->hd_text_scale == 1.5f &&
                s->hd_text_types == source.hd_text_types && s->minimap_opacity == .25f &&
                s->minimap_parchment.enabled, "player HUD round trip, including neutral offsets");
        Require(s->magic_border.thickness == 1.75f && s->player_hud.authored.parts[H::Clock].x == 13 &&
                s->player_hud.hide_menu_prompts && s->camera_distance == 1.25f,
                "HUD import preserves developer layout and unrelated preferences");
    }
    auto legacy = preset;
    auto legacy_values = values;
    legacy_values.remove("n64_clock_scale");
    legacy_values.remove("n64_clock_x");
    legacy_values.remove("n64_clock_y");
    legacy_values.remove("padding_all");
    legacy_values.remove("n64_carrots_y");
    legacy_values.remove("location_banner_darkness");
    legacy_values.remove("time_banner_darkness");
    legacy_values.insert("banner_darkness", .5);
    legacy_values.remove("time_banner_height");
    legacy_values.remove("time_banner_text_scale");
    legacy_values.remove("use_n64_clock");
    legacy["settings"] = legacy_values;
    QFile legacy_file(temp.filePath("legacy.json"));
    const auto bytes = QJsonDocument(legacy).toJson();
    Require(legacy_file.open(QIODevice::WriteOnly) && legacy_file.write(bytes) == bytes.size(),
            "write preset from before independent clock scales");
    legacy_file.close();
    Require(P::Import(target, legacy_file.fileName(), profile).isEmpty() &&
            target.player_hud.player.padding_all == 0 &&
            target.player_hud.player.n64_carrots_y == 0 &&
            std::abs(target.player_hud.banner_darkness - .68f) < .0001f &&
            target.player_hud.time_banner_height == 1 && target.player_hud.time_banner_text_scale == 1 &&
            target.player_hud.use_n64_clock && target.player_hud.player.n64_clock == H::Pose{0,0,1.125f},
            "older HUD presets keep the previous clock size for both displays");
    target.player_hud.player.top = 22;
    const auto before = target.Values();
    const auto saved = read(profile);
    Require(!P::Import(target, path, temp.path()).isEmpty() && target.Values() == before,
            "failed HUD save leaves running settings untouched");
    const auto reject = [&](const QByteArray& bytes) {
        QFile file(path);
        Require(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size(), "write invalid HUD preset");
        file.close();
        Require(!P::Import(target, path, profile).isEmpty() && target.Values() == before &&
                read(profile) == saved, "invalid preset changes neither running nor saved settings");
    };
    reject("{");
    reject(QByteArray(256*1024+1, ' '));
    auto invalid = preset;
    invalid["format"] = "SariaUI-HUD";
    reject(QJsonDocument(invalid).toJson());
    invalid = preset;
    invalid["version"] = 2;
    reject(QJsonDocument(invalid).toJson());
    invalid = preset;
    for (const auto& bad : {QJsonValue(-1), QJsonValue(false), QJsonValue(QJsonValue::Undefined)}) {
        values.insert("magic_border_scale", bad);
        invalid["settings"] = values;
        reject(QJsonDocument(invalid).toJson());
    }
    auto request = P::RequestDialog(P::Action::ImportHud);
    Require(P::TakeDialog() == request && !P::TakeDialog(), "HUD file picker requests are consumed once");
    request = P::RequestDialog(P::Action::ExportHud);
    request.reset();
    Require(!P::TakeDialog(), "closed overlay drops pending HUD dialog");
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    try {
        {
            namespace Keys = MM3D::NameKeyboard;
            auto sheets = std::make_shared<Keys::FontSheets>();
            std::vector<std::uint8_t> pixels(256 * 256 * 4);
            pixels[3] = 41;
            pixels[4 * 255 * 256 + 3] = 173;
            Require(!sheets->Load(3, 256, 256, pixels) && !sheets->Load(2, 256, 256, pixels) &&
                    !sheets->Load(0, 512, 512, pixels), "reject invalid keyboard pages");
            Require(sheets->Load(0, 256, 256, pixels) && sheets->alpha[0].front() == 173 &&
                    sheets->alpha[0][1023 * 1024] == 41 && sheets->alpha[1].empty(),
                    "texture sheets use bottom-up alpha and allow missing pages");
            std::atomic_store(&Keys::indexed_font, Keys::FontSheetsPtr{sheets});
            Require(Keys::KeyboardTextures(true, false, false) == sheets &&
                    Keys::KeyboardTextures(true, true, true) == sheets &&
                    !Keys::KeyboardTextures(true, true, false) &&
                    !Keys::KeyboardTextures(false, false, true), "keyboard respects HD and pack priority");
            std::atomic_store(&Keys::indexed_font, Keys::FontSheetsPtr{});
        }
        {
            namespace Warps = MM3D::ClassicBossWarps;
            struct Guest {
                unsigned remains, encounters;
                unsigned Read8(unsigned address) const {
                    if (address == 0x7753d0)
                        return remains | 0xf0;
                    Require(address == 0x7764aa, "boss encounter byte");
                    return (encounters << 4) | 0x0f;
                }
            };
            for (unsigned boss = 0; boss < 4; ++boss) {
                const unsigned mask = 1u << boss;
                for (unsigned remains = 0; remains < 16; ++remains) {
                    const Guest save{remains, remains ^ 15u};
                    for (bool classic : {true, false}) {
                        Warps::enabled = classic;
                        std::array<unsigned, 16> r{};
                        r[1] = 0x7761d8;
                        r[2] = boss + 2;
                        Warps::Handle(save, r);
                        const unsigned flags = r[boss == 3 ? 1 : 3];
                        Require(((flags >> 4) & mask) == ((classic ? remains : save.encounters) & mask),
                                "each entrance uses its own remains or encounter flag");
                    }
                }
            }
        }
        {
            namespace P = MM3D::RestorationPresets;
            using Style = P::Style;
            MM3D::Settings choices;
            Require(P::Current(choices,{}) == Style::Project, "default preset matches defaults");
            namespace PR = MM3D::ProjectRestoration;
            const auto check_preset_options = [](const MM3D::Settings& settings, Style style) {
                for (auto option : {PR::Elegy, PR::Soaring, PR::Notebook, PR::Hints})
                    Require(settings.project_restoration[option] == (style != Style::MM3D),
                            "starred QOL options follow the Restoration preset");
                Require(settings.project_restoration[PR::Odolwa] == (style != Style::MM3D) &&
                        !settings.Values().contains("classic_odolwa"), "Presets use only the standard Odolwa toggle");
                Require(settings.project_restoration[PR::Ice] == (style != Style::MM3D),
                        "Ice Arrows and Octorok visuals follow the Project Restoration presets");
                Require(settings.disable_bomber_approach == (style == Style::Plus || style == Style::Classic),
                        "Restoration+ and Classic stop automatic Bomber approaches");
            };
            check_preset_options(choices, Style::Project);
            for (bool original : {false, true}) {
                MM3D::Settings legacy;
                legacy.project_restoration[PR::Odolwa] = original;
                auto profile = legacy.Values();
                profile["classic_odolwa"] = true;
                Require(legacy.Load(profile) && legacy.project_restoration[PR::Odolwa] == original &&
                        !legacy.Values().contains("classic_odolwa"), "Ignore the experimental Odolwa setting");
            }
            {
                MM3D::Settings custom;
                custom.classic_deku_palace = true;
                custom.classic_deku_shrine = true;
                custom.project_restoration[PR::Deku] = false;
                const auto expected = custom.Values();
                custom.restoration_save_prompt = false;
                custom.disable_bomber_approach = true;
                custom.free_aim = custom.fast_target_recenter = true;
                custom.disable_aim_lock_on = false;
                custom.disable_low_health_beep = custom.disable_tatl_reminders = true;
                for (auto option : {PR::Elegy, PR::Soaring, PR::Notebook, PR::Hints})
                    custom.project_restoration[option] = false;
                P::ResetQol(custom);
                Require(custom.Values() == expected, "QOL reset restores Bomber approaches and preserves Restoration options");
                custom.classic_saving = true;
                custom.restoration_save_prompt = false;
                custom.disable_bomber_rumors = true;
                custom.disable_bomber_approach = true;
                P::ResetQol(custom);
                Require(custom.classic_saving && !custom.restoration_save_prompt,
                        "QOL reset preserves the disabled rewind preference during Classic saving");
                Require(custom.disable_bomber_rumors && custom.disable_bomber_approach,
                        "QOL reset preserves the approach preference while rumors are disabled");
            }
            choices.game_camera_fov = 72.f;
            QTemporaryDir folder;
            const auto path = folder.filePath("presentation.json");
            for (unsigned bits = 0; bits < 32; ++bits) {
                const bool stick = bits & 8;
                choices.stick_click_controls = stick;
                choices.difficulty.harder_minigames.enabled = stick;
                choices.difficulty.harder_minigames.swordsman_school = stick;
                choices.difficulty.harder_minigames.doggy_racetrack = stick;
                choices.difficulty.harder_minigames.treasure_chest_shop = stick;
                choices.difficulty.harder_minigames.romani_ranch = stick;
                choices.difficulty.harder_minigames.fisherman = stick;
                choices.difficulty.harder_minigames.beaver_race = stick;
                P::Availability support{bool(bits & 1),bool(bits & 2),bool(bits & 4),bool(bits & 16)};
                // Start with every Classic option active, including preferences left
                // over from a language that supports more options than the current one.
                MM3D::Settings expected;
                Require(expected.Load(choices.Values()), "load reference settings");
                auto previous = choices.Values();
                for (const auto& key : previous.keys())
                    if (key.startsWith("classic_") || key == "disable_bomber_approach" ||
                        key == "disable_bomber_rumors")
                        previous[key] = true;
                previous.remove("project_restoration");
                previous["sword_activate_owls"] = false;
                MM3D::Settings legacy;
                Require(legacy.Load(previous) && !legacy.sword_activate_owls, "keep legacy owl choice until preset selection");
                P::Apply(legacy, Style::Project, support);
                Require(legacy.Values() == expected.Values(), "Project clears old Classic preferences and preserves unrelated settings");
                for (auto style : {Style::Classic, Style::Plus, Style::Project, Style::MM3D,
                                   Style::Plus, Style::Classic, Style::Project}) {
                    P::Apply(choices, style, support);
                    const bool classic = style == Style::Classic;
                    const bool plus_or_classic = style == Style::Plus || classic;
                    Require(P::Current(choices,support) == style, "preset selection");
                    Require(choices.classic_bank == plus_or_classic, "Restoration+ and Classic restore the West Clock Town bank");
                    choices.classic_bank = !plus_or_classic;
                    Require(P::Current(choices, support) == Style::Custom, "manual bank change makes preset custom");
                    P::Apply(choices, style, support);
                    Require(choices.classic_bank == plus_or_classic, "reapplying preset restores its bank setting");
                    if (classic && support.compatible_dialogue && support.bombers &&
                        support.fairies && support.notebook_popups) {
                        const auto values = choices.Values();
                        for (const auto& key : values.keys())
                            if (key.startsWith("classic_"))
                                Require(values.value(key).toBool(), "Classic enables every Classic setting");
                    }
                    check_preset_options(choices, style);
                    Require(choices.classic_bomber_locations == plus_or_classic &&
                            choices.classic_soaring == plus_or_classic &&
                            choices.classic_stray_fairies == plus_or_classic &&
                            choices.classic_deku_shrine == plus_or_classic &&
                            choices.classic_goron_elder == plus_or_classic,
                            "Restoration+ and Classic share selected N64 restorations");
                    Require(choices.classic_boss_warps == classic, "only Classic enables Classic Boss Warps");
                    Require(choices.classic_double_time == classic &&
                            choices.classic_deku_palace == classic &&
                            choices.classic_well == classic &&
                            choices.classic_anju_kafei == classic &&
                            choices.classic_spider_house == classic &&
                            choices.classic_koume_rewards == classic,
                            "only Classic changes time selection, trades and quest requirements");
                    Require(choices.classic_saving == classic &&
                            choices.sword_activate_owls == (style != Style::MM3D) &&
                            choices.restoration_save_prompt == (style != Style::MM3D), "saving modes");
                    Require(choices.classic_stone_mask == (plus_or_classic && support.compatible_dialogue) &&
                            choices.classic_notebook_popups == (plus_or_classic && support.notebook_popups) &&
                            choices.classic_tatl == (plus_or_classic && support.compatible_dialogue) &&
                            choices.classic_bombers == (plus_or_classic && support.bombers) &&
                            choices.disable_bomber_rumors == (plus_or_classic && support.bombers) &&
                            choices.classic_fairy_rewards == (classic && support.fairies), "preset respects availability");
                    Require(choices.game_camera_fov == 72.f && choices.stick_click_controls == stick, "camera and controls preserved");
                    MM3D::Settings loaded;
                    Require(choices.Save(path) && loaded.Load(path) && loaded.stick_click_controls == stick && P::Current(loaded,support) == style,
                            "preset roundtrip from individual options");
                    auto old_profile = choices.Values();
                    old_profile["classic_octoroks"] = !choices.project_restoration[PR::Ice];
                    auto old_options = old_profile["project_restoration"].toObject();
                    old_options.insert("fast_transformations", false);
                    old_options.insert("swordsman_school", false);
                    old_options.insert("console_audio", false);
                    old_profile["project_restoration"] = old_options;
                    Require(loaded.Load(old_profile) && P::Current(loaded, support) == style &&
                            !loaded.Values().contains("classic_octoroks") &&
                            loaded.difficulty.harder_minigames.Active().swordsman_school == stick &&
                            loaded.difficulty.harder_minigames.Active().doggy_racetrack == stick &&
                            loaded.difficulty.harder_minigames.Active().treasure_chest_shop == stick &&
                            loaded.difficulty.harder_minigames.Active().romani_ranch == stick &&
                            loaded.difficulty.harder_minigames.Active().fisherman == stick &&
                            loaded.difficulty.harder_minigames.Active().beaver_race == stick &&
                            !loaded.Values()["project_restoration"].toObject().contains("fast_transformations") &&
                            !loaded.Values()["project_restoration"].toObject().contains("swordsman_school") &&
                            !loaded.Values()["project_restoration"].toObject().contains("console_audio"),
                            "retired options leave the preset and expert course timer intact");
                    for (auto& flag : loaded.project_restoration) {
                        flag = !flag;
                        Require(P::Current(loaded,support) == Style::Custom, "manual override stays custom");
                        flag = !flag;
                    }
                    if (style == Style::Plus) {
                        for (const auto& option : P::ClassicOptions) {
                            auto& flag = loaded.*option.setting;
                            flag = !flag;
                            Require(P::Current(loaded, support) == Style::Custom,
                                    "editing a Restoration+ checkbox shows Custom");
                            flag = !flag;
                        }
                        Require(P::Current(loaded, support) == Style::Plus,
                                "restoring the same checkboxes shows Restoration+");
                    }
                    loaded.sword_activate_owls = !loaded.sword_activate_owls;
                    Require(P::Current(loaded,support) == Style::Custom, "one owl override");
                }
            }
        }
        {
            MM3D::Settings settings;
            Require(!settings.fractional_dialogue_text, "fractional dialogue defaults off");
            QTemporaryDir directory;
            const auto path=directory.filePath("presentation.json");
            settings.fractional_dialogue_text=true;
            MM3D::Settings loaded;
            Require(settings.Save(path) && loaded.Load(path) && loaded.fractional_dialogue_text,
                    "fractional dialogue survives restart");
            Require(loaded.Load(QJsonObject{{"version",1}}) && !loaded.fractional_dialogue_text,
                    "older settings use native dialogue snapping");
        }
        TextboxIndicatorChecks();
        FileSongChecks();
        HudPresetChecks();
        DifficultyPresetChecks();
        BannerDarknessChecks();
        FileParticleColorChecks();
        {
            // Exercise both a shipped layout and a user's existing absolute settings.
            QTemporaryDir temp;
            const auto legacy=temp.filePath("legacy.json");
            MM3D::Settings custom;
            custom.player_hud.authored.overall=1.112f;
            custom.player_hud.player.parts[0].x=3.4f;
            custom.inventory_menu.x=119.375f;
            custom.inventory_menu.scale=.73125f;
            custom.file_select.keyboard.cursor_y=-4.875f;
            Require(custom.Save(legacy),"write customized legacy layout");
            const auto verify=[&](const QString& path) {
                MM3D::Settings settings;
                Require(settings.Load(path),"load existing editor layout");
                const auto saved=temp.filePath("relative.json");
                const auto json=[&] {
                    QFile f(saved);
                    Require(f.open(QIODevice::ReadOnly),"read saved editor layout");
                    return QJsonDocument::fromJson(f.readAll()).object();
                };
                Require(settings.Save(saved),"save before migration");
                const auto before=json();
                const auto origin=settings.LayoutOrigin();
                Require(settings.Save(saved) && json()==before,"opening editor preserves all absolute settings");
                using MM3D::LayoutUnit;
                Require(MM3D::LayoutDelta(settings.inventory_menu.scale,origin->inventory_menu.scale,LayoutUnit::Scale)==0.f,
                    "zero when the editor first opens");
                Require(MM3D::LayoutAbsolute(25.f,.6875f,LayoutUnit::Scale,.0001f,1.e6f)==.859375f &&
                    MM3D::LayoutAbsolute(-.125f,33.375f,LayoutUnit::Pixels,-1.e6f,1.e6f)==33.25f,
                    "percentage scale is multiplicative and subpixel movement is additive");
                settings.player_hud.authored.overall+=.25f;
                settings.player_hud.player.parts[0].x-=1.2f;
                settings.inventory_menu.x=-950.125f;
                settings.inventory_menu.scale=MM3D::LayoutAbsolute(700,origin->inventory_menu.scale,LayoutUnit::Scale,.0001f,1.e6f);
                settings.notebook_live.poses[MM3D::NativeNotebook::EventMap]={15.5f,-27.25f,2.5f};
                settings.file_select.keyboard.cursor_y=74.5f;
                settings.song_list.column_spacing=-12.f;
                Require(settings.Save(saved),"save fine and extended layout edits");
                MM3D::Settings reopened;
                Require(reopened.Load(saved),"reload relative layout");
                const auto base=reopened.LayoutOrigin();
                const auto& event_map=reopened.notebook_live.poses[MM3D::NativeNotebook::EventMap];
                Require(event_map.x==15.5f && event_map.y==-27.25f && event_map.scale==2.5f,
                    "notebook event map placement survives restart");
                Require(reopened.inventory_menu.x==settings.inventory_menu.x &&
                    reopened.inventory_menu.scale==settings.inventory_menu.scale &&
                    reopened.file_select.keyboard.cursor_y==74.5f && reopened.song_list.column_spacing==-12.f,
                    "editor adjustments survive restart beyond the old bounds");
                Require(base->player_hud.authored==origin->player_hud.authored && base->player_hud.player==origin->player_hud.player &&
                    reopened.player_hud.authored==settings.player_hud.authored && reopened.player_hud.player==settings.player_hud.player,
                    "F1 and player editor retain independent zero points and adjustments");
                Require(base->inventory_menu.x==origin->inventory_menu.x &&
                    base->inventory_menu.scale==origin->inventory_menu.scale &&
                    base->file_select.keyboard.cursor_y==origin->file_select.keyboard.cursor_y,
                    "saved custom positions and non-unit scale retain their original zero");
                reopened.player_hud.authored=base->player_hud.authored;
                reopened.player_hud.player=base->player_hud.player;
                reopened.inventory_menu.x=base->inventory_menu.x;
                reopened.inventory_menu.scale=MM3D::LayoutAbsolute(0,base->inventory_menu.scale,LayoutUnit::Scale,.0001f,1.e6f);
                reopened.file_select.keyboard.cursor_y=base->file_select.keyboard.cursor_y;
                reopened.song_list.column_spacing=base->song_list.column_spacing;
                reopened.notebook_live.poses[MM3D::NativeNotebook::EventMap]=base->notebook_live.poses[MM3D::NativeNotebook::EventMap];
                Require(reopened.Save(saved) && json()==before,"return to zero exactly restores every value");
            };
            verify(legacy);
            for(int i=1;i<argc;++i)verify(QString::fromLocal8Bit(argv[i]));
        }
        {
            using namespace MM3D::PauseQuit;
            using MM3D::NativeMenuRate::Scene;
            using MM3D::NativeMenuRate::QuitPage;
            for (auto page : {Scene::Items, Scene::Masks, Scene::Gear, Scene::Map})
                Require(QuitPage(page), "Start can open the quit prompt on each pause page");
            Require(!QuitPage(Scene::Other) && !QuitPage(Scene::WarpMap) && !QuitPage(Scene::Notebook),
                    "quit prompt stays scoped to pause pages");
            Prompt prompt;
            const auto pad=[&](unsigned buttons){return prompt.Pad(true,false,buttons,0,0);};
            Require(!prompt.Pad(false,false,8,0,0) && !pad(8), "holding Start into pause passes through");
            pad(0);
            Require(pad(8) && !prompt.Snapshot().yes, "fresh Start selects No");
            Require(prompt.TakeCue()==Cue::Open,"opening plays the file-select popup cue");
            pad(1);
            Require(prompt.Snapshot().phase==Phase::Asking,"A cannot choose before the native buttons appear");
            prompt.EnableChoices();
            pad(16); pad(16); pad(2);
            Require(prompt.TakeCue()==Cue::Move && prompt.TakeCue()==Cue::Back && prompt.TakeCue()==Cue::Silent,
                    "one cursor cue per change and one back cue");
            Require(prompt.Snapshot().phase==Phase::Releasing && pad(2),"B cancels even on Yes");
            Require(prompt.Filter(Input::Touch,true),"touch captured during cancel");
            pad(0);
            Require(prompt.Filter(Input::Touch,true) && !prompt.Filter(Input::Touch,false) &&
                    !prompt.Filter(Input::Touch,true),"held touch cannot hit pause after cancel");
            Require(!pad(2),"new B reaches pause after release");
            pad(8); prompt.EnableChoices(); pad(1);
            Require(prompt.Snapshot().phase==Phase::Releasing,"A on No cancels");
            pad(0); pad(8); prompt.EnableChoices();
            prompt.Pad(true,false,0,100,0);
            Require(prompt.Snapshot().yes,"circle pad selects Yes");
            const auto confirmed=Clock::now();
            prompt.Pad(true,false,1,0,0,confirmed);
            prompt.Pad(true,false,2,0,0,confirmed+std::chrono::milliseconds(225));
            Require(std::abs(prompt.AudioGain()-.5f)<.001f,"quit audio follows the fade");
            Require(prompt.Snapshot().phase==Phase::Fading && prompt.PresentedBlack() &&
                    !prompt.PresentedBlack(),"confirmed quit fires once after black");
            Require(prompt.AudioGain()==0,"gameplay cannot be heard behind the black screen");
            prompt.DestinationAudioReady();
            Require(prompt.AudioGain()==0,"an early draw cannot unmute gameplay behind black");
            prompt.FinishBlack(true);
            pad(0);
            Require(prompt.AudioGain()==0,"selecting the title page and releasing input keep audio muted");
            prompt.DestinationAudioReady();
            Require(prompt.AudioGain()==1,"rendering the destination restores player volume");
        }
        {
            QTemporaryDir directory;
            const auto path=directory.filePath("hud-baseline.json");
            MM3D::Settings fresh;
            namespace H=MM3D::HudAdjustments;
            Require(fresh.player_hud.Resolved()==H::Baseline(),"new installs start at the tuned HUD");
            for(int version:{0,1,2}) {
                QFile file(path);Require(file.open(QIODevice::WriteOnly),"legacy HUD fixture");
                QJsonObject legacy{{"version",1},{"player_hud_scale",9},{"player_hud_base_scale",-3},
                    {"player_hud_hearts_x",99},{"player_hud_button_a_y",-39},{"player_hud_heart_spacing",17},
                    {"player_hud_left_padding",13},{"rupee_number_scale",2},{"counter_digit_spacing",5},
                    {"player_hud_opacity",.375},{"player_hud_hide_minimap",true},{"minimap_opacity",.625},
                    {"player_hud_mirror_item_buttons",false},{"player_hud_filtering",2},
                    {"hd_ammo_menu_x",8.5},{"hd_ammo_spacing",2.5},{"hd_ammo_enabled",false},
                    {"rupee_shadow_enabled",false},{"hd_counter_extra_border",2}};
                if(version)legacy.insert("player_hud_layout_version",version);
                file.write(QJsonDocument(legacy).toJson());file.close();
                MM3D::Settings old;Require(old.Load(path),"legacy HUD loads");
                Require(old.player_hud.Resolved()==H::Baseline() && old.player_hud.opacity==.375f &&
                    old.player_hud.hide_minimap && !old.player_hud.mirror_item_buttons &&
                    int(old.player_hud.filtering)==2 && old.minimap_opacity==.625f &&
                    !old.item_shadow.enabled && old.hd_counter_extra_border==2 && !old.ammo_numbers.enabled &&
                    !old.ammo_numbers.fishing_pass_enabled &&
                    old.ammo_numbers.menu.x==8.5f && old.ammo_numbers.spacing==2.5f,
                    "upgrade resets placements and preserves style and menu preferences");
                old.player_hud.player.parts[H::Dpad]={801.25f,-483.125f,4.5f};
                Require(old.Save(path),"upgraded profile saves");
                MM3D::Settings again;Require(again.Load(path) && again.player_hud.player==old.player_hud.player,
                    "player adjustments survive a second startup");
            }
            using MM3D::HudSampling::Mode;
            Require(fresh.player_hud.filtering==Mode::Linear,"new HUD settings use Linear filtering");
            MM3D::Settings legacy_filter;
            Require(legacy_filter.Load(QJsonObject{{"version",1}}) && legacy_filter.player_hud.filtering==Mode::Linear,
                    "profiles without a HUD filter inherit Linear");
            for (Mode mode : {Mode::GameDefault, Mode::Nearest, Mode::Linear}) {
                fresh.player_hud.filtering = mode;
                Require(fresh.Save(path), "HUD filter saves");
                MM3D::Settings reloaded;
                Require(reloaded.Load(path) && reloaded.player_hud.filtering == mode, "HUD filter round trip");
                MM3D::HudAdjustments::Apply(reloaded.player_hud);
                Require(MM3D::HudSampling::active.load() == mode, "renderer receives HUD filter");
                H::Reset(reloaded.player_hud,true);
                Require(reloaded.player_hud.filtering==Mode::Linear,"HUD reset returns every filter choice to Linear");
            }
            Require(MM3D::HudSampling::FromSetting(-1) == Mode::Linear &&
                    MM3D::HudSampling::FromSetting(3) == Mode::Linear, "invalid HUD filter fallback");
            Require(fresh.player_hud.magic_border_scale==1.f && legacy_filter.player_hud.magic_border_scale==1.f,
                    "new and existing profiles keep the authored magic border");
            fresh.magic_border.roundness=.75f;
            fresh.magic_border.thickness=.75f;
            fresh.magic_border.opacity=.625f;
            fresh.magic_border.shadow_x=-7;fresh.magic_border.shadow_y=9;
            fresh.magic_border.shadow_softness=6;fresh.magic_border.softness=.25f;
            fresh.hearts.layers[1]={true,2.25f,.75f,-8,11,.85f,.875f,{1.f,.5f,.25f}};
            fresh.hearts.layers[2]={true,1,2,3,4,.35f,.5f,{0,.2f,.3f}};
            fresh.hearts.pigment={.15f,.7f,1};fresh.hearts.brightness=1.6f;
            fresh.player_hud.authored.parts[H::Hearts]={2.25f,-.5f,1.125f};
            fresh.player_hud.player.parts[H::Hearts]={.125f,-4.75f,.5f};
            fresh.player_hud.authored.button_x[4]=-5.5f;
            fresh.player_hud.player.button_x[4]=3.25f;
            fresh.player_hud.player.overall=1.12f;
            Require(!fresh.player_hud.use_n64_clock,"N64 clock defaults off");
            fresh.player_hud.use_n64_clock=true;
            fresh.player_hud.authored.n64_carrots_y=-1.25f;
            fresh.player_hud.player.n64_carrots_y=2.5f;
            fresh.player_hud.authored.n64_clock={-2,1,1.25f};
            fresh.player_hud.player.n64_clock={3.25f,-6,.75f};
            fresh.player_hud.player.parts[H::Clock].scale=1.5f;
            fresh.player_hud.magic_border_scale=.5f;
            fresh.player_hud.player.textbox_y=-8.75f;
            fresh.player_hud.player.textbox_scale=1.25f;
            Require(fresh.Save(path),"relative HUD scale saves");
            MM3D::Settings restored;Require(restored.Load(path),"relative HUD scale loads");
            Require(restored.hearts==fresh.hearts &&
                    restored.magic_border.thickness==.75f && restored.magic_border.roundness==.75f &&
                    restored.magic_border.shadow_x==-7 && restored.magic_border.shadow_y==9 &&
                    restored.magic_border.shadow_softness==6 && restored.magic_border.softness==.25f &&
                    restored.magic_border.opacity==.625f,"independent F1 heart and magic styles persist");
            Require(restored.player_hud.authored==fresh.player_hud.authored &&
                    restored.player_hud.player==fresh.player_hud.player,"independent HUD layers round trip");
            MM3D::MagicBorder::Apply(restored.magic_border);
            H::Apply(restored.player_hud);
            Require(restored.player_hud.magic_border_scale==.5f &&
                    std::abs(MM3D::MagicBorder::DrawStyle().thickness-.75f*.5f*1.12f)<.00001f &&
                    MM3D::MagicBorder::Snapshot().thickness==.75f,
                    "player thickness survives restart and combines with HUD zoom once");
            const auto combined=restored.player_hud.Resolved();
            Require(restored.player_hud.use_n64_clock && H::n64_clock_x.load()==1.25f &&
                    H::n64_clock_y.load()==-5 && H::X(H::Clock)==0 && H::Y(H::Clock)==0,
                    "N64 choice and combined offsets survive restart independently of the native clock");
            Require(H::n64_carrots_y.load()==H::Baseline().n64_carrots_y+1.25f, "N64 carrot offsets compose independently");
            Require(H::N64ClockScale()==combined.overall*(1.25f*.75f) &&
                    H::Scale(H::Clock)==combined.overall*1.5f,
                    "each clock has its own scale and follows overall HUD size once");
            auto clocks=restored.player_hud;
            clocks.player.n64_clock.scale=1.f;
            H::Apply(clocks);
            Require(H::N64ClockScale()==combined.overall*1.25f &&
                    H::Scale(H::Clock)==combined.overall*1.5f,
                    "resetting the N64 scale preserves MM3D size");
            MM3D::Settings reset_clock;
            reset_clock.player_hud=clocks;
            reset_clock.player_hud.use_n64_clock=false;
            Require(reset_clock.Load(reset_clock.Values()) && !reset_clock.player_hud.use_n64_clock &&
                    reset_clock.player_hud.player==clocks.player,
                    "neutral N64 scale persists alongside a custom MM3D size");
            const auto h=combined.parts[H::Hearts];
            Require(h.x==-1.625f && h.y==-4.25f && std::abs(h.scale-1.45f*1.125f*.5f)<.00001f &&
                    combined.button_x[4]==20.75f,"pixel offsets add and percentages compound");
            H::Reset(restored.player_hud,true);
            H::Apply(restored.player_hud);
            Require(restored.player_hud.magic_border_scale==1.f && MM3D::MagicBorder::DrawStyle().thickness==.75f,
                    "player reset restores the authored border thickness");
            Require(restored.player_hud.player==H::Layout{} && restored.player_hud.authored==fresh.player_hud.authored,
                    "F2 reset retains F1 layout");
            restored.player_hud=fresh.player_hud;
            H::Reset(restored.player_hud,false);
            Require(restored.player_hud.magic_border_scale==.5f,"F1 reset retains player border thickness");
            restored.player_hud.magic_border_scale=0.f;
            H::Apply(restored.player_hud);
            Require(MM3D::MagicBorder::DrawStyle().thickness==0.f,"zero hides the magic border");
            H::Apply({});
            MM3D::MagicBorder::Apply({});
            Require(restored.player_hud.authored==H::Layout{} && restored.player_hud.player==fresh.player_hud.player,
                    "F1 reset retains F2 layout");
            if(argc>1) {
                MM3D::Settings shipped;Require(shipped.Load(QString::fromLocal8Bit(argv[1])),"shipped defaults load");
                Require(MM3D::DifficultyPresets::Current(shipped.difficulty) == &MM3D::DifficultyPresets::Choices[0],
                        "shipped defaults select Default");
                Require(shipped.player_hud.authored.parts[H::Carrots].x == -3.8f &&
                        shipped.player_hud.authored.n64_carrots_y == -113.f &&
                        shipped.carrots_final_hours_y == -8.8f,
                        "shipped carrots retain separate N64 and MM3D final hours positions");
                for (unsigned i = 0; i < 2; ++i)
                    Require(MM3D::HudAdjustments::BannerBrightness(shipped.player_hud.banner_darkness,
                            shipped.banners.parts[i].brightness) == .64f, "shipped banners use 36% darkness");
                Require(shipped.player_hud.time_banner_height == .88f &&
                        shipped.player_hud.time_banner_text_scale == .95f,
                        "shipped day/night banner uses 88% height and 95% text");
                QFile file(QString::fromLocal8Bit(argv[1]));
                Require(file.open(QIODevice::ReadOnly), "open shipped editor settings");
                const auto authored=QJsonDocument::fromJson(file.readAll()).object();
                const auto actual=shipped.Values();
                for (auto it=authored.begin(); it!=authored.end(); ++it) {
                    if (it.value().isDouble() && actual.contains(it.key()) &&
                        (!actual[it.key()].isDouble() || std::abs(it.value().toDouble()-actual[it.key()].toDouble())>1e-5))
                        throw std::runtime_error(("Editor value changed while loading: "+it.key()).toStdString());
                }
                if(!authored["hud_authored_layout"].toObject().contains("n64_clock_scale"))
                    Require(shipped.player_hud.authored.n64_clock.scale==shipped.player_hud.authored.parts[H::Clock].scale,
                            "existing layouts start with the previous shared clock scale");
                Require(actual["hud_authored_layout"]==authored["hud_authored_layout"],
                        "all authored HUD positions and scales load intact");
                Require(shipped.player_hud.player==H::Layout{} && shipped.player_hud.authored!=H::Layout{} &&
                        shipped.player_hud.Resolved()==H::Compose(H::Baseline(),shipped.player_hud.authored),
                        "shipped editor arrangement is applied exactly once with neutral player offsets");
            }
        }
        {
            QTemporaryDir directory;const auto path=directory.filePath("hud-background.json");
            MM3D::Settings settings;
            Require(settings.player_hud.mirror_item_buttons,"fresh installs use mirrored item backgrounds");
            QFile file(path);Require(file.open(QIODevice::WriteOnly),"legacy background fixture");
            file.write("{\"version\":1}");file.close();
            Require(settings.Load(path)&&!settings.player_hud.mirror_item_buttons,"old profiles keep full button backgrounds");
            Require(!settings.player_hud.animate_clock,"profiles without a clock animation preference default to off");
            Require(!settings.player_hud.bounce_rupees,"existing profiles default to stationary rupee digits");
            settings.player_hud.sun_pivot={-.45f,.25f};
            settings.player_hud.rupee_motion={280,1.5f};
            for(bool enabled:{true,false}) {
                settings.player_hud.bounce_rupees=enabled;
                settings.player_hud.animate_clock=enabled;
                settings.player_hud.mirror_item_buttons=enabled;
                Require(settings.Save(path),"background preference saves");
                MM3D::Settings loaded;Require(loaded.Load(path)&&loaded.player_hud.mirror_item_buttons==enabled,
                    "background preference survives restart");
                Require(loaded.player_hud.rupee_motion.duration_ms==280 && loaded.player_hud.rupee_motion.height_px==1.5f,
                        "editor bounce timing and height survive restart");
                Require(loaded.player_hud.bounce_rupees==enabled,"rupee bounce preference survives restart");
                Require(loaded.player_hud.sun_pivot.x==-.45f && loaded.player_hud.sun_pivot.y==.25f,"HUD sun pivot survives restart");
                Require(loaded.player_hud.animate_clock==enabled,"clock animation preference survives restart");
            }
            namespace H = MM3D::HudAdjustments;
            for(int padding:{-100,-13,0,27,100}) {
                settings.player_hud.player.padding_all = padding * .25f;
                settings.player_hud.player.left=padding;settings.player_hud.player.right=-padding;
                settings.player_hud.player.top=padding/3;settings.player_hud.player.bottom=-padding/3;
                Require(settings.Save(path),"signed HUD padding saves");
                MM3D::Settings loaded;Require(loaded.Load(path)&&loaded.player_hud.player.left==padding&&
                    loaded.player_hud.player.right==-padding&&loaded.player_hud.player.top==padding/3&&loaded.player_hud.player.bottom==-padding/3 &&
                    loaded.player_hud.player.padding_all == padding * .25f,
                    "all signed HUD padding survives restart");
                auto hud = loaded.player_hud;
                hud.authored.padding_all = .5f;
                const auto resolved = hud.Resolved();
                const float extra = padding * .25f + .5f;
                H::ApplyResolved(hud, resolved);
                Require(H::Top() == resolved.top + extra && H::Bottom() == resolved.bottom + extra &&
                        H::left.load() == resolved.left + extra && H::right.load() == resolved.right + extra,
                        "combined padding adds to each edge independently");
            }
            H::Apply({});
            settings.player_hud.mirror_item_buttons=false;
            settings.player_hud.bounce_rupees=true;
            settings.player_hud.animate_clock=true;
            MM3D::HudAdjustments::Reset(settings.player_hud,true);
            Require(settings.player_hud.sun_pivot.x==-.45f && settings.player_hud.sun_pivot.y==.25f,"player reset preserves the authored sun pivot");
            Require(!settings.player_hud.bounce_rupees,"HUD reset disables rupee bounce");
            Require(settings.player_hud.rupee_motion.duration_ms==280 && settings.player_hud.rupee_motion.height_px==1.5f,
                    "player reset preserves editor bounce motion");
            Require(!settings.player_hud.animate_clock,"HUD reset disables clock animation");
            Require(settings.player_hud.mirror_item_buttons&&settings.player_hud.player.left==0&&settings.player_hud.player.right==0&&
                    settings.player_hud.player.padding_all==0&&settings.player_hud.player.top==0&&settings.player_hud.player.bottom==0,
                    "explicit HUD reset adopts current background default and clears padding");
        }
        {
            QTemporaryDir directory;
            const auto path=directory.filePath("map-prompts.json");
            for(bool customized:{false,true}) {
                QJsonObject legacy{{"version",1}};
                if(customized) {
                    legacy.insert("notebook_buttons_x",145);
                    legacy.insert("notebook_buttons_scale",1.25);
                    legacy.insert("notebook_buttons_icon_scale",.75);
                    legacy.insert("notebook_prompt_y",18);
                    legacy.insert("notebook_map_prompt_y",-9);
                }
                QFile file(path);Require(file.open(QIODevice::WriteOnly),"legacy map prompt fixture");
                const auto original=QJsonDocument(legacy).toJson();file.write(original);file.close();
                MM3D::Settings settings;Require(settings.Load(path),"legacy map prompts load");
                const auto migrated=settings.dungeon_map.prompts;
                Require(settings.dungeon_map.arrow_scale==1&&
                        settings.dungeon_map.arrow_offsets==std::array<std::array<float,2>,4>{},
                        "old layouts keep all four native map arrow poses");
                const auto& label=settings.dungeon_map.no_map_label;
                Require(settings.boss_title_scale==1 && label.x==0 && label.y==0 && label.scale==1,
                        "default boss title and mapless label poses");
                settings.boss_title_scale=.65f;
                settings.dungeon_map.no_map_label={12,-7,.5f};
                settings.dungeon_map.arrow_scale=1.75f;
                settings.dungeon_map.arrow_offsets={{{12,-7},{-4,19},{33,8},{-22,-11}}};
                const auto initial_group=settings.dungeon_map.prompt_group;
                Require(initial_group.x==0&&initial_group.y==0&&initial_group.scale==1&&initial_group.icon_scale==1,
                        "new global map adjustments preserve existing prompt layouts");
                Require(migrated.x==0&&migrated.y==0,"ignored notebook offsets do not shift migrated prompts");
                Require(migrated.scale==(customized?1.25f:1.f)&&
                        migrated.icon_scale==(customized?.75f:1.f)&&migrated.spacing==(customized?27.f:20.f),
                        "legacy map prompt sizes and spacing preserved");
                Require(file.open(QIODevice::ReadOnly)&&file.readAll()==original,"load does not rewrite user configuration");file.close();
                settings.notebook_live.prompt_scale=1.9f;settings.notebook_live.prompt_icon_scale=1.8f;
                settings.notebook_live.prompt_y=40;settings.notebook_live.map_prompt_y=0;
                settings.dungeon_map.prompts.x=23;settings.dungeon_map.prompts.y=-11;
                settings.dungeon_map.prompt_group={-17,9,.75f,1.5f};
                Require(settings.Save(path),"independent map prompt preferences save");
                MM3D::Settings restored;Require(restored.Load(path),"migrated map prompts reload");
                const auto& p=restored.dungeon_map.prompts;
                Require(restored.dungeon_map.arrow_scale==1.75f&&
                        restored.dungeon_map.arrow_offsets==settings.dungeon_map.arrow_offsets,
                        "four independent map arrow offsets and shared scale roundtrip");
                const auto& label_pose=restored.dungeon_map.no_map_label;
                Require(restored.boss_title_scale==.65f && label_pose.x==12 && label_pose.y==-7 && label_pose.scale==.5f,
                        "boss title scale and mapless label pose survive restart");
                const auto& group=restored.dungeon_map.prompt_group;
                Require(group.x==-17&&group.y==9&&group.scale==.75f&&group.icon_scale==1.5f,
                        "global dungeon button adjustments roundtrip independently");
                Require(p.x==23&&p.y==-11&&p.scale==migrated.scale&&
                        p.icon_scale==migrated.icon_scale&&p.spacing==migrated.spacing,
                        "saved map values override later Notebook changes");
                Require(restored.notebook_live.prompt_scale==1.9f&&restored.notebook_live.prompt_y==40,
                        "Notebook preferences remain independent");
            }
        }
        {
            QTemporaryDir directory;
            const auto path=directory.filePath("hud-menu-isolation.json");
            const auto read=[&] {
                QFile file(path);Require(file.open(QIODevice::ReadOnly),"read menu settings fixture");
                return QJsonDocument::fromJson(file.readAll()).object();
            };
            const auto menu_values=[](const QJsonObject& object,bool notebook_only=false) {
                QJsonObject result;
                for(auto it=object.begin();it!=object.end();++it) {
                    const auto key=it.key();
                    if(key.startsWith("notebook_")||(!notebook_only&&
                       (key.startsWith("dungeon_map_")||key.startsWith("world_map_")||
                        key.startsWith("inventory_map_prompt"))))result.insert(key,it.value());
                }
                return result;
            };
            for(bool modern:{false,true}) {
                QJsonObject original{{"version",1},
                    {"notebook_buttons_x",53},{"notebook_prompt_y",12},
                    {"notebook_map_prompt_y",-16},{"notebook_buttons_scale",1.25},
                    {"notebook_buttons_icon_scale",.75},{"notebook_popup_width",1.5},
                    {"notebook_live_0_x",21},{"notebook_live_0_y",-7},{"notebook_live_0_scale",.75},
                    {"dungeon_map_0_x",33},{"dungeon_map_0_y",-15},{"dungeon_map_0_scale",.75},
                    {"world_map_soaring_native_x",-11},{"world_map_soaring_native_y",17},{"world_map_soaring_native_scale",1.25},
                    {"world_map_soaring_select_x",8},{"world_map_soaring_select_y",-9},{"world_map_soaring_select_scale",.75},
                    {"world_map_banner_x",23},{"world_map_banner_y",-17},{"world_map_banner_scale",1.25},
                    {"world_map_native_zoom_x",-18},{"world_map_native_zoom_scale",1.5},
                    {"world_map_zoom_prompt_x",26},{"inventory_map_prompt_y",-29}};
                if(modern) {
                    original.insert("dungeon_map_prompts_x",-37);
                    original.insert("dungeon_map_prompts_scale",.75);
                    original.insert("dungeon_map_prompts_icon_scale",1.5);
                    original.insert("dungeon_map_prompts_spacing",31);
                }
                QFile file(path);Require(file.open(QIODevice::WriteOnly),"write menu isolation fixture");
                file.write(QJsonDocument(original).toJson());file.close();
                MM3D::Settings settings;Require(settings.Load(path)&&settings.Save(path),"menu profile roundtrip");
                const auto saved=read();
                for(auto it=original.begin();it!=original.end();++it)
                    Require(saved.value(it.key())==it.value(),"custom legacy menu values retained");
                const auto menus=menu_values(saved);
                settings.player_hud.authored.overall=1.1f;settings.player_hud.player.overall=1.2f;
                settings.player_hud.player.magic_width=2;settings.player_hud.player.parts[MM3D::HudAdjustments::Minimap].x=37;
                Require(settings.Save(path)&&menu_values(read())==menus,"HUD edits cannot alter map or Notebook settings");
                MM3D::HudAdjustments::Reset(settings.player_hud,true);
                Require(settings.Save(path)&&menu_values(read())==menus,"F2 reset cannot alter map or Notebook settings");
                MM3D::Settings restarted;Require(restarted.Load(path),"menu isolation restart");
                // The legacy inheritance is captured on first save. Later
                // Notebook edits must never move or resize the dungeon hints.
                restarted.notebook_live.prompt_scale=1.75f;
                restarted.notebook_live.prompt_y=43;
                Require(restarted.notebook_live.background_darkness==0.f,"legacy notebook background brightness");
                restarted.notebook_live.background_darkness=.65f;
                const auto map_scale=restarted.dungeon_map.prompts.scale;
                const auto map_spacing=restarted.dungeon_map.prompts.spacing;
                Require(!restarted.notebook_live.show_tenth_event_row,"legacy layouts default to nine event rows");
                restarted.notebook_live.show_tenth_event_row=true;
                Require(!restarted.notebook_live.immediate_event_exit,"legacy layouts keep the native exit timing");
                restarted.banners.settled_location_text=true;
                restarted.notebook_live.enlarge_schedule_row=true;restarted.notebook_live.smooth_schedule_scroll=false;restarted.notebook_live.schedule_scroll_seconds=.24f;
                restarted.header_clock={true,true,12.f,2.5f,8.f};
                restarted.notebook_live.smooth_scroll=false;restarted.notebook_live.scroll_seconds=.21f;
                restarted.notebook_live.event_focus_seconds=.24f;
                restarted.notebook_live.immediate_event_exit=true;
                restarted.notebook_live.hide_event_colors=true;
                restarted.notebook_live.extend_last_event_color=true;
                restarted.notebook_live.fade_last_event_color=true;
                restarted.notebook_live.event_fade_rows=.75f;
                const auto old_card=restarted.notebook_live.poses[MM3D::NativeNotebook::ScheduleCard];
                const auto old_description=restarted.notebook_live.poses[1];
                Require(old_card.x==old_description.x && old_card.y==old_description.y &&
                        old_card.scale==old_description.scale,"legacy schedule card inherits description placement");
                restarted.notebook_live.poses[MM3D::NativeNotebook::ScheduleCard]={18,-4,.86f};
                restarted.notebook_live.poses[MM3D::NativeNotebook::AlarmCard]={-9.5f,14.f,1.7f};
                restarted.notebook_live.alarm_speed=2.f;
                restarted.notebook_live.alarm_ease_in=.05f;
                restarted.notebook_live.alarm_ease_out=.16f;
                Require(restarted.Save(path),"Notebook edit saves");
                MM3D::Settings again;Require(again.Load(path),"Notebook edit reloads");
                const auto& schedule_card=again.notebook_live.poses[MM3D::NativeNotebook::ScheduleCard];
                Require(schedule_card.x==18 && schedule_card.y==-4 && schedule_card.scale==.86f,
                        "resting schedule card placement survives restart");
                const auto& alarm_card=again.notebook_live.poses[MM3D::NativeNotebook::AlarmCard];
                Require(alarm_card.x==-9.5f && alarm_card.y==14.f && alarm_card.scale==1.7f &&
                        again.notebook_live.alarm_speed==2.f && again.notebook_live.alarm_ease_in==.05f &&
                        again.notebook_live.alarm_ease_out==.16f,"alarm card placement and animation survive restart");
                Require(again.notebook_live.show_tenth_event_row,"tenth event row preference persists");
                Require(again.banners.settled_location_text,"location banner entrance setting persists");
                Require(again.notebook_live.enlarge_schedule_row && !again.notebook_live.smooth_schedule_scroll && again.notebook_live.schedule_scroll_seconds==.24f,"schedule scroll settings persist");
                Require(again.header_clock.rotate_sun && again.header_clock.sun_rpm==12.f && again.header_clock.rock_moon && again.header_clock.moon_degrees==2.5f && again.header_clock.moon_seconds==8.f,"sun rotation settings persist");
                Require(!again.notebook_live.smooth_scroll && again.notebook_live.scroll_seconds==.21f,"event list scroll settings persist");
                Require(again.notebook_live.event_focus_seconds==.24f,"event card transition duration persists");
                Require(again.notebook_live.immediate_event_exit,"immediate event exit preference persists");
                Require(again.notebook_live.hide_event_colors,"event row color preference persists");
                Require(again.notebook_live.fade_last_event_color && again.notebook_live.event_fade_rows==.75f,"event fade preferences persist");
                Require(again.notebook_live.extend_last_event_color,"last event background preference persists");
                Require(again.notebook_live.background_darkness==.65f,"notebook darkness survives restart");
                Require(again.dungeon_map.prompts.scale==map_scale&&again.dungeon_map.prompts.spacing==map_spacing,
                        "Notebook edits do not resize migrated map buttons");
                const auto notebook=menu_values(read(),true);
                again.dungeon_map.prompts.scale=1.5f;again.dungeon_map.prompts.spacing=17;
                Require(again.Save(path)&&menu_values(read(),true)==notebook,
                        "map button edits do not alter Notebook settings");
            }
        }
        {
            QTemporaryDir directory;
            const auto path=directory.filePath("photos.json");
            QFile file(path);Require(file.open(QIODevice::WriteOnly),"photo setting fixture");
            file.write(R"({"version":1,"hd_pictograph_photos":false,"fix_bloom":false,"free_camera_axes":-1,"l_targeting":-1,"first_person_axes":2})");file.close();
            MM3D::Settings settings;
            Require(settings.stick_click_controls && !settings.Load(directory.filePath("missing.json")) &&
                    settings.stick_click_controls,"missing settings keep new-user stick controls");
            Require(settings.hd_font && settings.hd_text_types == MM3D::HDFont::AllTypes && settings.hd_custom_overrides,
                    "new profiles enable all HD text and texture pack overrides");
            Require(settings.controller_rumble && settings.rumble_strength == 100, "new profiles default to full rumble");
            Require(settings.Load(path) && settings.controller_rumble, "old profile loads");
            Require(!settings.Values().contains("hd_pictograph_photos") && !settings.Values().contains("fix_bloom"),
                    "obsolete graphics opt-outs are discarded");
            Require(settings.game_controls == MM3D::GameControls::Values{0,0,2,0,0},
                    "legacy inherited controls use global defaults and keep explicit selections");
            Require(settings.hd_text_scale == 4, "old profiles retain 4x HD lettering");
            Require(settings.hd_hud_clock, "existing profiles enable the HD gameplay clock with HD fonts");
            Require(settings.hd_counter_extra_border == 0, "old profiles retain the original counter outlines");
            Require(settings.hd_prompt_digit_border == MM3D::HDFont::BaseStrokeRadius, "old profiles retain the original prompt outline");
            Require(file.open(QIODevice::WriteOnly), "legacy custom outline fixture");
            file.write(R"({"version":1,"hd_counter_extra_border":4})");
            file.close();
            Require(settings.Load(path) && settings.hd_prompt_digit_border == MM3D::HDFont::BaseStrokeRadius + 4,
                    "legacy custom thickness carries over to the independent prompt border");
            for(float inset:{0.f,.5f}) {
                for(unsigned digit=0;digit<10;++digit)
                    Require(MM3D::CounterFont::PictogramDigit(96+16*digit+inset,64+inset,16-2*inset,16-2*inset),
                            "each dialogue and clock digit selects the outlined row");
                for(float y:{0.f,16.f,32.f,48.f,80.f,96.f})
                    Require(!MM3D::CounterFont::PictogramDigit(112+inset,y+inset,16-2*inset,16-2*inset),
                            "other pictograms retain native sampling");
                Require(!MM3D::CounterFont::PictogramDigit(80+inset,64+inset,16-2*inset,16-2*inset),
                        "left neighbor of the number row stays native");
                for (unsigned digit=0; digit<10; ++digit) {
                    Require(MM3D::CounterFont::MenuClockCell(12*digit+inset,48+inset,12-2*inset,24-2*inset),
                            "banner clock digit pane");
                    Require(!MM3D::CounterFont::MenuClockCell(12*digit+inset,50+inset,12-2*inset,22-2*inset),
                            "regular counter keeps its own font on the shared sheet");
                }
                for (unsigned row = 0; row < 9; ++row) {
                    for (unsigned col = 0; col < 8; ++col) {
                        const bool is_word = col < (row < 2 ? 5u : 4u);
                        Require(MM3D::CounterFont::ActionPromptCell(64*col+inset,94+18*row+inset,
                                    64-2*inset,18-2*inset) == is_word, "HUD action word atlas coordinates");
                    }
                }
                for (unsigned digit = 0; digit < 8; ++digit) {
                    const float x = 384 + 16*digit + inset;
                    Require(MM3D::CounterFont::ActionDigitCell(x,240+inset,16-2*inset,16-2*inset),
                            "A action button number frame");
                    Require(MM3D::CounterFont::ActionDigitCell(x,238+inset,16-2*inset,18-2*inset),
                            "B action button number frame");
                }
                Require(!MM3D::CounterFont::ActionDigitCell(368+inset,240+inset,16-2*inset,16-2*inset),
                        "arrow beside the action digits stays native");
                Require(!MM3D::CounterFont::ActionPromptCell(8+inset,inset,38-2*inset,38-2*inset),
                        "native A button bubble is independent of its action word");
                Require(MM3D::CounterFont::MenuClockCell(120+inset,52+inset,8-2*inset,20-2*inset),
                        "banner clock separator pane");
                Require(MM3D::CounterFont::MenuTitleCell(inset,32+inset,144-2*inset,24-2*inset),
                        "Song of Double Time banner title");
                for (float x : {0.f,144.f,288.f})
                    for (float y : {32.f,56.f,80.f,104.f})
                        Require(MM3D::CounterFont::MenuTitleCell(x+inset,y+inset,144-2*inset,24-2*inset)
                                    == !(x==288 && y==32),
                                "shared header titles exclude the navigation symbols");
                for(float x:{448.f,468.f,488.f})
                    Require(MM3D::CounterFont::FileDetailCounter(x+inset,176+inset,20-2*inset,20-2*inset),"file badge atlas coordinates");
                for (float x : {244.f,288.f,332.f})
                    Require(MM3D::CounterFont::FileDetailCounter(x+inset,184+inset,44-2*inset,24-2*inset),
                            "file summary selects HD lettering on all three days");
                Require(MM3D::CounterFont::FileDetailCounter(264+inset,48+inset,32-2*inset,16-2*inset),"mask denominator atlas coordinates");
                Require(!MM3D::CounterFont::FileDetailCounter(265+inset,48+inset,32-2*inset,16-2*inset),"adjacent file art stays native");
            }
            for(bool enabled:{false,true}) {
                settings.inventory_menu.help.vignette={enabled,76,46,.7f};
                settings.swap_start_select=enabled; settings.swap_shoulders=!enabled;
                settings.hd_font=enabled;
                settings.hd_text_types=enabled ? MM3D::HDFont::Basic | MM3D::HDFont::WorldMap : 0;
                settings.hd_custom_overrides=!enabled;
                settings.hd_text_scale=enabled ? 1.5f : 3.f;
                settings.hd_file_name_outline=!enabled;
                settings.hd_hud_clock=!enabled;
                settings.dawn_cards={enabled,1,1,850,575,107,-.65f,!enabled};
                settings.hd_counter_extra_border=enabled ? 8 : 3;
                settings.hd_prompt_digit_border=enabled ? 0 : 13;
                settings.stick_click_controls=enabled; settings.shoulder_fire=enabled;
                settings.controller_deadzones_only=enabled;
                settings.free_aim=enabled;
                settings.disable_aim_lock_on=!enabled;
                settings.right_stick_tabs=enabled;
                settings.game_controls=enabled?MM3D::GameControls::Values{1,3,2,1,0}:MM3D::GameControls::Defaults;
                settings.controller_rumble = enabled;
                settings.rumble_strength = 37;
                Require(settings.Save(path),"photo and rumble preferences save");
                MM3D::Settings restored;
                Require(restored.Load(path)&&restored.controller_rumble==enabled,
                        "controller rumble choice survives restart");
                Require(restored.hd_file_name_outline==!enabled,"file-name outline choice survives restart");
                const auto& v=restored.inventory_menu.help.vignette;
                Require(v.enabled==enabled && v.width==76 && v.height==46 && v.opacity==.7f,"pause vignette controls survive restart");
                Require(restored.hd_text_scale == settings.hd_text_scale, "HD font resolution survives restart");
                Require(restored.hd_text_types == settings.hd_text_types && restored.hd_custom_overrides == !enabled,
                        "independent HD text choices and pack priority survive restart");
                Require(restored.hd_font == enabled, "font selection survives restart");
                Require(restored.hd_hud_clock == !enabled, "gameplay clock preference survives a restart");
                Require(restored.hd_counter_extra_border == settings.hd_counter_extra_border,
                        "counter border survives restart in either font mode");
                Require(restored.hd_prompt_digit_border == settings.hd_prompt_digit_border,
                        "prompt border survives restart independently of the counter border");
                Require(restored.dawn_cards==settings.dawn_cards,"dawn lettering controls survive restart");
                Require(restored.rumble_strength == 37, "rumble strength survives restart with rumble on or off");
                Require(restored.game_controls==settings.game_controls,"native game controls survive restart");
                Require(restored.swap_start_select==enabled && restored.swap_shoulders!=enabled,"independent control swaps survive restart");
                Require(restored.shoulder_fire==enabled,"shoulder fire preference survives restart");
                Require(restored.controller_deadzones_only==enabled,"controller deadzone choice survives restart");
                Require(restored.free_aim==enabled,"free third-person aiming survives restart");
                Require(restored.disable_aim_lock_on==!enabled,"aim lock preference survives hiding its checkbox");
                Require(restored.right_stick_tabs==enabled,"right-stick pause tabs preference survives restart");
                Require(restored.stick_click_controls==enabled,"either stick control preference survives restart");
            }
        }
        {
            QTemporaryDir directory;
            const auto path=directory.filePath("audio.json");
            const auto load=[&](QJsonObject object) {
                object.insert("version",1);
                QFile file(path);Require(file.open(QIODevice::WriteOnly),"audio fixture opens");
                file.write(QJsonDocument(object).toJson());file.close();
                MM3D::Settings settings;Require(settings.Load(path),"audio settings load");return settings;
            };
            Require(MM3D::Settings{}.hle_audio_accuracy==1,"new installations default to Balanced");
            Require(load({}).hle_audio_accuracy==1,"absent audio settings use Balanced");
            for(bool legacy:{false,true}) {
                Require(load({{"accurate_hle_audio",legacy}}).hle_audio_accuracy==1,
                    "both legacy boolean preferences migrate to Balanced");
                for(int mode=0;mode<3;++mode) {
                    auto settings=load({{"accurate_hle_audio",legacy},{"hle_audio_accuracy",mode}});
                    Require(settings.hle_audio_accuracy==1,"every old audio mode migrates to Balanced");
                    Require(settings.Save(path),"migrated preference saves");
                    MM3D::Settings restored;
                    Require(restored.Load(path)&&restored.hle_audio_accuracy==1,"migration survives reload");
                    restored.hle_audio_accuracy=2;
                    Require(restored.Save(path),"post-migration Accurate HLE selection saves");
                    MM3D::Settings chosen;
                    Require(chosen.Load(path)&&chosen.hle_audio_accuracy==2,"migration does not reset later Accurate HLE choice");
                }
            }
            for(int mode:{1,2}) {
                auto settings=load({{"hle_audio_mode_version",1},{"hle_audio_accuracy",mode},
                    {"accurate_hle_audio",mode!=2}});
                Require(settings.hle_audio_accuracy==mode,"current mode overrides obsolete boolean");
                Require(settings.Save(path),"current mode saves");
                MM3D::Settings restored;
                Require(restored.Load(path)&&restored.hle_audio_accuracy==mode,"both current modes roundtrip");
            }
            for(QJsonValue bad:{QJsonValue(0),QJsonValue(-1),QJsonValue(3),QJsonValue(1.5),QJsonValue("1"),QJsonValue(true)})
                Require(load({{"hle_audio_mode_version",1},{"accurate_hle_audio",true},{"hle_audio_accuracy",bad}}).hle_audio_accuracy==1,
                    "retired or invalid modes use Balanced");
        }
        {
            QTemporaryDir games;Require(games.isValid(),"game discovery fixture");
            const auto root=games.path();
            Require(MM3D::GameFolder::FindRom(root).isEmpty(),"no game blocks launch");
            QFile rom(games.filePath("My Game.3DS"));Require(rom.open(QIODevice::WriteOnly),"game fixture");rom.close();
            Require(MM3D::GameFolder::FindRom(root)==rom.fileName(),"game beside app with arbitrary name and case");
            QFile second(games.filePath("second.cci"));Require(second.open(QIODevice::WriteOnly),"second game fixture");second.close();
            Require(MM3D::GameFolder::FindRom(root).isEmpty(),"ambiguous games block launch");
            const auto ambiguous = MM3D::GameFolder::MissingGameMessage(root);
            Require(ambiguous.contains("My Game.3DS") && ambiguous.contains("second.cci") &&
                    ambiguous.contains("move the others"), "ambiguous game message lists files and recovery");
            QByteArray digest;
            const auto invalid = MM3D::GameFolder::VerifyCartridge(rom.fileName(), digest);
            Require(invalid.contains("My Game.3DS") && invalid.contains("complete, decrypted"),
                    "invalid game message identifies the file and supported dump");
            Require(second.remove()&&rom.remove(),"remove game fixtures");
            Require(MM3D::GameFolder::FindRom(root).isEmpty(),"removed game blocks subsequent launch");
            Require(QDir(root).mkdir("game"),"legacy game directory");
            QFile legacy(games.filePath("game/mm3d.cci"));Require(legacy.open(QIODevice::WriteOnly),"legacy game fixture");legacy.close();
            Require(MM3D::GameFolder::FindRom(root)==legacy.fileName(),"legacy portable game remains supported");
            using MM3D::GameFolder::DevUpgradeRoot;
            Require(QDir(root).mkpath("profile/user"), "prepared developer profile");
            const auto profile = QDir(games.filePath("profile")).canonicalPath();
            const auto user = games.filePath("profile/user/");
            Require(QDir(user).mkpath("setup"), "setup marker directory");
            for (int revision : {9, 10, 11, 12, 13, 14}) {
                QFile marker(user + "setup/ready.json");
                Require(marker.open(QIODevice::WriteOnly), "write setup marker");
                marker.write(QJsonDocument(QJsonObject{{"version", 1}, {"resource_version", 4},
                    {"layout_version", revision}, {"rom_sha256", "fixture"}}).toJson());
                marker.close();
                bool upgrade = false;
                const auto status = MM3D::GameFolder::ValidateSetup(user, "fixture", &upgrade);
                Require(upgrade == (revision < 14) && status.isEmpty() == (revision == 14),
                        "only previous HUD revisions need an upgrade");
            }
            Require(DevUpgradeRoot(games.filePath("profile/user/")) == profile,
                    "direct developer profile upgrades in place");
            Require(DevUpgradeRoot(games.filePath("missing/user")).isEmpty(),
                    "missing profile cannot select an upgrade root");
#ifdef Q_OS_UNIX
            Require(QFile::link(games.filePath("profile/user"), games.filePath("user")),
                    "link the build directory to the prepared profile");
            Require(DevUpgradeRoot(games.filePath("user/")) == profile,
                    "upgrade the linked profile in its real parent directory");
            Require(QFile::link(games.filePath("game"), games.filePath("profile/game-alias")) &&
                        DevUpgradeRoot(games.filePath("profile/game-alias/")).isEmpty(),
                    "never redirect an upgrade to a sibling user folder");
#endif
        }
        {
            using namespace MM3D::Notebook::Paths;
            QTemporaryDir old_folder, new_folder;
            Require(old_folder.isValid() && new_folder.isValid(), "notebook relocation fixtures");
            for(const char* name : {"Joker.Main.Play.SubMenu.gar", "Joker.gar"}) {
                const auto relative=Relative(name);
                const auto old_path=old_folder.filePath("user/"+relative);
                const auto new_path=new_folder.filePath("user/"+relative);
                Require(QDir().mkpath(QFileInfo(old_path).absolutePath()), "old notebook folder");
                QFile old_file(old_path);Require(old_file.open(QIODevice::WriteOnly),"old notebook file");
                old_file.write("old");old_file.close();
                for(const auto& saved : {QString{},relative,old_path,
                     QStringLiteral("C:\\old\\user\\")+QString(relative).replace('/', '\\')}) {
                    Require(Resolve(saved,name,new_path)==new_path,"standard source follows current user folder");
                    Require(Stored(saved,name)==relative,"standard source saved portably");
                }
                Require(!QFileInfo(new_path).exists(),"missing current file does not select existing old file");
                Require(QDir().mkpath(QFileInfo(new_path).absolutePath()),"new notebook folder");
                QFile new_file(new_path);Require(new_file.open(QIODevice::WriteOnly),"new notebook file");
                new_file.write("new");new_file.close();
                QFile resolved(Resolve(old_path,name,new_path));
                Require(resolved.open(QIODevice::ReadOnly)&&resolved.readAll()=="new","reads current installation");
                Require(Resolve(Stored(new_path,name),name,old_path)==old_path,"relative save survives another move");
                for(const auto& custom : {QStringLiteral("/chosen/custom/")+name,
                     QStringLiteral("D:\\chosen\\")+name,QStringLiteral("my-layout/")+name}) {
                    Require(Resolve(custom,name,new_path)==custom,"custom source preserved");
                    Require(Stored(custom,name)==custom,"custom source roundtrip preserved");
                }
                Require(!Standard(old_path+".backup",name),"similar custom filename is not migrated");
            }
        }
        using namespace MM3D::Widescreen;
        Require(IsTopViewport(480,400),"captured MM3D top viewport receives projection correction");
        Require(IsTopViewport(240,400),"native top viewport receives projection correction");
        Require(!IsTopViewport(240,320),"bottom viewport is not widened");
        Require(std::abs(HorizontalScale*Aspect-NativeAspect)<.00001f,"HUD proportions cancel the widescreen expansion");
        Require(1.04f*HorizontalScale<1.f,"world beyond original side plane enters the wider frustum");
        const auto wide=FitTop({0,0,1600,960},{},1600,false);
        Require(wide.GetWidth()==1600 && wide.GetHeight()==900,"16:9 fits the top slot");
        const auto beside=FitTop({0,0,1000,600},{1000,0,1800,600},1800,true);
        Require(beside.right<=1000,"wider top must not overlap a separate bottom screen");
        const auto expanded=FitTop({100,0,1100,600},{},1200,false);
        Require(expanded.GetWidth()>1000 && expanded.GetHeight()==600,"use spare horizontal space");
        MM3D::PauseClock inspection;
        inspection.SetPaused(true, 1000);
        const auto hide_deadline = inspection.Now(1000) + 5000;
        Require(inspection.Now(61000) == 1000, "inspection timer holds throughout pause");
        inspection.SetPaused(false, 61000);
        Require(inspection.Now(65999) < hide_deadline, "hide remains for five running seconds");
        Require(inspection.Now(66000) == hide_deadline, "hide expires after five running seconds");
        inspection.SetPaused(true, 67000);
        inspection.SetPaused(false, 77000);
        Require(inspection.Now(77000) == 7000, "multiple pauses excluded");
        MM3D::DrawProbe probe;
        constexpr std::uint64_t signature = 0x9b343fea686d98e0ULL;
        Require(!probe.Hide(0, signature, 6, true), "probe defaults off");
        probe.Arm(1);
        Require(!probe.Hide(1, signature, 6, true), "first occurrence preserved");
        Require(probe.Hide(1, signature, 6, true), "selected occurrence hidden");
        Require(!probe.Hide(1, signature, 6, true), "other occurrence preserved");
        Require(!probe.Hide(2, 123, 6, true), "other shader preserved");
        probe.expires.store(0);
        Require(!probe.Hide(2, signature, 6, true), "expiry restores rendering");
        for (const int hz : {60, 90, 120}) {
            MM3D::Timing timing;
            for (int i = 0; i <= hz * 4; ++i)
                timing.Present(double(i) / hz, static_cast<std::uint64_t>(i * 30 / hz), true);
            Require(std::abs(timing.host_fps - hz) < .01, "host cadence");
            Require(std::abs(timing.guest_fps - 30) < 1.01, "independent 30 Hz guest cadence");
            Require(timing.host_frames == static_cast<unsigned>(hz * 4 + 1), "once per present");
            Require(std::abs(timing.rendered_fps - hz) < .01, "output includes interpolated frames");
            for (int i = 1; i <= hz; ++i)
                timing.Present(4. + double(i) / hz, 120 + i * 30 / hz, i % 2 == 0);
            Require(std::abs(timing.rendered_fps - hz / 2.) < 1., "idle repeats and missed presents do not inflate output FPS");
            timing.Present(6, 0, false);
            Require(timing.guest_fps == 0, "new guest resets timing without underflow");
        }
        MM3D::ResetGuestFrames();
        for (int i = 0; i < 30; ++i) MM3D::OnGuestFrame();
        Require(MM3D::guest_frames == 30, "guest observation counter");
        Require(!MM3D::ToggleOverlay(), "F1 passes through when unavailable");
        MM3D::presentation_available = true;
        Require(MM3D::ToggleOverlay() && MM3D::overlay_visible, "F1 opens");
        Require(MM3D::ToggleOverlay() && !MM3D::overlay_visible, "F1 closes");
        Require(MM3D::guest_frames == 30, "UI cannot advance guest frames");
        MM3D::OnGuestFrame(1033333);
        Require(MM3D::guest_frames == 31 && MM3D::guest_frame_time_us == 1033333,
                "completed guest frame retains emulated submission time");
        MM3D::ResetGuestFrames();
        Require(MM3D::guest_frames == 0 && MM3D::guest_frame_time_us == -1,
                "reset cannot retain another session's cadence timestamp");
        QTemporaryDir directory;
        Require(directory.isValid(), "temporary directory");
        const auto path = directory.filePath("settings.json");
        // Synthetic PICA DP4 c20 and MOV with relative c24. No guest code.
        const std::array<std::uint32_t, 2> code{(2u << 26) | (52u << 12),
                                                (0x13u << 26) | (56u << 12) | (1u << 19)};
        const auto usage = MM3D::Trace::AnalyzeUsage(code);
        Require(usage.direct[20] && usage.dot[20] && usage.relative_base[24] && !usage.direct[24],
                "static direct versus relative uniform references");
        MM3D::Trace::Uniforms uniforms{};
        MM3D::Trace::Start();
        MM3D::Trace::Observe(10, 1, 2, 36, true, uniforms);
        uniforms[12][3] = 4;
        MM3D::Trace::Observe(11, 1, 2, 36, true, uniforms);
        MM3D::Trace::Observe(11, 1, 2, 36, true, uniforms);
        MM3D::Trace::Observe(12, 1, 2, 36, false, uniforms);
        MM3D::Trace::Observe(310, 1, 2, 36, true, uniforms);
        Require(!MM3D::Trace::active.load(), "trace frame cap");
        const auto trace_path = directory.filePath("trace.json");
        Require(MM3D::Trace::Export(trace_path), "trace export");
        QFile trace_file(trace_path);
        Require(trace_file.open(QIODevice::ReadOnly), "read trace");
        const auto trace = QJsonDocument::fromJson(trace_file.readAll()).object();
        const auto group = trace["groups"].toArray().first().toObject();
        Require(trace["fallback_draws"].toInt() == 1, "fallback count");
        Require(group["repeated_in_frame"].toInt() == 1, "ambiguous draw signatures");
        Require(group["changing_slots"].toArray().first().toObject()["slot"].toInt() == 12,
                "synthetic transform slot detected");
        MM3D::Trace::Start();
        MM3D::Trace::Observe(50, 1, 2, 36, true, uniforms);
        MM3D::Trace::Observe(0, 1, 2, 36, true, uniforms);
        Require(!MM3D::Trace::active.load(), "trace session rollback stops capture");
        const auto camera_path = directory.filePath("camera.json");
        MM3D::CameraCapture::Start(0);
        uniforms[12] = {1.25f, 2.f, 3.f, 4.f};
        MM3D::CameraCapture::Observe(100, 1, 2, 36, true, 240, 320, 0, uniforms);
        MM3D::CameraCapture::Observe(100, 1, 2, 36, false, 480, 400, 0, uniforms);
        MM3D::CameraCapture::Observe(100, 1, 2, 36, true, 480, 400, 0, uniforms);
        Require(!MM3D::CameraCapture::Export(camera_path, "test"), "active capture cannot export");
        MM3D::CameraCapture::Observe(110, 1, 2, 36, true, 480, 400, 0, uniforms);
        Require(!MM3D::CameraCapture::active.load(), "camera capture stops at ten frames");
        Require(MM3D::CameraCapture::Export(camera_path, "test"), "camera export");
        QFile camera_file(camera_path);
        Require(camera_file.open(QIODevice::ReadOnly), "read camera capture");
        const auto camera = QJsonDocument::fromJson(camera_file.readAll()).object();
        const auto camera_draws = camera["draws"].toArray();
        Require(camera_draws.size() == 1 && camera["fallback_draws"].toInt() == 1,
                "camera excludes bottom draws and counts software fallback");
        Require(camera_draws[0].toObject()["uniforms"].toArray()[12].toArray()[0].toDouble() == 1.25,
                "camera exports actual pre-correction constants");
        MM3D::CameraCapture::Start(0);
        MM3D::CameraCapture::Observe(100, 1, 2, 36, true, 480, 400, 0, uniforms);
        MM3D::CameraCapture::Observe(0, 1, 2, 36, true, 480, 400, 0, uniforms);
        Require(!MM3D::CameraCapture::active.load(), "camera session reset stops capture");
        MM3D::CameraCapture::Start(0, true);
        MM3D::CameraCapture::ObserveUpload(200, 0x89b1ab98da3d9241ULL, 0x20001000, 0x20001008,
            0, true, 0x401a827a, false, {});
        MM3D::CameraCapture::ObserveUpload(200, 0x89b1ab98da3d9241ULL, 0x20001000, 0x20001018,
            0, true, 0, true, {0.f, 2.4142137f, 0.f, 0.f});
        MM3D::CameraCapture::ObserveUpload(200, 1, 0, 0, 4, true, 0, true, {});
        MM3D::CameraCapture::Stop();
        camera_file.close();
        Require(MM3D::CameraCapture::Export(camera_path, "uploads"), "upload trace export");
        Require(camera_file.open(QIODevice::ReadOnly), "read upload trace");
        const auto upload_doc = QJsonDocument::fromJson(camera_file.readAll()).object();
        const auto words = upload_doc["projection_upload_words"].toArray();
        Require(words.size() == 2, "only projection slots recorded");
        Require(words[0].toObject()["word_physical"].toString() == "20001008" &&
                words[0].toObject()["raw_word"].toString() == "401a827a" &&
                words[0].toObject()["decoded_xyzw"].toArray().isEmpty(), "raw source word preserved without premature decode");
        Require(words[1].toObject()["decoded_xyzw"].toArray()[1].toDouble() > 2.414,
                "completed projection row exported");
        MM3D::CameraCapture::Start(0, true);
        for(unsigned i=0; i<16385; ++i)
            MM3D::CameraCapture::ObserveUpload(200, 1, 0x20001000, 0x20001008, 0, true, i, false, {});
        MM3D::CameraCapture::Stop();
        camera_file.close();
        Require(MM3D::CameraCapture::Export(camera_path, "bounded"), "bounded upload export");
        Require(camera_file.open(QIODevice::ReadOnly), "read bounded upload trace");
        const auto bounded = QJsonDocument::fromJson(camera_file.readAll()).object();
        Require(bounded["uploads_truncated"].toBool() &&
                bounded["projection_upload_words"].toArray().size() == 16384, "upload trace memory bound and truncation marker");
        MM3D::CameraCapture::Start(0, false, 1000);
        const MM3D::CameraCapture::DrawSource draw_source{
            .vertex_base=0x20001000, .first_vertex=3, .last_vertex=20,
            .index_offset=64, .topology=1, .indexed=true, .index16=true, .valid=true};
        MM3D::CameraCapture::Observe(300, 1, 2, 36, true, 480, 400, 0, uniforms, draw_source);
        MM3D::CameraCapture::Observe(359, 1, 2, 36, true, 480, 400, 0, uniforms, draw_source);
        Require(MM3D::CameraCapture::active.load(), "temporal capture survives beyond ten frames");
        MM3D::CameraCapture::Observe(360, 1, 2, 36, true, 480, 400, 0, uniforms, draw_source);
        Require(!MM3D::CameraCapture::active.load(), "temporal frame limit clamps to sixty");
        const auto temporal_path=directory.filePath("interpolation.json");
        Require(MM3D::CameraCapture::Export(temporal_path, "camera orbit"), "temporal export");
        QFile temporal_file(temporal_path);
        Require(temporal_file.open(QIODevice::ReadOnly), "read temporal capture");
        const auto temporal=QJsonDocument::fromJson(temporal_file.readAll()).object();
        Require(temporal["schema"].toInt()==4 && temporal["requested_frames"].toInt()==60,
                "temporal schema and bounded frame limit exported");
        const auto temporal_draws=temporal["draws"].toArray();
        Require(temporal_draws.size()==2,"terminal frame not partially captured");
        const auto source=temporal_draws[0].toObject()["source"].toObject();
        Require(source["vertex_base"].toString()=="20001000" && source["first_vertex"].toInt()==3 &&
                source["last_vertex"].toInt()==20 && source["index_offset"].toInt()==64 &&
                source["topology"].toInt()==1 && source["indexed"].toBool() &&
                source["index16"].toBool() && source["valid"].toBool(),
                "draw source metadata survives export without modifying constants");
        MM3D::CameraCapture::StartInterpolation(0);
        Require(MM3D::CameraLive::capture_requested.load(), "orbit requests direct CPU camera sampling");
        uniforms[3]={0,0,-1,0};
        for(unsigned frame=500;frame<620;++frame)
            MM3D::CameraCapture::Observe(frame,1,2,36,true,480,400,0,uniforms,draw_source);
        Require(MM3D::CameraCapture::active.load(), "orbit does not stop at sixty frames");
        MM3D::CameraCapture::Stop();
        Require(!MM3D::CameraLive::capture_requested.load(), "stop releases CPU camera sampling request");
        const auto orbit_path=directory.filePath("orbit.json");
        Require(MM3D::CameraCapture::Export(orbit_path,"orbit"), "orbit export");
        QFile orbit_file(orbit_path);
        Require(orbit_file.open(QIODevice::ReadOnly), "read orbit export");
        const auto orbit=QJsonDocument::fromJson(orbit_file.readAll()).object();
        Require(orbit["capture_seconds"].toInt()==20 && orbit["requested_frames"].isNull(),
                "orbit uses twenty-second window instead of frame cutoff");
        Require(orbit["camera_frames"].toArray().size()==120 && orbit["draws"].toArray().size()==12,
                "camera timeline continuous while expensive draw samples are sparse");
        const auto camera_frame=orbit["camera_frames"].toArray()[0].toObject();
        Require(camera_frame.contains("elapsed_ms") && camera_frame["cpu"].toObject().contains("sample_age_ms") &&
                camera_frame["render_candidates"].toArray().size()==1,
                "timestamp, CPU freshness and renderer candidate recorded together");
        MM3D::CameraCapture::Start(0);
        Require(!MM3D::CameraCapture::UploadsActive(), "ordinary capture restores normal command path");
        MM3D::CameraCapture::Stop();
        Require(MM3D::CameraWriter::Matches(0x401a827a) && !MM3D::CameraWriter::Matches(0),
                "CPU writer matches captured coefficient, excludes unrelated values");
        MM3D::CameraWriter::Start(0);
        Require(MM3D::CameraWriter::ShouldTrace(), "CPU writer starts without delay for tests");
        MM3D::CameraWriter::Hit writer_hit;
        writer_hit.instruction = {0x105000, 0x106000, 0x10001000, false};
        writer_hit.value = 0x401a827a; writer_hit.address = 0x14003c74;
        writer_hit.process = 1; writer_hit.stack[0] = 0x107000; writer_hit.stack_valid = 1;
        MM3D::CameraWriter::Observe(writer_hit);
        MM3D::CameraWriter::Observe(writer_hit);
        const auto writer_path = directory.filePath("writers.json");
        Require(!MM3D::CameraWriter::Export(writer_path), "CPU writer refuses active export");
        MM3D::CameraWriter::Stop();
        Require(!MM3D::CameraWriter::ShouldTrace(), "CPU writer stop restores normal mode");
        Require(MM3D::CameraWriter::Export(writer_path), "CPU writer export");
        QFile writer_file(writer_path);
        Require(writer_file.open(QIODevice::ReadOnly), "read CPU writer export");
        const auto writer_doc = QJsonDocument::fromJson(writer_file.readAll()).object();
        const auto writer_hits = writer_doc["hits"].toArray();
        Require(writer_hits.size()==1 && writer_doc["duplicate_writes"].toInt()==1, "CPU writer deduplicates repeated copies");
        Require(writer_hits[0].toObject()["pc"].toString()=="105000" &&
                writer_hits[0].toObject()["destination_virtual"].toString()=="14003c74", "CPU writer preserves PC and virtual destination");
        Require(writer_hits[0].toObject()["stack_words"].toArray()[1].isNull(), "unreadable stack words stay null");
        MM3D::CameraWriter::Start(0);
        for(unsigned i=0;i<128;++i) {
            writer_hit.address = 0x14000000 + i*4;
            MM3D::CameraWriter::Observe(writer_hit);
        }
        Require(!MM3D::CameraWriter::active.load(), "CPU writer stops at bounded hit count");
        MM3D::Settings settings;
        Require(settings.stick_click_controls,"new installations default to stick-click controls");
        settings.stick_click_controls=true;
        const auto default_photo=settings.inventory_menu.gear.poses[MM3D::GearMenu::Photo];
        Require(default_photo.x==78.7f&&default_photo.y==-20.6f&&default_photo.scale==.88f,
                "photo defaults to released right-side layout");
        Require(!settings.disable_fog,"distance fog is enabled by default");
        settings.disable_fog=true;
        Require(settings.interpolation_60fps,"interpolation is enabled for new installations");
        Require(settings.interpolation_cpu_vertices,"CPU interpolation is the default method");
        settings.interpolation_60fps=true;
        settings.interpolation_cpu_vertices=true;
        Require(settings.game_camera_fov==65.f,"release camera zoom defaults to 65 degrees");
        Require(!settings.classic_saving&&!settings.classic_double_time&&
                settings.sword_activate_owls&&!settings.disable_bomber_approach,"Restoration defaults");
        Require(settings.difficulty.damage_multiplier==1&&settings.difficulty.heart_drop_rate==10&&settings.difficulty.rupee_drop_rate==10&&
                !settings.difficulty.disable_fairy_drops&&settings.difficulty.magic_drop_rate==10&&settings.difficulty.ammo_drop_rate==10&&
                !settings.difficulty.lose_rupees_on_death && !settings.difficulty.world_ends_on_death && settings.difficulty.hours_lost_on_death == 0,
                "difficulty modifiers default off");
        {
            MM3D::Settings penalty;
            QJsonObject profile{{"version", 1}, {"advance_six_hours_on_death", false}};
            Require(penalty.Load(profile) && penalty.difficulty.hours_lost_on_death == 0, "legacy penalty off");
            profile["advance_six_hours_on_death"] = true;
            Require(penalty.Load(profile) && penalty.difficulty.hours_lost_on_death == 6, "legacy penalty on");
            for (int hours = -1; hours <= 7; ++hours) {
                profile["hours_lost_on_death"] = hours;
                Require(penalty.Load(profile) && penalty.difficulty.hours_lost_on_death == std::clamp(hours, 0, 6),
                        "slider takes precedence over legacy penalty and stays in range");
                const auto saved = penalty.Values();
                Require(!saved.contains("advance_six_hours_on_death") &&
                            saved["hours_lost_on_death"].toInt(-1) == std::clamp(hours, 0, 6),
                        "save only the numeric death penalty");
            }
        }
        {
            MM3D::Settings drops;
            QJsonObject profile{{"version", 1}, {"disable_heart_drops", true}, {"disable_rupee_drops", false},
                                {"disable_magic_drops", true}, {"disable_ammo_pickups", true}, {"disable_fairy_drops", true}};
            Require(drops.Load(profile) && drops.difficulty.heart_drop_rate == 0 && drops.difficulty.rupee_drop_rate == 10 &&
                    drops.difficulty.magic_drop_rate == 0 && drops.difficulty.ammo_drop_rate == 0 && drops.difficulty.disable_fairy_drops,
                    "legacy drop switches retain their effect");
            profile["heart_drop_rate"] = 7;
            profile["rupee_drop_rate"] = -4;
            profile["magic_drop_rate"] = 12;
            profile["ammo_drop_rate"] = 3;
            Require(drops.Load(profile) && drops.difficulty.heart_drop_rate == 7 && drops.difficulty.rupee_drop_rate == 0 &&
                    drops.difficulty.magic_drop_rate == 10 && drops.difficulty.ammo_drop_rate == 3,
                    "drop sliders override legacy switches and clamp to 0 through 10");
            MM3D::Settings restored;
            Require(restored.Load(drops.Values()) && restored.difficulty.heart_drop_rate == 7 && restored.difficulty.rupee_drop_rate == 0 &&
                    restored.difficulty.magic_drop_rate == 10 && restored.difficulty.ammo_drop_rate == 3 && restored.difficulty.disable_fairy_drops,
                    "drop rates and independent fairy toggle round trip");
        }
        Require(settings.difficulty.special_rupee_drop_rate == 10 && !settings.difficulty.reduce_curiosity_payouts, "default special rewards and sale prices");
        Require(!settings.difficulty.reduce_light_arrow_rewards, "Light Arrow reward reduction defaults off");
        Require(!settings.difficulty.harder_minigames.enabled && !settings.difficulty.harder_minigames.AnySelected(),
                "new profiles start with harder minigames off and unchecked");
        {
            MM3D::Settings profile;
            auto& games = profile.difficulty.harder_minigames;
            const QJsonObject legacy{{"version", 1}, {"harder_koume_targets", true},
                                     {"harder_spirit_house", true}};
            Require(profile.Load(legacy) && games.enabled && games.Active().koume_targets &&
                        games.Active().spirit_house && !games.Active().deku_playground && !games.Active().romani_ranch &&
                        !games.Active().fisherman && !games.Active().beaver_race,
                    "older profiles retain only the harder minigames they selected");
            games.SetEnabled(false);
            Require(!games.Active().AnySelected() && games.koume_targets && games.spirit_house,
                    "disabling the group pauses all rules without clearing the selection");
            MM3D::Settings reopened;
            auto& saved = reopened.difficulty.harder_minigames;
            Require(reopened.Load(profile.Values()) && !saved.enabled && !saved.Active().AnySelected(),
                    "a disabled group stays disabled after reloading");
            saved.SetEnabled(true);
            Require(saved.Active().koume_targets && saved.Active().spirit_house &&
                        !saved.Active().deku_playground && !saved.Active().treasure_chest_shop &&
                        !saved.Active().romani_ranch,
                    "re-enabling restores a custom selection");
            Require(profile.Load(QJsonObject{{"version", 1}, {"harder_koume_targets", false}}) &&
                        !games.enabled && !games.AnySelected(),
                    "legacy profiles with no harder games stay off");
        }
        Require(!settings.difficulty.limit_repeat_chest_rupees && settings.difficulty.boss_damage_multiplier == 0,
                "default chests and inherited boss damage");
        {
            MM3D::Settings profile;
            Require(profile.Load(QJsonObject{{"version", 1}, {"damage_multiplier", 4}}) &&
                    profile.difficulty.temple_fairy_hearts == 3 &&
                    profile.difficulty.magic_consumption_multiplier == 1 &&
                    profile.difficulty.boss_damage_multiplier == 0 && !profile.difficulty.limit_repeat_chest_rupees &&
                    !profile.difficulty.reduce_light_arrow_rewards,
                    "existing difficulty profiles inherit damage and leave chests alone");
            profile.difficulty.limit_repeat_chest_rupees = true;
            profile.difficulty.special_rupee_drop_rate = 3;
            profile.difficulty.reduce_curiosity_payouts = true;
            profile.difficulty.reduce_light_arrow_rewards = true;
            profile.difficulty.harder_minigames.SetEnabled(true);
            profile.difficulty.magic_consumption_multiplier = 1.75f;
            profile.difficulty.boss_damage_multiplier = 3;
            profile.difficulty.temple_fairy_hearts = 0;
            MM3D::Settings restored;
            Require(restored.Load(profile.Values()), "load difficulty settings");
            const auto games = restored.difficulty.harder_minigames.Active();
            Require(games.deku_playground && games.honey_darling && games.koume_targets &&
                        games.town_shooting_gallery && games.swamp_shooting_gallery &&
                        games.spirit_house && games.swordsman_school && games.doggy_racetrack &&
                        games.treasure_chest_shop && games.romani_ranch && games.fisherman && games.beaver_race,
                    "first enable selects all minigames and persists them");
            Require(restored.difficulty.magic_consumption_multiplier == 1.75f &&
                    restored.difficulty.boss_damage_multiplier == 3 &&
                    restored.difficulty.temple_fairy_hearts == 0 && restored.difficulty.bottled_fairy_hearts == 10 &&
                    restored.difficulty.damage_multiplier == 4 && restored.difficulty.limit_repeat_chest_rupees &&
                    restored.difficulty.special_rupee_drop_rate == 3 && restored.difficulty.reduce_curiosity_payouts && restored.difficulty.reduce_light_arrow_rewards,
                    "difficulty settings round trip");
            for (bool enabled : {false, true}) {
                QJsonObject legacy{{"version", 1}, {"quick_spin_uses_magic", enabled}};
                Require(restored.Load(legacy) && restored.difficulty.quick_spin_magic_units == (enabled ? 2 : 0),
                        "legacy quick spin checkbox maps to Off or 1x");
                for (int units = -1; units <= 9; ++units) {
                    legacy.insert("quick_spin_magic_units", units);
                    Require(restored.Load(legacy) &&
                                restored.difficulty.quick_spin_magic_units == std::clamp(units, 0, 8),
                            "quick spin slider takes priority and clamps to its range");
                    const auto saved = restored.Values();
                    Require(!saved.contains("quick_spin_uses_magic") &&
                                saved.value("quick_spin_magic_units").toInt(-1) == std::clamp(units, 0, 8),
                            "save only the numeric quick spin cost");
                }
            }
            for (int hearts : {-1, 1, 3, 20, 21}) {
                Require(restored.Load(QJsonObject{{"version", 1}, {"temple_fairy_hearts", hearts}}) &&
                            restored.difficulty.temple_fairy_hearts == std::clamp(hearts, 0, 20),
                        "temple fairy healing stays in range");
            }
            for (double value : {-1., 1., 1.25, 1.49, 1.50, 1.75, 2., 3., 5.}) {
                const double expected = value == 1.49 ? 1.5 : std::clamp(value, 1., 2.);
                Require(restored.Load(QJsonObject{{"version", 1}, {"magic_consumption_multiplier", value}}) &&
                        restored.difficulty.magic_consumption_multiplier == expected,
                        "magic consumption snaps to quarter steps and clamps old profiles");
            }
        }
        Require(!settings.difficulty.stop_time_in_dungeons,"dungeon clock pause defaults off");
        Require(!settings.difficulty.fast_time,"fast time defaults off");
        Require(!settings.depth_of_field.enabled&&!settings.ambient_occlusion.enabled,"scene effects default off");
        {
            auto p=MM3D::CameraMidpoint::Identity();
            p[0]={0,2,0,0};p[1]={-1.2,0,0,0};p[2]={0,0,1.0005,5.0025};p[3]={0,0,-1,0};
            for(bool w:{false,true})for(float sign:{-1.f,1.f}) {
                const float scale=w?sign/4000.f:sign;
                const auto d=MM3D::DepthOfField::Decode(p,scale,0.f,w,sign>0);
                Require(d.has_value(),"perspective depth convention decoded");
                for(float distance:{100.f,500.f,2500.f}) {
                    const float z=w?d->a*distance+d->b:d->a+d->b/distance;
                    Require(std::abs(MM3D::DepthOfField::Distance(z,*d)-distance)<.1f,
                            "Z/W depth reconstructs world distance");
                }
            }
            Require(!MM3D::DepthOfField::Decode(MM3D::CameraMidpoint::Identity(),1,0,false,false),
                    "orthographic UI is not scene depth");
            Require(MM3D::DepthOfField::Radius(100,{true,600,1200,2})==0,
                    "near scene remains in focus");
            Require(MM3D::DepthOfField::Radius(1800,{true,600,1200,2})==2,
                    "far blur reaches the requested limit");
            const auto safe=MM3D::DepthOfField::Sanitize({true,-1,0,100});
            Require(safe.focus==50&&safe.transition==100&&safe.strength==4,"invalid lens controls are bounded");
        }
        Require(!settings.bloom && !settings.bloom_sky_only && settings.bloom_intensity==45,"optional bloom starts off at SariaUI strength");
        Require(!settings.fxaa, "FXAA defaults to off");
        Require(!settings.color_grading.Active(), "existing settings default to neutral scene colors");
        Require(MM3D::ColorGrading::Bounded(-200)==-50 && MM3D::ColorGrading::Bounded(200,100)==100,
                "scene color controls are bounded");
        settings.color_grading = {-12,-20,5,-65};
        settings.fxaa=true;
        settings.bloom_sky_only=true;settings.bloom=true;settings.bloom_intensity=72;
        settings.depth_of_field={true,800.f,1600.f,2.f};
        settings.ambient_occlusion={true,.75f,60.f};
        Require(settings.player_hud.player.banner_y==0,"location banner uses editor position by default");
        Require(settings.player_hud.Resolved().magic_width==1.14f,"fresh magic width uses arranged layout");
        settings.player_hud.player.magic_width=1.75f;
        settings.player_hud.authored.magic_one_row_y=-3.5f;
        settings.player_hud.player.magic_two_row_y=7.25f;
        settings.player_hud.player.banner_y=24;
        Require(!settings.difficulty.double_prices&&settings.difficulty.price_multiplier==2,"price difficulty defaults off with 2x selected");
        settings.difficulty.double_prices=true;settings.difficulty.price_multiplier=3;
        settings.difficulty.hours_lost_on_death = 3;
        settings.difficulty.stop_time_in_dungeons=true;
        settings.difficulty.fast_time=true;
        settings.fast_target_recenter=true;
        Require(!settings.difficulty.weaker_enhanced_defense,"enhanced defense defaults native");
        settings.difficulty.weaker_enhanced_defense=true;
        Require(settings.difficulty.quick_spin_magic_units == 0, "quick spins default to free");
        settings.difficulty.quick_spin_magic_units = 3;
        Require(settings.actor_draw_distance==1.f,"actor draw distance defaults native");
        settings.actor_draw_distance=3.f;
        Require(settings.prop_draw_distance==1.f,"bush distance defaults native");
        settings.prop_draw_distance=3.f;
        settings.song_list.without_scarecrow.songs.y=57.5f;
        Require(settings.song_list.panel_color_opacity==0.f,"song panel color defaults off");
        settings.song_list.panel_color={.2f,.4f,.6f};settings.song_list.panel_color_opacity=.75f;
        Require(!settings.classic_double_time,"classic Double Time defaults off");
        Require(!settings.classic_fairy_rewards,"classic fairy rewards defaults off");
        Require(!settings.classic_koume_rewards,"classic Koume rewards defaults off");
        Require(!settings.classic_bombers,"classic Bombers defaults off");
        Require(!settings.classic_stone_mask,"classic Stone Mask defaults off");
        Require(!settings.classic_bank,"classic bank defaults off");
        Require(!settings.classic_bomber_locations,"classic Bomber locations defaults off");
        Require(!settings.classic_stray_fairies,"classic Stray Fairies defaults off");
        Require(!settings.classic_boss_warps,"classic boss warp rule defaults off");
        Require(!settings.classic_anju_kafei,"classic Anju and Kafei defaults off");
        Require(!settings.classic_soaring,"classic Song of Soaring defaults off");
        Require(!settings.classic_tatl,"classic Tatl defaults off");
        Require(!settings.classic_deku_palace,"classic Deku Palace defaults off");
        Require(!settings.classic_deku_shrine,"classic Deku Shrine defaults off");
        Require(!settings.classic_goron_elder,"classic Goron Elder defaults off");
        Require(!settings.classic_spider_house,"classic Oceanside Spider House defaults off");
        Require(settings.project_restoration == MM3D::ProjectRestoration::Defaults,
                "Project Restoration is fully enabled by default");
        Require(!settings.classic_well,"classic Beneath the Well defaults off");
        Require(!settings.classic_notebook_popups,"classic Notebook pop-ups defaults off");
        settings.classic_double_time=true;
        settings.classic_fairy_rewards=true;
        settings.classic_koume_rewards=true;
        settings.classic_bombers=true;
        settings.classic_stone_mask=true;
        settings.classic_bank=true;
        settings.classic_bomber_locations=true;
        settings.classic_stray_fairies=true;
        settings.classic_boss_warps=true;
        settings.classic_anju_kafei=true;
        settings.classic_soaring=true;
        settings.classic_tatl=true;
        settings.classic_deku_palace=true;
        settings.classic_deku_shrine=true;
        settings.classic_goron_elder=true;
        settings.classic_spider_house=true;
        for (unsigned i = 0; i < MM3D::ProjectRestoration::Count; ++i)
            settings.project_restoration[i] = i % 2 == 0;
        settings.classic_well=true;
        settings.classic_notebook_popups=true;
        settings.scale = 1.5;
        Require(settings.player_hud.opacity==1.f&&settings.player_hud.banner_darkness == MM3D::HudAdjustments::Options{}.banner_darkness,"HUD appearance defaults unchanged");
        settings.minimap_parchment={true,.7f,1.35f,.4f,-11.5f,3.25f,1.75f};
        settings.player_hud.opacity=.375f;settings.player_hud.banner_darkness=.625f;settings.minimap_opacity=0.f;
        Require(!settings.mute_music, "music audible by default");
        Require(!settings.disable_tatl_reminders, "Tatl reminders enabled by default");
        settings.disable_tatl_reminders=true;
        Require(settings.sword_activate_owls && settings.restoration_save_prompt,"Project Restoration saves by default");
        settings.sword_activate_owls=false;
        settings.restoration_save_prompt=false;
        Require(!settings.disable_bomber_approach, "Bomber approaches enabled by default");
        Require(!settings.disable_bomber_rumors, "Bombers share rumors by default");
        settings.disable_bomber_rumors=true;
        settings.disable_bomber_approach=true;
        Require(!settings.disable_low_health_beep, "low heart alarm enabled by default");
        settings.disable_low_health_beep = true;
        settings.mute_music = true;
#if defined(ENABLE_MM3D_GAME_FOLDER) || defined(__ANDROID__)
        MM3D::Settings launcher_profile;
        Require(launcher_profile.Load(QJsonObject{{"version",1},{"widescreen",false}}) &&
                launcher_profile.widescreen && launcher_profile.Values().value("widescreen").toBool(),
                "old launcher Off choice resolves and saves as widescreen in player builds");
#else
        settings.widescreen = true;
#endif
        settings.camera_zoom_out = 1.25f;
        settings.game_camera_fov = 55.f;
        settings.live_submenu_header=true;settings.submenu_header.height=24;
        settings.inventory_menu.background_darkness=.6f;
        settings.inventory_menu.background.y=75.5f;
        settings.inventory_menu.background_y_offset=-8.25f;
        settings.inventory_menu.bar_header_shadow=false;
        settings.inventory_menu.bar_shadow_depth=6.5f;
        settings.inventory_menu.bar_shadow_opacity=.375f;
        settings.inventory_menu.bar_letters={3.5f,-2,1.5f};
        settings.inventory_menu.bar_items={-7,4,.75f};
        settings.camera_distance = 1.75f;
        settings.form_camera_distance_percent = {50, 0, -20, 9, -50};
        settings.smooth_camera_pullback = false;
        settings.use_c_stick_distance = true;
        settings.camera_response = {2.25f, 0.f, .75f};
        settings.first_person_sensitivity = .65f;
        settings.first_person_acceleration = 24.f; settings.first_person_deceleration = 82.f;
        settings.first_person_mouse = true; settings.first_person_mouse_sensitivity = .15f;
        settings.cutscene_camera_fov = 60.f;
        settings.show_performance = true;
        Require(settings.show_startup_settings_hint,"startup hint enabled by default");
        settings.show_startup_settings_hint=false;
        settings.item_present.poses[MM3D::NativeItemPresent::Panel]={10,20,.5f};
        settings.show_pictograph_dimness=68;settings.show_pictograph_fade_ms=90;settings.show_pictograph_move_ms=320;
        settings.show_pictograph_speed=175;settings.show_pictograph_ease_out=80;
        settings.show_pictograph={{{11,-9,.75f},{-14,7,1.25f},{8,-5,.5f}}};
        settings.mask_present.enabled=false;
        settings.mask_present.poses[MM3D::NativeItemPresent::Panel]={35,40,.75f};
        settings.mask_present.poses[MM3D::NativeItemPresent::Prompt]={-20,-80,.6f};
        settings.mask_present.poses[MM3D::NativeItemPresent::Description]={45,-30,.8f};
        settings.mask_present.help_pose={15,210,.7f};settings.mask_present.help_spacing=9;
        settings.fullscreen_draws={MM3D::WidescreenProbe::Draw{
            0x89b1ab98da3d9241ULL,0xfedcba9876543210ULL,4,480,400,0,65536,4294967295u}};
        settings.dungeon_map.top_blend=27.5f;
        settings.dungeon_map.shadow_extension_up=36.f;
        settings.dungeon_map.item_floor_shadow_up=24.f;
        settings.dungeon_map_zoom_prompt={-13.25f,-31.5f,.77f};
        settings.dungeon_map_move_prompt={14.5f,-48.25f,.85f};
        settings.file_select.keyboard_shadow_color={.125f,.5f,.75f};
        settings.file_select.keyboard_caret_color={.75f,.25f,.125f};
        settings.file_select.keyboard_line_color={.5f,.75f,.25f};
        settings.file_select.keyboard={12.5f,-7.f,1.25f,-1.5f,2.25f};
        settings.file_select.entrance_ease=2.75f;
        settings.file_select.detail_ease=1.5f;
        settings.file_select.particles.custom_color=true;
        settings.file_select.particles.color={.125f,.25f,.5f};
        settings.file_select.secondary_particles={.enabled=true,.density=45,.glow=1.4f,.light_strength=.29f,
            .light_radius=.64f,.size=.35f,.speed=1.12f,.spin=2.3f,.variations=false,
            .custom_color=true,.color={.25f,.125f,.39f},.opacity=.42f};
        settings.file_select.focus_growth=.25f;settings.file_select.focus_seconds=0;
        settings.player_hud.player.rupee_key_spacing=-7;
        settings.player_hud.player.digit_spacing=-2.5f;
        settings.player_hud.player.counter={-12.5f,8.f,1.75f};
        settings.ammo_numbers.enabled=false;
        settings.ammo_numbers.menu={-8,12,1.5f};settings.ammo_numbers.spacing=2.25f;
        settings.item_shadow={false,-1.5f,2.f,1.25f,.75f};
        settings.file_select.shading={.31f,false,.12f,.91f,.6f,.7f,.8f};
        settings.file_select.brown_panels=false;settings.file_select.panel_darkness={0,1};
        settings.inventory_menu.gear.poses[MM3D::GearMenu::Photo]={100,15,.5f};
        settings.dialogue_indicator_y=10.f;
        settings.textbox_indicator.japanese_y_offset=-2.5f;
        Require(settings.carrots_final_hours_y==-6.f,"default Final Hours carrot offset");
        settings.carrots_final_hours_y=-18.5f;
        Require(settings.Save(path), "initial atomic save");
        settings.scale = 1.75;
        Require(settings.Save(path), "atomic replacement");
        MM3D::Settings loaded;
        Require(loaded.Load(path) && loaded.scale == 1.75, "settings roundtrip");
        Require(loaded.carrots_final_hours_y==-18.5f && loaded.carrots.y==settings.carrots.y,
                "Final Hours offset saves independently of the normal carrot row");
        Require(loaded.dialogue_indicator_y==10.f && loaded.textbox_indicator.japanese_y_offset==-2.5f,
                "Japanese advance offset saves independently of the shared position");
        Require(loaded.dungeon_map.item_floor_shadow_up==24.f,"item and floor shadow extension persists");
        Require(loaded.dungeon_map.shadow_extension_up==36.f,"upward map shadow extension persists");
        Require(loaded.dungeon_map.top_blend==27.5f,"top map strip blend persists");
        Require(loaded.dungeon_map_zoom_prompt.x==-13.25f&&loaded.dungeon_map_zoom_prompt.y==-31.5f&&
                loaded.dungeon_map_zoom_prompt.scale==.77f,"dungeon zoom prompt pose persists");
        Require(loaded.dungeon_map_move_prompt.x==14.5f&&loaded.dungeon_map_move_prompt.y==-48.25f&&
                loaded.dungeon_map_move_prompt.scale==.85f,"dungeon move prompt pose persists");
        Require(loaded.disable_fog,"disable fog persists");
        Require(loaded.stick_click_controls,"stick-click controls persist");
        Require(loaded.fxaa, "FXAA setting persists");
        Require(loaded.color_grading == settings.color_grading, "scene color settings persist");
        Require(loaded.bloom && loaded.bloom_sky_only && loaded.bloom_intensity==72,"optional bloom settings persist");
        Require(loaded.depth_of_field.enabled&&loaded.depth_of_field.focus==800.f&&
                loaded.depth_of_field.transition==1600.f&&loaded.depth_of_field.strength==2.f,
                "depth of field controls persist");
        Require(loaded.ambient_occlusion.enabled&&loaded.ambient_occlusion.strength==.75f&&
                loaded.ambient_occlusion.radius==60.f,"ambient occlusion controls persist");
        const auto photo=loaded.inventory_menu.gear.poses[MM3D::GearMenu::Photo];
        Require(photo.x==100&&photo.y==15&&photo.scale==.5f,"photo placement persists");
        Require(!loaded.ammo_numbers.enabled && loaded.ammo_numbers.fishing_pass_enabled &&
                loaded.ammo_numbers.menu.x==-8 && loaded.ammo_numbers.menu.y==12 &&
                loaded.ammo_numbers.menu.scale==1.5f && loaded.ammo_numbers.spacing==2.25f,
                "HD ammo and Gear pass settings roundtrip");
        Require(loaded.player_hud.player.rupee_key_spacing==-7,"rupee and key row spacing persists");
        Require(loaded.player_hud.player.digit_spacing==-2.5f,"counter digit spacing persists");
        Require(loaded.player_hud.player.counter.x==-12.5f&&loaded.player_hud.player.counter.y==8.f&&loaded.player_hud.player.counter.scale==1.75f,
                "rupee number placement round trip");
        const auto& rupee=loaded.item_shadow;
        Require(!rupee.enabled&&rupee.x==-1.5f&&rupee.y==2.f&&rupee.blur==1.25f&&rupee.strength==.75f,
                "rupee shadow settings round trip");
        const auto& shade=loaded.file_select.shading;
        Require(shade.shadow_opacity==.31f&&!shade.vignette&&shade.strength==.12f&&shade.bottom_right==.91f&&
                shade.width==.6f&&shade.height==.7f&&shade.softness==.8f,"file-select shading round trip");
        Require(loaded.file_select.panel_darkness==std::array<float,2>{0,1}&&!loaded.file_select.brown_panels&&
                loaded.file_select.detail_ease==1.5f&&loaded.file_select.focus_growth==.25f&&loaded.file_select.focus_seconds==0,
                "file selection motion and individual panel darkness persist");
        Require(loaded.file_select.particles.custom_color && loaded.file_select.particles.color==settings.file_select.particles.color,
                "custom file-select particle color persists");
        Require(loaded.file_select.secondary_particles==settings.file_select.secondary_particles,
                "second particle layer settings round trip independently");
        Require(loaded.file_select.keyboard_shadow_color==settings.file_select.keyboard_shadow_color,
                "name keyboard shadow color persists");
        Require(loaded.file_select.keyboard_caret_color==settings.file_select.keyboard_caret_color &&
                loaded.file_select.keyboard_line_color==settings.file_select.keyboard_line_color,
                "name field caret and line colors persist independently");
        Require(loaded.file_select.keyboard.x==12.5f && loaded.file_select.keyboard.y==-7.f &&
                loaded.file_select.keyboard.scale==1.25f && loaded.file_select.keyboard.cursor_x==-1.5f &&
                loaded.file_select.keyboard.cursor_y==2.25f,"name keyboard and selection cursor placement persist");
        Require(loaded.file_select.entrance_ease==2.75f,"file entrance ease persists");
        Require(loaded.show_pictograph_speed==175 && loaded.show_pictograph_ease_out==80,"Show Pictograph speed and ease-out persist");
        Require(loaded.show_pictograph_fade_ms==90 && loaded.show_pictograph_move_ms==320,"Show Pictograph animation durations persist independently");
        Require(loaded.show_pictograph_dimness==68,"Show Pictograph dimness persists");
        for(unsigned i=0;i<MM3D::ShowPictograph::Count;++i) {
            const auto& actual=loaded.show_pictograph[i];
            const auto& expected=settings.show_pictograph[i];
            Require(actual.x==expected.x&&actual.y==expected.y&&actual.scale==expected.scale,
                    "Show Pictograph photo and individual prompt positions and scales persist");
        }
        Require(loaded.item_present.poses[MM3D::NativeItemPresent::Panel].x==10&&
            loaded.mask_present.poses[MM3D::NativeItemPresent::Panel].x==35&&
            loaded.mask_present.poses[MM3D::NativeItemPresent::Panel].y==40&&
            loaded.mask_present.poses[MM3D::NativeItemPresent::Panel].scale==.75f,"independent item and mask panels persist");
        Require(!loaded.mask_present.enabled&&loaded.item_present.enabled&&
            loaded.mask_present.poses[MM3D::NativeItemPresent::Prompt].x==-20&&
            loaded.mask_present.poses[MM3D::NativeItemPresent::Description].x==45&&
            loaded.mask_present.poses[MM3D::NativeItemPresent::Description].y==-30&&
            loaded.mask_present.poses[MM3D::NativeItemPresent::Description].scale==.8f&&
            loaded.mask_present.help_pose.x==15&&loaded.mask_present.help_pose.y==210&&
            loaded.mask_present.help_pose.scale==.7f&&loaded.mask_present.help_spacing==9,"mask title, description and prompts persist independently");
        Require(loaded.difficulty.double_prices&&loaded.difficulty.price_multiplier==3,"3x purchase prices persist");
        Require(loaded.difficulty.hours_lost_on_death == 3, "custom time lost on death persists");
        Require(loaded.difficulty.stop_time_in_dungeons,"dungeon clock pause persists");
        Require(loaded.difficulty.fast_time,"fast time persists");
        Require(loaded.fast_target_recenter,"fast Z-target recenter persists");
        Require(loaded.classic_double_time,"classic Double Time persists");
        Require(loaded.classic_fairy_rewards,"classic fairy rewards persists");
        Require(loaded.classic_koume_rewards,"classic Koume rewards persists");
        Require(loaded.classic_bombers,"classic Bombers persists");
        Require(loaded.classic_stone_mask,"classic Stone Mask persists");
        Require(loaded.classic_bank,"classic bank persists");
        Require(loaded.classic_bomber_locations,"classic Bomber locations persists");
        Require(loaded.classic_stray_fairies,"classic Stray Fairies persists");
        Require(loaded.classic_boss_warps,"classic boss warp rule persists");
        Require(loaded.classic_anju_kafei,"classic Anju and Kafei persists");
        Require(loaded.classic_soaring,"classic Song of Soaring persists");
        Require(loaded.classic_tatl,"classic Tatl persists");
        Require(loaded.classic_deku_palace,"classic Deku Palace persists");
        Require(loaded.classic_deku_shrine,"classic Deku Shrine persists");
        Require(loaded.classic_goron_elder,"classic Goron Elder persists");
        Require(loaded.classic_spider_house,"classic Oceanside Spider House persists");
        Require(loaded.project_restoration == settings.project_restoration,
                "individual Project Restoration switches persist");
        Require(loaded.classic_well,"classic Beneath the Well persists");
        Require(loaded.classic_notebook_popups,"classic Notebook pop-ups persists");
        Require(loaded.song_list.without_scarecrow.songs.y==57.5f && loaded.song_list.songs.y!=57.5f,"independent song layouts persist");
        Require(loaded.song_list.panel_color==settings.song_list.panel_color&&loaded.song_list.panel_color_opacity==.75f,"song panel color persists");
        Require(loaded.prop_draw_distance==3.f,"bush distance persists");
        Require(loaded.actor_draw_distance==3.f,"actor draw distance persists");
        Require(loaded.difficulty.weaker_enhanced_defense,"weaker enhanced defense persists");
        Require(loaded.difficulty.quick_spin_magic_units == 3, "quick spin magic cost persists");
        Require(loaded.player_hud.player.banner_y==24,"location banner offset persists");
        Require(loaded.player_hud.player.magic_width==1.75f,"magic width persists");
        Require(loaded.player_hud.authored.magic_one_row_y==-3.5f &&
                loaded.player_hud.player.magic_two_row_y==7.25f,"heart row offsets persist in both HUD editor layers");
        const auto& parchment=loaded.minimap_parchment;
        Require(parchment.enabled && parchment.opacity==.7f && parchment.brightness==1.35f &&
                parchment.fade==.4f && parchment.x==-11.5f && parchment.y==3.25f && parchment.scale==1.75f,
                "gameplay minimap parchment and its independent placement persist");
        Require(loaded.player_hud.opacity==.375f&&loaded.player_hud.banner_darkness==.625f&&loaded.minimap_opacity==0.f,"HUD appearance and transparent minimap persist");
        Require(loaded.mute_music, "music mute preference persists");
        Require(loaded.disable_low_health_beep, "low heart mute preference persists");
        Require(loaded.disable_tatl_reminders, "Tatl reminder preference persists");
        Require(!loaded.sword_activate_owls && !loaded.restoration_save_prompt,"owl and rewind preferences persist");
        Require(loaded.disable_bomber_rumors, "Bomber rumor preference persists");
        Require(loaded.disable_bomber_approach, "Bomber approach preference persists");
        Require(loaded.widescreen,"widescreen persists");
        Require(loaded.show_performance,"frame-rate display preference persists");
        Require(loaded.interpolation_60fps,"interpolation opt-in persists");
        Require(loaded.first_person_acceleration == 24.f && loaded.first_person_deceleration == 82.f &&
                loaded.first_person_mouse && loaded.first_person_mouse_sensitivity == .15f, "first-person input settings persist");
        Require(loaded.first_person_sensitivity == .65f, "first-person sensitivity persists independently");
        Require(loaded.interpolation_cpu_vertices,"CPU interpolation method persists");
        Require(!loaded.show_startup_settings_hint,"startup hint opt-out persists");
        Require(loaded.camera_zoom_out == 1.25f, "camera zoom persists");
        Require(loaded.camera_response.sensitivity == 2.25f && loaded.camera_response.acceleration == 0.f &&
                loaded.camera_response.deceleration == .75f, "free-camera response persists independently");
        Require(loaded.live_submenu_header && loaded.submenu_header.height==24 &&
                loaded.inventory_menu.background_darkness==.6f &&
                loaded.inventory_menu.background.y==75.5f && loaded.inventory_menu.background_y_offset==-8.25f &&
                !loaded.inventory_menu.bar_header_shadow && loaded.inventory_menu.bar_shadow_depth==6.5f &&
                loaded.inventory_menu.bar_shadow_opacity==.375f &&
                loaded.inventory_menu.bar_letters.x==3.5f && loaded.inventory_menu.bar_letters.y==-2 &&
                loaded.inventory_menu.bar_letters.scale==1.5f && loaded.inventory_menu.bar_items.x==-7 &&
                loaded.inventory_menu.bar_items.y==4 && loaded.inventory_menu.bar_items.scale==.75f,
                "live header and separate equipped bar poses persist");
        Require(loaded.use_c_stick_distance, "C-stick follow distance persists");
        Require(!loaded.smooth_camera_pullback && loaded.camera_distance == 1.75f, "camera distance persists independently of FOV");
        Require(loaded.form_camera_distance_percent == settings.form_camera_distance_percent, "signed form percentages persist independently");
        Require(loaded.game_camera_fov == 55.f, "game FOV persists");
        Require(loaded.cutscene_camera_fov == 60.f, "cutscene FOV persists independently");
        Require(loaded.fullscreen_draws==settings.fullscreen_draws,"full draw signature persists without hash precision loss");
        QFile corrupt(path);
        Require(corrupt.open(QIODevice::WriteOnly), "open legacy shared mask controls fixture");
        corrupt.write("{\"version\":1,\"item_present_1_x\":27,\"item_present_1_y\":55,\"item_present_1_scale\":0.6,\"item_present_help_x\":19,\"dialogue_y\":-25,\"dialogue_scale\":0.7}");corrupt.close();
        MM3D::Settings legacy_masks;Require(legacy_masks.Load(path),"load legacy shared mask controls");
        Require(legacy_masks.mask_present.poses[MM3D::NativeItemPresent::Panel].x==27&&
            legacy_masks.mask_present.poses[MM3D::NativeItemPresent::Panel].y==55&&
            legacy_masks.mask_present.poses[MM3D::NativeItemPresent::Panel].scale==.6f&&
            legacy_masks.mask_present.help_pose.x==19&&
            legacy_masks.mask_present.poses[MM3D::NativeItemPresent::Description].x==0&&
            legacy_masks.mask_present.poses[MM3D::NativeItemPresent::Description].y==-25&&
            legacy_masks.mask_present.poses[MM3D::NativeItemPresent::Description].scale==.7f,"legacy mask placement is preserved");
        Require(corrupt.open(QIODevice::WriteOnly), "open malformed fixture");
        corrupt.write("{truncated"); corrupt.close();
        Require(!loaded.Load(path) && loaded.scale == 1.75, "invalid input preserves settings");
        Require(corrupt.open(QIODevice::WriteOnly), "open bounds fixture");
        corrupt.write(R"({"version":1,"scale":999,"opacity":-1,"form_camera_distances":{"zora":200},"form_camera_offsets":{"goron":-32}})"); corrupt.close();
        Require(loaded.Load(path) && loaded.scale == 2 && loaded.opacity == .2f, "bound settings");
        Require(!loaded.disable_fog,"legacy settings retain distance fog");
        Require(!loaded.stick_click_controls,"legacy settings retain original controls");
        Require(!loaded.file_select.particles.custom_color && loaded.file_select.particles.color==MM3D::FileParticles::Palette[0],
                "missing particle settings restore the stock palette");
        Require(loaded.file_select.secondary_particles==MM3D::FileParticles::SecondaryDefaults,
                "legacy settings start with the optional purple layer disabled");
        Require(loaded.file_select.keyboard_shadow_color==std::array<float,3>{},"legacy keyboard shadow is black");
        Require(loaded.song_list.panel_color_opacity==0.f,"legacy song panel color defaults off");
        Require(loaded.prop_draw_distance==1.f,"legacy bush distance defaults native");
        Require(loaded.actor_draw_distance==1.f,"legacy actor draw distance defaults native");
        Require(!loaded.difficulty.weaker_enhanced_defense,"legacy enhanced defense defaults native");
        Require(!loaded.difficulty.weaker_gilded_sword && !loaded.difficulty.weaker_great_fairy_sword,
                "legacy settings keep normal sword damage");
        Require(loaded.difficulty.quick_spin_magic_units == 0, "legacy settings keep quick spins free");
        Require(!loaded.difficulty.double_prices&&loaded.difficulty.price_multiplier==2,"legacy price defaults");
        Require(!loaded.classic_double_time,"legacy restoration defaults off");
        Require(!loaded.classic_fairy_rewards,"legacy fairy rewards defaults off");
        Require(!loaded.classic_koume_rewards,"legacy Koume rewards defaults off");
        Require(!loaded.classic_bombers,"legacy Bombers defaults off");
        Require(!loaded.classic_stone_mask,"legacy Stone Mask defaults off");
        Require(!loaded.classic_bank,"legacy bank defaults off");
        Require(!loaded.classic_bomber_locations,"legacy Bomber locations defaults off");
        Require(!loaded.classic_stray_fairies,"legacy Stray Fairies defaults off");
        Require(!loaded.classic_boss_warps,"legacy boss warp rule defaults off");
        Require(!loaded.classic_anju_kafei,"legacy Anju and Kafei defaults off");
        Require(!loaded.classic_soaring,"legacy Song of Soaring defaults off");
        Require(!loaded.classic_tatl,"legacy Tatl defaults off");
        Require(!loaded.classic_deku_palace,"legacy Deku Palace defaults off");
        Require(!loaded.classic_deku_shrine,"legacy Deku Shrine defaults off");
        Require(!loaded.classic_goron_elder,"legacy Goron Elder defaults off");
        Require(!loaded.classic_spider_house,"legacy Oceanside Spider House defaults off");
        Require(loaded.project_restoration == MM3D::ProjectRestoration::Defaults,
                "legacy profiles keep all Project Restoration features");
        Require(!loaded.classic_well,"legacy Beneath the Well defaults off");
        Require(!loaded.classic_notebook_popups,"legacy Notebook pop-ups defaults off");
        Require(loaded.player_hud.player.banner_y==0,"legacy banner offset defaults unchanged");
        Require(loaded.player_hud.player.magic_width==1.f,"legacy profile starts at the new width reference");
        Require(loaded.player_hud.opacity==1.f&&loaded.player_hud.banner_darkness == MM3D::HudAdjustments::Options{}.banner_darkness,"legacy HUD appearance defaults");
        Require(loaded.fullscreen_draws.empty(),"legacy settings clear saved draw");
        Require(loaded.camera_zoom_out == 1.f, "legacy settings restore original FOV");
        Require(loaded.interpolation_60fps,"settings without a saved frame rate default to interpolation");
        Require(loaded.interpolation_cpu_vertices,"settings without a saved method default to CPU interpolation");
        Require(loaded.first_person_acceleration == 50 && loaded.first_person_deceleration == 50 &&
                !loaded.first_person_mouse && loaded.first_person_mouse_sensitivity == 1.f, "existing profiles keep original first-person input");
        {
            MM3D::Settings previous;
            Require(previous.Load(QJsonObject{{"version",1}, {"first_person_acceleration",0.},
                                             {"first_person_deceleration",.75}}) &&
                    previous.first_person_acceleration == 50 && previous.first_person_deceleration == 87.5f,
                    "previous zero and tuned times retain their response");
        }
        Require(loaded.first_person_sensitivity == 1.f, "older settings retain native first-person sensitivity");
        Require(loaded.camera_response.sensitivity == 1.f && loaded.camera_response.acceleration == MM3D::CameraResponse::NativeTime &&
                loaded.camera_response.deceleration == MM3D::CameraResponse::NativeTime, "older settings retain native free-camera response");
        Require(!loaded.controller_deadzones_only,"legacy profiles keep game deadzones");
        Require(!loaded.free_aim,"legacy settings keep native aiming controls");
        Require(loaded.disable_aim_lock_on, "profiles without a lock-on preference default to manual aim");
        Require(MM3D::Settings{}.disable_aim_lock_on, "manual aim is the default for Better 3rd person");
        Require(!loaded.fast_target_recenter,"legacy settings keep native Z-target timing");
        Require(!loaded.use_c_stick_distance, "older settings keep existing follow framing");
        Require(loaded.smooth_camera_pullback && loaded.camera_distance == 1.f, "older settings retain the native camera distance");
        Require(loaded.form_camera_distance_percent == std::array<int,5>{}, "legacy settings inherit general distance for every form");
        Require(loaded.game_camera_fov == 65.f, "legacy settings default to user-facing game FOV");
        Require(loaded.cutscene_camera_fov == 49.f, "legacy settings preserve previous cutscene FOV");
        Require(!loaded.mute_music, "legacy settings keep music audible");
        Require(!loaded.disable_low_health_beep, "legacy settings keep low heart alarm audible");
        Require(!loaded.disable_tatl_reminders, "legacy settings retain Tatl reminders");
        Require(loaded.sword_activate_owls && loaded.restoration_save_prompt,"missing keys use Project Restoration defaults");
        Require(loaded.show_startup_settings_hint,"legacy settings enable startup hint");
        Require(!loaded.disable_bomber_rumors, "legacy settings retain Bomber rumors");
        Require(!loaded.disable_bomber_approach,"legacy settings retain Bomber approaches");
        Require(corrupt.open(QIODevice::WriteOnly), "open legacy interpolation fixture");
        corrupt.write("{\"version\":1,\"interpolation_60fps\":true}"); corrupt.close();
        Require(loaded.Load(path) && loaded.interpolation_60fps && loaded.interpolation_cpu_vertices,
                "existing enabled interpolation stays enabled with the default CPU method");
        loaded.interpolation_60fps=false;
        loaded.interpolation_cpu_vertices=true;
        Require(loaded.Save(path) && loaded.Load(path) && !loaded.interpolation_60fps && loaded.interpolation_cpu_vertices,
                "turning interpolation off retains the selected CPU method");
        loaded.interpolation_cpu_vertices=false;
        Require(loaded.Save(path) && loaded.Load(path) && !loaded.interpolation_cpu_vertices,
                "switching back to the GPU method persists");
        Require(corrupt.open(QIODevice::WriteOnly), "open zoom bounds fixture");
        corrupt.write("{\"version\":1,\"camera_zoom_out\":999}"); corrupt.close();
        Require(loaded.Load(path) && loaded.camera_zoom_out == 1.5f, "camera zoom upper bound");
        Require(!loaded.Save(directory.filePath("missing/settings.json")), "failed save reported");
        std::cout << "PASS: 60/90/120 host versus 30 guest, resets, F1, atomic settings and malformed input\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
