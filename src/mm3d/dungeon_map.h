// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/native_inventory.h"
#include "mm3d/file_name_outline.h"
#include "mm3d/native_minimap.h"
#include "mm3d/item_preview.h"
#include <cstdio>
#include "mm3d/schedule_detail.h"
#include "mm3d/notebook_prompt.h"
#include "mm3d/ocarina_prompt.h"
#include "mm3d/message_layout.h"
#include "mm3d/dungeon_map_interpolation.h"
#include "mm3d/ui_layout.h"

namespace MM3D::DungeonMap {

using namespace NativeInventory;

enum Part : unsigned {
    Map,
    Background,
    Items,
    Floors,
    Nameplate,
    Return,
    Zoom,
    Model,
    Description,
    Loupe,
    Count
};

struct Options {
    bool enabled = true;
    bool side_panels = true, top_strip = true;
    ButtonPose top_panel{0, 0, .3125f};
    float panel_darkness = 0;
    ButtonPose no_map_label{0, 0, 1};
    float arrow_scale = 1;
    float edge_fade = 12;
    float top_blend = 12;
    float shadow_extension_up = 12, item_floor_shadow_up = 12;
    std::array<std::array<float, 2>, 4> arrow_offsets{}; // up, down, left, right
    OcarinaPrompt::Options prompts{true, 0, 0, 1, 1, 20};
    // Retained global transform from older profiles; the editor now exposes
    // only prompts, shared by all four rows, without resetting saved placement.
    OcarinaPrompt::Group prompt_group;
    std::array<ButtonPose, 2> panels{{{0, 120, .35f}, {288, 120, .35f}}};
    std::array<GearMenu::Pose, Count> poses;

    Options() {
        for (auto& p : poses)
            p = {40, 0, 1};
        poses[Model] = poses[Description] = {0, 0, 1};
    }
};

inline std::atomic<bool> enabled{true}, side_panels{true}, top_strip{true};
inline AtomicButtonPose no_map_label{0, 0, 1};
inline AtomicButtonPose top_panel{0, 0, .3125f};
inline std::atomic<float> panel_darkness{0}, arrow_scale{1}, top_blend{12}, shadow_extension_up{12},
    item_floor_shadow_up{12};
inline std::array<std::array<std::atomic<float>, 2>, 4> arrow_offsets{};
inline constexpr std::array<const char*, 4> ArrowNames{"up", "down", "left", "right"};
inline std::atomic<float> prompt_x{0}, prompt_y{0}, prompt_scale{1}, prompt_icon_scale{1},
    prompt_spacing{20};
inline AtomicButtonPose prompt_group_pose;
inline std::atomic<float> prompt_group_icon_scale{1};

inline OcarinaPrompt::Options PromptOptions() {
    return {true,
            prompt_x.load(),
            prompt_y.load(),
            prompt_scale.load(),
            prompt_icon_scale.load(),
            prompt_spacing.load()};
}

inline OcarinaPrompt::Group PromptGroup() {
    return {prompt_group_pose.x.load(), prompt_group_pose.y.load(), prompt_group_pose.scale.load(),
            prompt_group_icon_scale.load()};
}

inline std::array<AtomicButtonPose, 2> panels{{{0, 120, .35f}, {288, 120, .35f}}};
inline std::array<GearMenu::AtomicPose, Count> poses;
inline std::atomic<unsigned> status{0};

template <class Memory>
void LogInput(Memory& memory, U32 owner, U32 buttons) {
    static FILE* f = []() {
        auto p = std::fopen("/tmp/mm3d-map-input.txt", "w");
        if (p)
            std::fprintf(p, "owner buttons off74c off78c off34 off8c\n");
        return p;
    }();
    if (!f)
        return;
    auto read = [&](U32 at) -> U32 {
        auto v = memory.Read(at);
        return v ? *v : 0;
    };
    std::fprintf(f, "%08x %08x %08x %08x %08x %08x\n", owner, buttons, read(owner + 0x74c),
                 read(owner + 0x78c), read(owner + 0x34), read(owner + 0x8c));
    std::fflush(f);
}

// waiting, outside, dungeon, guarded
inline void Apply(const Options& options) {
    no_map_label.x = options.no_map_label.x;
    no_map_label.y = options.no_map_label.y;
    no_map_label.scale = options.no_map_label.scale;
    enabled = options.enabled;
    side_panels = options.side_panels;
    panel_darkness = options.panel_darkness;
    arrow_scale = options.arrow_scale;
    top_blend = std::clamp(options.top_blend, 0.f, 64.f);
    shadow_extension_up = std::clamp(options.shadow_extension_up, 0.f, 240.f);
    item_floor_shadow_up = std::clamp(options.item_floor_shadow_up, 0.f, 240.f);
    DungeonMapInterpolation::edge_fade = options.edge_fade;
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned c = 0; c < 2; ++c)
            arrow_offsets[i][c] = options.arrow_offsets[i][c];
    prompt_group_pose.x = options.prompt_group.x;
    prompt_group_pose.y = options.prompt_group.y;
    prompt_group_pose.scale = options.prompt_group.scale;
    prompt_group_icon_scale = options.prompt_group.icon_scale;
    prompt_x = options.prompts.x;
    prompt_y = options.prompts.y;
    prompt_scale = options.prompts.scale;
    prompt_icon_scale = options.prompts.icon_scale;
    prompt_spacing = options.prompts.spacing;
    top_strip = options.top_strip;
    top_panel.x = options.top_panel.x;
    top_panel.y = options.top_panel.y;
    top_panel.scale = options.top_panel.scale;
    for (unsigned i = 0; i < 2; ++i) {
        panels[i].x = options.panels[i].x;
        panels[i].y = options.panels[i].y;
        panels[i].scale = options.panels[i].scale;
    }
    for (unsigned i = 0; i < Count; ++i) {
        poses[i].x = options.poses[i].x;
        poses[i].y = options.poses[i].y;
        poses[i].scale = options.poses[i].scale;
    }
}

// Installed Restoration v110; original map renderer/input addresses minus 0x170.
constexpr std::array<U32, 8> PCs{0x596c24, 0x596cb8, 0x596cbc, 0x594480,
                                 0x596cec, 0x5944d4, 0x597604, 0x594c28};
constexpr std::array<U32, 8> Words{0xe1a04000, 0x0bf4316b, 0xe5d4074c, 0x15d6000c,
                                   0xe594001c, 0xebf079db, 0x03a00001, 0xe2850fd7};
constexpr U32 SetZoom = 0x1b2c48;
constexpr std::array<std::pair<U32, U32>, 14> ZoomGuards{
    {{0x5944cc, 0x13a00003},
     {0x5944d0, 0x03a00001}, // accepted A toggle: modes 3/1
     {0x5975f4, 0xe3500002},
     {0x597608, 0x0bf06d8e}, // mode 2 entry forces mode 1
     {0x1b2c48, 0xe59f2018},
     {0x1b2c4c, 0xe3a01000},
     {0x1b2c50, 0xe3500003},
     {0x1b2c54, 0xe5c21057},
     {0x1b2c58, 0xe59f100c},
     {0x1b2c5c, 0x15c10522},
     {0x1b2c60, 0xe5c10523},
     {0x1b2c64, 0xe12fff1e},
     {0x1b2c68, GuestAddress::MinimapState},
     {0x1b2c6c, GuestAddress::SettingsBase}}};

// The mode-3 branch moves the overview magnifier with the Circle Pad. Skip
// only its coordinate update; floor selection, A, and zoomed panning run elsewhere.
constexpr U32 OverviewCursorEnd = 0x594b68;
constexpr std::array<std::pair<U32, U32>, 12> OverviewCursorGuards{
    {{0x594b44, 0xebf07700},
     {0x594b48, 0xe3500000},
     {0x594b50, 0x0a000034},
     {0x594c34, 0xee0a0a81},
     {0x594c38, 0xee4a0a01},
     {0x594c88, 0xeaffffb6},
     {0x594b68, 0xe320f000},
     {0x594b6c, 0xebf076f6},
     {0x1b274c, 0xe59f0010},
     {0x1b2750, 0xe5d00523},
     {0x1b2754, 0xe3500003},
     {0x1b2764, GuestAddress::SettingsBase}}};

constexpr U32 WorldEnd = 0x596ff4;
constexpr U32 FirstSVC = 0xffffa0;
// Flat radar sprites load projected coordinates as floats, pass them through an
// integer ABI, then convert them back to float for the draw. Pair each source
// load with the return address of its zoomed-mode call to the quad builder.
constexpr U32 MarkerSVC = 0xffeb80, MarkerLoad = 0xecd10a02;
constexpr std::array<std::pair<U32, U32>, 9> MarkerSites{{{0x59c3d0, 0x59c48c},
                                                          {0x59c4ac, 0x59c548},
                                                          {0x59c5bc, 0x59c5dc},
                                                          {0x59c60c, 0x59c62c},
                                                          {0x59c648, 0x59c698},
                                                          {0x59c6e0, 0x59c75c},
                                                          {0x59cb28, 0x59cba0},
                                                          {0x59cbb8, 0x59cc34},
                                                          {0x59cc4c, 0x59ccc8}}};

constexpr U32 MarkerOutput = 0x59d028, MarkerOutputWord = 0xe28d1010;
// The player marker reads cached signed halfwords. Keep the original float
// projection for its two layers, including the rotated directional arrow.
constexpr U32 DetailSVC = MarkerSVC + 16;
constexpr std::array<std::pair<U32, U32>, 5> DetailSites{{{0x1aee8c, 0xed9d0a00},
                                                          {0x59cdb0, 0xe3a04000},
                                                          {0x59cb08, 0xe28dd030},
                                                          {0x59c774, 0xec911a02},
                                                          {0x59cce0, 0xec911a02}}};

constexpr std::array<std::pair<U32, U32>, 14> DetailGuards{{{0x1aee88, 0xeb004533},
                                                            {0x1aee98, 0xe1c405b0},
                                                            {0x1aeea8, 0xe1c405b2},
                                                            {0x59cd50, 0xe92d43f0},
                                                            {0x59cd60, 0xe24dd09c},
                                                            {0x59cdac, 0xeef82ae2},
                                                            {0x59cb04, 0xebf1fb51},
                                                            {0x59c7d8, 0xeb00015c},
                                                            {0x59cd44, 0xeb000001},
                                                            {0x59c8d0, 0xeb00011e},
                                                            {0x59c900, 0xeb000112},
                                                            {0x59c9c8, 0xeb000181},
                                                            {0x59ca00, 0xeb000173},
                                                            {0x59c6c4, 0xeb000242}}};

inline U32 Instruction(U32 pc, U32 word) {
    for (unsigned i = 0; i < DetailSites.size(); ++i)
        if (DetailSites[i] == std::pair{pc, word})
            return 0xef000000 | (DetailSVC + i);
    if (word == MarkerLoad)
        for (unsigned i = 0; i < MarkerSites.size(); ++i)
            if (pc == MarkerSites[i].first)
                return 0xef000000 | (MarkerSVC + i);
    if (pc == MarkerOutput && word == MarkerOutputWord)
        return 0xef000000 | (MarkerSVC + MarkerSites.size());
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (pc == PCs[i] && word == Words[i])
            return (word & 0xf0000000) | 0x0f000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (auto [at, word] : DetailSites)
        if (memory.Read(at) != word)
            return false;
    for (auto [at, word] : DetailGuards)
        if (memory.Read(at) != word)
            return false;
    for (auto [load, ret] : MarkerSites) {
        const U32 call = 0xeb000000u | (((0x59cfd4u - (ret + 4)) >> 2) & 0x00ffffffu);
        if (memory.Read(load) != MarkerLoad || memory.Read(ret - 4) != call)
            return false;
    }
    if (memory.Read(MarkerOutput) != MarkerOutputWord || memory.Read(0x59d020) != 0xeeb83ae3 ||
        memory.Read(0x59d024) != 0xeef82ae2)
        return false;
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (memory.Read(PCs[i]) != std::optional<U32>(Words[i]))
            return false;
    for (auto [at, word] : ZoomGuards)
        if (memory.Read(at) != std::optional<U32>(word))
            return false;
    for (auto [at, word] : OverviewCursorGuards)
        if (memory.Read(at) != std::optional<U32>(word))
            return false;
    return memory.Read(0x596c20) == std::optional<U32>(0xe92d4ff3) &&
           memory.Read(0x596cb4) == std::optional<U32>(0x03510000) &&
           memory.Read(0x594484) == std::optional<U32>(0x13100001) &&
           memory.Read(0x596ce8) == std::optional<U32>(0xebef9fda) &&
           memory.Read(WorldEnd) == std::optional<U32>(0xe5940020) &&
           memory.Read(0x36e294) == std::optional<U32>(GuestAddress::MinimapState) &&
           memory.Read(0x175c30) == std::optional<U32>(NativeMinimap::Manager);
}

template <class Memory>
std::optional<bool> Dungeon(Memory& memory, U32 owner) {
    if (!enabled || !Pointer(owner, 0x794))
        return {};
    auto layout = memory.Read(owner + 0x18), bits = memory.Read(owner + 0x78c);
    if (!layout || !LayoutNamed(memory, *layout, "MenuMapDungeon") || !bits)
        return {};
    const unsigned outside = (*bits >> 8) & 255, soaring = (*bits >> 16) & 255;
    if (outside > 1 || soaring != 0)
        return {}; // Soaring/warp UI keeps its native behavior.
    return outside == 0;
}

template <class Memory>
bool MaplessArea(Memory& memory, U32 owner, bool dungeon) {
    // Map initialization resolves this byte from the entrance's region table.
    // Region 6 bypasses the world-map renderer independently of map ownership.
    return !dungeon && Pointer(owner, 0x794) &&
           (memory.Read(owner + 0x74c).value_or(~0u) & 255) == 6;
}

template <class Memory>
bool HideWorldItemModel(Memory& memory, U32 context) {
    if (!enabled || !context || memory.Read(GuestAddress::UiContextPointer) != context)
        return false;
    const U32 page = memory.Read(GuestAddress::CurrentPagePointer).value_or(0);
    return Pointer(page, 0x794) && memory.Read(page) == 0x639de4 && Dungeon(memory, page) == false;
}

template <class Memory>
U32 FilterA(Memory& memory, U32 owner, U32 buttons) {
    auto mode = Dungeon(memory, owner);
    return mode && !*mode ? buttons & ~1u : buttons;
}

template <class Memory>
U32 OverviewCursorNext(Memory& memory, U32 owner) {
    const auto dungeon = Dungeon(memory, owner);
    const auto zoom = memory.Read(GuestAddress::MotionAndMapMode);
    return dungeon && *dungeon && zoom && (*zoom >> 24) == 3 ? OverviewCursorEnd : PCs[7] + 4;
}

// Capture records which page owns the map. Pass handles draw order,
// while Begin and End limit temporary pane edits to a single layout draw.
struct Hook {
    NativeInventory::Hook helper;
    ItemPreview::Hook preview;
    NotebookPrompt::Hook shadow_scratch, panel_scratch;
    OcarinaPrompt::Hook map_prompts;
    U32 controller = 0, description_layout = 0;
    float header_y = 0;
    using Write = NativeInventory::Hook::Write;
    U32 owner = 0, panel = 0, cursor = 0, pass = ~0u;
    std::array<U32, 2> backgrounds{};
    std::array<GearMenu::Pose, Count> frame;
    bool dungeon = false, valid = false, armed = false, border_overlay = false,
         arrows_early = false;
    std::vector<NativeMinimap::Entry> before;
    std::optional<U32> marker_style_restore;
    bool precise_markers = false;
    U32 marker_return = 0;
    std::array<U32, 2> marker_xy{};

    template <class FloatRegisters>
    void RememberMarker(unsigned site, const FloatRegisters& fp, bool gameplay = false) {
        marker_return = (precise_markers || gameplay) ? MarkerSites[site].second : 0;
        marker_xy = {fp[1], fp[2]};
    }

    template <class FloatRegisters>
    static void RestoreXY(const std::array<U32, 2>& xy, FloatRegisters& fp, unsigned x) {
        if (std::trunc(std::bit_cast<float>(xy[0])) == std::bit_cast<float>(fp[x]) &&
            std::trunc(std::bit_cast<float>(xy[1])) == std::bit_cast<float>(fp[5])) {
            fp[x] = xy[0];
            fp[5] = xy[1];
        }
    }

    template <class FloatRegisters>
    void RestoreMarker(U32 caller, FloatRegisters& fp, bool gameplay = false) {
        const auto expected = std::exchange(marker_return, 0u);
        if ((!precise_markers && !gameplay) || !expected)
            return;
        if (expected == caller || (gameplay && expected == 0x59c698 && caller == 0x59c6c8))
            RestoreXY(marker_xy, fp, 6);
    }

    std::array<U32, 2> player_xy{};
    std::optional<std::uint64_t> player_projection_frame;

    template <class F>
    void RestorePlayerMarker(std::uint64_t frame, U32 caller, F& fp, bool rotated,
                             const std::optional<std::array<U32, 2>>& gameplay = {}) const {
        if (gameplay) {
            if (rotated ? (caller == 0x59c8d4 || caller == 0x59c904)
                        : (caller == 0x59c9cc || caller == 0x59ca04))
                RestoreXY(*gameplay, fp, rotated ? 2 : 6);
            return;
        }
        if (!precise_markers || !player_projection_frame || frame - *player_projection_frame > 1)
            return;
        if (rotated ? (caller != 0x59c870 && caller != 0x59c8a0)
                    : (caller != 0x59c954 && caller != 0x59c98c))
            return;
        RestoreXY(player_xy, fp, rotated ? 2 : 6);
    }

    // Draw-local atlas matrix from the radar builder. Sample between the
    // outer texel centers of the icon, including when the quad is rotated.
    template <class Memory>
    void InsetRadarCell(Memory& memory, U32 matrix) const {
        if (!armed || !valid || !dungeon || !Pointer(matrix, 48))
            return;
        for (unsigned axis = 0; axis < 2; ++axis) {
            const U32 basis = matrix + 20 * axis, translation = matrix + 12 + 16 * axis;
            const auto a = memory.Read(basis), b = memory.Read(translation);
            if (!a || !b)
                continue;
            const float step = 1.f / (axis ? 64.f : 128.f);
            const float size = std::bit_cast<float>(*a), start = std::bit_cast<float>(*b);
            if (!(size > step && size <= 1.f) || !std::isfinite(start))
                continue;
            memory.Write(basis, std::bit_cast<U32>(size - step));
            memory.Write(translation, std::bit_cast<U32>(start + .5f * step));
        }
    }

    std::vector<U32> routed;
    std::vector<std::vector<Write>> frames;

    struct ZoomChoice {
        U32 game, scene, mode;
    };

    std::optional<ZoomChoice> zoom_choice;

    template <class Memory>
    static std::optional<U32> ZoomScene(Memory& memory, U32 game) {
        if (!Pointer(game, 0x170))
            return {};
        const auto state = memory.Read(game + PlayField::StateWord),
                   scene = memory.Read(game + PlayField::SceneWord);
        if (!state || ((*state >> 8) & 255) != 4 || !scene || (*scene & 65535) > 0x74)
            return {};
        return *scene & 65535;
    }

    template <class Memory>
    void RememberZoom(Memory& memory, U32 page, U32 game, U32 mode) {
        // Observe only the accepted native A toggle, never the temporary
        // gameplay minimap transform or the menu's forced mode on entry/exit.
        const auto dungeon = Dungeon(memory, page);
        const auto scene = ZoomScene(memory, game);
        if (dungeon && *dungeon && scene && (mode == 1 || mode == 3))
            zoom_choice = ZoomChoice{game, *scene, mode};
    }

    template <class Memory>
    U32 EntryZoom(Memory& memory, U32 game) const {
        // Applied before the native setter/initialization, so scale, icons,
        // prompts and shadow animations all see the same remembered choice.
        const auto scene = ZoomScene(memory, game);
        if (enabled && zoom_choice && scene && zoom_choice->game == game &&
            zoom_choice->scene == *scene)
            return zoom_choice->mode;
        return 1; // displaced MOVEQ r0,#1: retain the native first-entry default
    }

    template <class Memory>
    void Capture(Memory& memory, U32 page, U32 screen_context = 0) {
        controller = screen_context;
        owner = page;
        valid = false;
        armed = false;
        border_overlay = false;
        arrows_early = false;
        routed.clear();
        status = 0;
        auto mode = Dungeon(memory, page);
        if (!mode)
            return;
        panel = *memory.Read(page + 0x18);
        dungeon = *mode;
        auto a = memory.Read(page + 0x10), b = memory.Read(page + 0x14),
             c = memory.Read(page + 0x2c);
        if (!a || !b || !c)
            return;
        backgrounds = {*a, *b};
        cursor = *c;
        // Shared-layout table: +0xC = CommonBottomBg, +4 = BackGround
        // (the map-base layer, distinct from the purple CommonUpBg).
        if (backgrounds[0] && !LayoutNamed(memory, backgrounds[0], "CommonBottomBg"))
            return;
        if (backgrounds[1] && !LayoutNamed(memory, backgrounds[1], "BackGround"))
            return;
        if (cursor && !LayoutNamed(memory, cursor, "CursorItemCollect"))
            return;
        for (unsigned i = 0; i < Count; ++i) {
            frame[i] = {poses[i].x.load(), poses[i].y.load(), poses[i].scale.load()};
            auto p = frame[i];
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale) ||
                p.scale <= 0)
                return;
        }
        valid = true;
        status = dungeon ? 2 : 1;
    }

    template <class Memory>
    std::optional<U32> ActiveContext(Memory& memory) const {
        auto mode = Dungeon(memory, owner);
        if (!valid || !mode || !*mode || !Pointer(controller, 0x14) ||
            memory.Read(controller + 8) != std::optional<U32>(owner))
            return {};
        auto context = memory.Read(controller + 4);
        if (!context || !Pointer(*context, 0x170))
            return {};
        return context;
    }

    template <class Memory>
    std::optional<DungeonMapInterpolation::Identity> InterpolationIdentity(Memory& memory,
                                                                           U32 submitted) const {
        if (submitted != panel || !ActiveContext(memory) ||
            memory.Read(0x36e2a0) != std::optional<U32>(GuestAddress::SettingsBase))
            return {};
        // Map builder reads room+54 and floor metadata+5C from this state.
        // Include both whole words so floor selection cannot reuse old geometry.
        auto resource = memory.Read(GuestAddress::MinimapState),
             room = memory.Read(GuestAddress::MinimapRoom),
             floor = memory.Read(GuestAddress::MinimapState + 0x5c),
             mode = memory.Read(GuestAddress::MotionAndMapMode);
        if (!resource || !Pointer(*resource) || !room || !floor || !mode || (*mode >> 24) < 1 ||
            (*mode >> 24) > 3)
            return {};
        return DungeonMapInterpolation::Identity{owner, *resource, *room, *floor, *mode >> 24};
    }

    template <class Memory>
    bool IsDescription(Memory& memory, U32 layout) const {
        auto context = ActiveContext(memory);
        if (!context || !LayoutNamed(memory, layout, "MessageWindow"))
            return false;
        auto state = memory.Read(*context + UiField::Game),
             window = memory.Read(layout + MessageField::Game),
             id = memory.Read(layout + MessageField::Id);
        // Native Map selection table6207FA: seven descriptions17AC..17B2.
        return state && *state && window && *window == *state && id && *id >= 0x17ac &&
               *id <= 0x17b2;
    }

    template <class Memory>
    void ModelFrame(Memory& memory, U32 context) {
        auto active = ActiveContext(memory);
        preview.page = active ? owner : 0;
        preview.owner = active ? *active : 0;
        preview.ModelFrame(context);
        const auto& p = poses[Model];
        preview.sx = p.scale.load();
        preview.dx = p.x.load();
        preview.dy = p.y.load();
        if (!std::isfinite(preview.sx) || !std::isfinite(preview.dx) || !std::isfinite(preview.dy))
            preview.drawing = false;
        preview.sx = std::max(preview.sx, .0001f);
    }

    template <class Memory>
    bool SkipWorld(Memory& memory, U32 page) const {
        // Called after the purple UpWorldMapBG is submitted, before the world
        // map HUD, model and billboards. Resume at the shared title/cursor block.
        auto mode = Dungeon(memory, page);
        if (!valid || page != owner || !mode || !*mode)
            return false;
        auto bg = memory.Read(page + 0xc), hud = memory.Read(page + 0x1c);
        return bg && hud && LayoutNamed(memory, *bg, "UpWorldMapBG") &&
               LayoutNamed(memory, *hud, "UpWorldMapHud");
    }

    template <class Memory>
    bool AdjustArrows(Memory& memory, U32 root, std::vector<Write>& writes) {
        const float scale = arrow_scale.load();
        if (!std::isfinite(scale) || scale <= 0)
            return false;
        const auto p = frame[Map];
        for (unsigned i = 0; i < 4; ++i) {
            const float x = arrow_offsets[i][0].load(), y = arrow_offsets[i][1].load();
            if (!std::isfinite(x) || !std::isfinite(y))
                return false;
            if (scale == 1 && x == 0 && y == 0)
                continue; // old configurations are exact no-ops
            const std::string name = std::string("icon_") + ArrowNames[i] + "_direct";
            const U32 group = panel_scratch.Child(memory, root, name.c_str());
            const U32 pane =
                group ? panel_scratch.Child(memory, group, (name + "_pane").c_str()) : 0;
            const auto geo = pane ? memory.Read(pane + PaneField::Geometry) : std::optional<U32>{};
            if (!geo || !Pointer(*geo, RectField::Size))
                return false;
            const auto kind = memory.Read(*geo + 4);
            if (!kind || (*kind & 65535) != 6)
                return false;
            const auto f = [&](U32 at) -> std::optional<float> {
                const auto bits = memory.Read(at);
                if (!bits)
                    return {};
                const float v = std::bit_cast<float>(*bits);
                return std::isfinite(v) ? std::optional<float>(v) : std::nullopt;
            };
            const auto gx = f(*geo + RectField::X), gy = f(*geo + RectField::Y),
                       w = f(*geo + RectField::Width), h = f(*geo + RectField::Height),
                       xx = f(pane + PaneField::XX), xy = f(pane + PaneField::XY),
                       yx = f(pane + PaneField::YX), yy = f(pane + PaneField::YY),
                       tx = f(pane + PaneField::TranslateX), ty = f(pane + PaneField::TranslateY);
            if (!gx || !gy || !w || !h || !xx || !xy || !yx || !yy || !tx || !ty || *w <= 0 ||
                *h <= 0)
                return false;
            const float cx = *tx + *xx * (*gx + *w * .5f) + *xy * (*gy + *h * .5f),
                        cy = *ty + *yx * (*gx + *w * .5f) + *yy * (*gy + *h * .5f);
            // Scale each arrow about its own visual center. Append overrides
            // of the staged Map transform, leaving the touch rectangle alone.
            std::vector<U32> nodes;
            if (!helper.Transform(memory, group, writes, nodes,
                                  {p.scale * scale, 0, 0, p.scale * scale,
                                   p.x + x + p.scale * (1 - scale) * cx,
                                   p.y + y + p.scale * (1 - scale) * cy}))
                return false;
        }
        return true;
    }

    template <class Memory>
    void ExtendItemFloorShadows(Memory& memory, U32 group, std::vector<Write>& writes) {
        const float extension = item_floor_shadow_up.load();
        if (!(extension > 0))
            return;
        const auto pose = frame[Map];
        for (const char* side : {"bb_map_area_left", "bb_map_area_right"}) {
            const U32 branch = panel_scratch.Child(memory, group, side);
            const U32 pane =
                branch ? panel_scratch.Child(memory, branch, (std::string(side) + "_pane").c_str())
                       : 0;
            if (!pane)
                continue;
            const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
            if (!Pointer(geo, 0x28))
                continue;
            const auto read = [&](U32 at) {
                return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000));
            };
            const float y = read(geo + RectField::Y), h = read(geo + RectField::Height);
            const float scale = pose.scale * read(pane + PaneField::YY),
                        origin = pose.y + pose.scale * read(pane + PaneField::TranslateY);
            const float first = origin + scale * y, last = origin + scale * (y + h);
            const float height = std::abs(last - first);
            if (!std::isfinite(first) || !std::isfinite(last) || !(height > 0))
                continue;
            // Stretch only the native backdrop pane around its lower edge.
            // The sibling item icons and floor selector keep their native pose.
            const float bottom_local = first > last ? y : y + h;
            const float new_scale = scale * (1.f + extension / height);
            helper.Stage(memory, writes, pane + PaneField::YY, std::bit_cast<U32>(new_scale));
            helper.Stage(memory, writes, pane + PaneField::TranslateY,
                         std::bit_cast<U32>(origin + (scale - new_scale) * bottom_local));
        }
    }

    template <class Memory>
    bool Prepare(Memory& memory, U32 layout, std::vector<Write>& writes) {
        std::vector<U32> seen;
        const auto transform = [&](U32 node, unsigned part) {
            auto p = frame[part];
            if (part == Nameplate)
                p.y += header_y;
            return helper.Transform(memory, node, writes, seen, {p.scale, 0, 0, p.scale, p.x, p.y});
        };
        if (layout == cursor) {
            // Native MenuMapDungeon mode: 0=item strip, 1=map, 2=floors.
            auto bits = memory.Read(panel + 0x2c0);
            if (!bits)
                return false;
            const unsigned mode = (*bits >> 8) & 255;
            if (mode > 2)
                return false;
            if (!transform(layout + 8, mode == 2 ? Floors : mode == 0 ? Items : Map))
                return false;
            if (mode == 2) {
                for (auto w : writes)
                    memory.Write(w.address, w.after);
                std::vector<Write> clipped;
                bool ok = true;
                const auto bg = frame[Background];
                for (auto node : seen)
                    if (!ScheduleDetail::Clip(memory, node, -4096.f, bg.x + 320.f * bg.scale,
                                              clipped)) {
                        ok = false;
                        break;
                    }
                for (auto it = writes.rbegin(); it != writes.rend(); ++it)
                    memory.Write(it->address, it->before);
                if (!ok)
                    return false;
                writes.insert(writes.end(), clipped.begin(), clipped.end());
            }
            return true;
        }
        if (layout != panel)
            return transform(layout + 8, Background);
        auto roots = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
             n = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!roots || n != std::optional<U32>(1))
            return false;
        auto all = memory.Read(*roots);
        if (!all || !Named(memory, *all, "all"))
            return false;
        auto list = memory.Read(*all + PaneField::Children),
             count = memory.Read(*all + PaneField::ChildCount);
        if (!list || count != std::optional<U32>(11))
            return false;
        constexpr std::array<const char*, 11> names{
            "icon_touch_direct", "cursor_loupe_g", "disp_no_map_g",    "disp_wing_g",
            "item_set_base_g",   "slide_gauge_g",  "btn_place_name_g", "btn_expansion_g",
            "btn_reduction_g",   "btn_return_l",   "bb_map_area_g"};
        constexpr std::array<unsigned, 11> parts{Map,       Loupe, Map,  Map,    Items, Floors,
                                                 Nameplate, Zoom,  Zoom, Return, Map};
        // Older installed archives hold both bb_map_area animations open.
        // Honor the native zoom state at draw time so those installs also hide
        // the inner shadows when enlarged, without rewriting owned resources.
        // Overview retains native visibility/fading; unrelated groups and the
        // custom outer shadows are unaffected. End restores the staged flags.
        const auto zoom = memory.Read(0x36e2a0) == std::optional<U32>(GuestAddress::SettingsBase)
                              ? memory.Read(GuestAddress::MotionAndMapMode)
                              : std::optional<U32>{};
        const bool zoomed = zoom && ((*zoom >> 24) == 1 || (*zoom >> 24) == 2);
        unsigned found = 0;
        for (unsigned i = 0; i < *count; ++i) {
            auto child = memory.Read(*list + i * 4);
            if (!child)
                return false;
            unsigned j = 0;
            for (; j < names.size(); ++j)
                if (Named(memory, *child, names[j]))
                    break;
            if (j == names.size() || (found & (1u << j)) || !transform(*child, parts[j]))
                return false;
            if (j == 10 && !zoomed && pass == (arrows_early ? 2u : 3u))
                ExtendItemFloorShadows(memory, *child, writes);
            if (j == 0 && !AdjustArrows(memory, *child, writes))
                return false;
            // The native touch Zoom buttons are replaced by the A/text prompt.
            // Draw the arrows and the native overview shadows before the header.
            // The item/floor controls and labels retain their normal late pass.
            if (j == 2 || j == 7 || j == 8 || (j == 10 && zoomed) ||
                (arrows_early && (pass == 2 || pass == 3) &&
                 ((pass == 2) != (j == 0 || j == 10)))) {
                auto flags = memory.Read(*child + PaneField::Flags);
                if (!flags || !helper.Stage(memory, writes, *child + PaneField::Flags,
                                            *flags & ~PaneField::Visible))
                    return false;
            }
            found |= 1u << j;
        }
        return found == 0x7ff;
    }

    template <class Memory>
    float NoMapCloseOpacity(Memory& memory, U32 title) const {
        // SubMenuTitle animates position only. Follow its native exit player,
        // including fractional frames when the menu runs at 60 Hz.
        const U32 players = memory.Read(title + 0x14c).value_or(0),
                  count = memory.Read(title + 0x150).value_or(0);
        if (count > 64 || !Pointer(players, count * 4))
            return 1.f;
        for (unsigned i = 0; i < count; ++i) {
            const U32 player = memory.Read(players + 4 * i).value_or(0);
            if (!Pointer(player, 0x18) ||
                !DialogueScale::Name(memory, memory.Read(player + 4).value_or(0),
                                     "in_out_anim_player"))
                continue;
            const U32 clip = memory.Read(player + 0xc).value_or(0);
            if (!Pointer(clip, 0x18) ||
                !DialogueScale::Name(memory, memory.Read(clip + 8).value_or(0),
                                     "out_sub_title_anim"))
                break;
            const U32 duration = memory.Read(clip + 0xc).value_or(0);
            const float frame = std::bit_cast<float>(memory.Read(player + 0x10).value_or(0));
            if (duration && std::isfinite(frame))
                return 1.f - std::clamp(frame / float(duration), 0.f, 1.f);
        }
        return 1.f;
    }

    template <class Memory>
    bool PrepareNoMap(Memory& memory, std::vector<Write>& writes) {
        const U32 root = panel + 8;
        const U32 all = panel_scratch.Child(memory, root, "all");
        const U32 group = panel_scratch.Child(memory, all, "disp_no_map_g");
        const U32 pane = panel_scratch.Child(memory, group, "disp_no_map_pane");
        if (!pane)
            return false;
        const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, RectField::Size) || (memory.Read(geo + 4).value_or(0) & 65535) != 6)
            return false;
        const auto read = [&](U32 at) {
            return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000u));
        };
        const float scale = no_map_label.scale.load(), w = read(geo + RectField::Width),
                    h = read(geo + RectField::Height);
        const float x = 200 + no_map_label.x.load() - scale * (read(geo + RectField::X) + w * .5f);
        const float y = 120 + no_map_label.y.load() - scale * (read(geo + RectField::Y) + h * .5f);
        if (!(scale > 0 && w > 0 && h > 0) || !std::isfinite(x) || !std::isfinite(y))
            return false;
        // Submit only the original localized sprite. Its native parent may be
        // hidden based on ownership even when the current entrance is mapless.
        const U32 list = memory.Read(root + PaneField::Children).value_or(0);
        const auto flags = memory.Read(pane + PaneField::Flags);
        if (!Pointer(list) || !flags || !helper.Stage(memory, writes, list, pane) ||
            !helper.Stage(memory, writes, root + PaneField::ChildCount, 1) ||
            !helper.Stage(memory, writes, pane + PaneField::Flags, *flags | PaneField::Visible))
            return false;
        const U32 title = memory.Read(owner + 0x20).value_or(0);
        float alpha = 1.f;
        if (LayoutNamed(memory, title, "SubMenuTitle")) {
            const U32 title_all = panel_scratch.Child(memory, title + 8, "all");
            if (title_all)
                alpha = read(title_all + PaneField::Alpha) * NoMapCloseOpacity(memory, title);
        }
        if (!(alpha >= 0.f && alpha <= 1.f))
            return false;
        for (auto [offset, v] : {std::pair{PaneField::XX, scale},
                                 {PaneField::XY, 0.f},
                                 {PaneField::TranslateX, x},
                                 {PaneField::YX, 0.f},
                                 {PaneField::YY, scale},
                                 {PaneField::TranslateY, y},
                                 {PaneField::Alpha, alpha}})
            if (!helper.Stage(memory, writes, pane + offset, std::bit_cast<U32>(v)))
                return false;
        return true;
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen) {
        pass = screen;
        if (screen != 4)
            return;
        routed.clear();
        border_overlay = false;
        arrows_early = false;
        header_y = 0;
        // Read the same native title displacement used by the pause header.
        helper.slide_active = true;
        helper.ReadHeaderTransition(memory, manager);
        helper.slide_active = false;
        header_y = helper.header_native_y;
        auto mode = Dungeon(memory, owner);
        if (!valid || !mode || *mode != dungeon)
            return;
        if (!Pointer(manager, 0x24))
            return;
        std::array<U32, 5> addresses{};
        std::array<NativeInventory::Hook::Buckets, 5> queues;
        constexpr std::array<unsigned, 5> screens{4, 5, 1, 3, 2};
        for (unsigned i = 0; i < screens.size(); ++i) {
            auto q = memory.Read(manager + 8 + screens[i] * 4);
            if (!q || !helper.ReadQueue(memory, *q, queues[i]))
                return;
            addresses[i] = *q;
            for (unsigned j = 0; j < i; ++j)
                if (addresses[j] == *q)
                    return;
        }
        unsigned submitted = 0;
        for (auto& bucket : queues[1])
            submitted += std::count(bucket.begin(), bucket.end(), panel);
        if (submitted != 1)
            return;
        std::vector<U32> moved;
        for (unsigned q = 0; q < 2; ++q)
            for (unsigned p = 0; p < 16; ++p) {
                auto& bucket = queues[q][p];
                for (auto it = bucket.begin(); it != bucket.end();) {
                    const U32 entry = *it;
                    const bool match =
                        q == 0 ? (entry && (entry == backgrounds[0] || entry == backgrounds[1]))
                               : (entry == panel || (cursor && entry == cursor));
                    if (!match) {
                        ++it;
                        continue;
                    }
                    const bool label = entry == panel && MaplessArea(memory, owner, dungeon);
                    if (dungeon || label) {
                        std::vector<Write> preview;
                        if (label ? !PrepareNoMap(memory, preview)
                                  : !Prepare(memory, entry, preview))
                            return;
                        auto& target = queues[q + 2][p];
                        if (target.size() >= 32)
                            return;
                        for (auto& b : queues[q + 2])
                            if (std::find(b.begin(), b.end(), entry) != b.end())
                                return;
                        target.push_back(entry);
                        moved.push_back(entry);
                    }
                    it = bucket.erase(it);
                }
            }

        // Native top-screen order is: background layout 1, map/radar batch 4,
        // layout 2 (banner/text), batch 5, layout 3 (menu controls). Insert the
        // border FIRST in layout 2, never around or after the menu's root.
        const bool panels = side_panels.load() || top_strip.load();
        const auto window = dungeon ? MapWindow(memory) : std::nullopt;
        const bool feather =
            window && (*window)[2] > 0 && (*window)[2] < 240 && top_blend.load() > 0;
        const bool overlay =
            window && (panels || feather) &&
            std::find(moved.begin(), moved.end(), backgrounds[1]) != moved.end() &&
            (!panels || std::find(moved.begin(), moved.end(), backgrounds[0]) != moved.end());
        const bool early = dungeon && std::find(moved.begin(), moved.end(), panel) != moved.end();
        std::vector<U32> prefix;
        if (overlay) {
            if (panels)
                prefix.push_back(backgrounds[0]);
            prefix.push_back(backgrounds[1]);
        }

        // Native MessageWindow draws before the final menu layer. Draw the
        // direction arrows before it as well, in their owning layout context.
        if (early)
            prefix.push_back(panel);
        for (const auto& bucket : queues[4])
            for (auto entry : prefix)
                if (std::find(bucket.begin(), bucket.end(), entry) != bucket.end())
                    return;
        auto& first = queues[4][0];
        if (first.size() + prefix.size() > 32)
            return;
        first.insert(first.begin(), prefix.begin(), prefix.end());
        for (unsigned q = 0; q < queues.size(); ++q)
            for (unsigned p = 0; p < 16; ++p)
                for (unsigned i = 0; i < queues[q][p].size(); ++i)
                    if (!memory.Read(DrawQueue::Entry(addresses[q], p, i)))
                        return;
        for (unsigned q = 0; q < queues.size(); ++q) {
            unsigned total = 0;
            for (unsigned p = 0; p < 16; ++p) {
                auto& b = queues[q][p];
                for (unsigned i = 0; i < b.size(); ++i)
                    memory.Write(DrawQueue::Entry(addresses[q], p, i), b[i]);
                memory.Write(DrawQueue::Count(addresses[q], p), b.size());
                total += b.size();
            }
            memory.Write(addresses[q] + DrawQueue::Total, total);
        }
        routed = std::move(moved);
        border_overlay = overlay;
        arrows_early = early;
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout) {
        frames.emplace_back();
        if (!valid)
            return;
        if (!dungeon) {
            if (pass == 3 && layout == panel && std::ranges::find(routed, panel) != routed.end()) {
                std::vector<Write> writes;
                if (PrepareNoMap(memory, writes)) {
                    for (auto w : writes)
                        memory.Write(w.address, w.after);
                    frames.back() = std::move(writes);
                } else if (memory.Read(panel + 8 + 0x18)) {
                    helper.Stage(memory, frames.back(), panel + 8 + 0x18, 0);
                    memory.Write(panel + 8 + 0x18, 0);
                }
            }
            return;
        }
        auto& saved = frames.back();
        if (pass >= 1 && pass <= 3 && std::ranges::find(routed, layout) != routed.end()) {
            std::vector<Write> writes;
            if (Prepare(memory, layout, writes)) {
                for (const auto& w : writes)
                    memory.Write(w.address, w.after);
                saved = std::move(writes);
            }
        }
        if constexpr (requires { memory.HasNameOutline(U32{}); }) {
            if (layout == panel && HDFont::enabled.load() && HDFont::smooth_file_names.load()) {
                const U32 label =
                    VisiblePath(memory, layout + 8, {"all", "btn_place_name_g", "e_place_name_g"});
                FileNameOutline::Apply(memory, label, "place", helper, saved);
            }
        }
    }

    template <class Memory>
    U32 PromptRoot(Memory& memory, U32 layout, U32 stack_pointer, bool wide) {
        map_prompts.map_mode = true;
        map_prompts.pass = ~0u;
        map_prompts.group = PromptGroup();
        map_prompts.map_options = PromptOptions();
        if (valid && dungeon && pass == 3 && layout == panel &&
            std::find(routed.begin(), routed.end(), layout) != routed.end()) {
            std::vector<Write> probe;
            std::vector<U32> nodes;
            map_prompts.icon = map_prompts.text = 0;
            map_prompts.texture = map_prompts.Parts(memory);
            if (helper.Transform(memory, layout + 8, probe, nodes, {1, 0, 0, 1, 0, 0}))
                for (auto node : nodes) {
                    auto geo = memory.Read(node + PaneField::Geometry);
                    if (!geo)
                        continue;
                    auto kind = memory.Read(*geo + 4);
                    if (!kind)
                        continue;
                    if (!map_prompts.icon && (*kind & 65535) == 6 && Pointer(*geo, RectField::Size))
                        map_prompts.icon = node;
                    if (!map_prompts.text && (*kind & 65535) == 3 && Pointer(*geo, TextField::Size)) {
                        auto font = memory.Read(*geo + 0x28);
                        if (font && Pointer(*font, 0x14))
                            map_prompts.text = node;
                    }
                }
            auto group = shadow_scratch.Child(memory, backgrounds[1] + 8, "backGround");
            auto pane = group ? shadow_scratch.Child(memory, group, "map_base") : 0;
            auto alpha = pane ? memory.Read(pane + PaneField::Alpha) : std::optional<U32>{};
            if (alpha && map_prompts.icon && map_prompts.text && map_prompts.texture) {
                float a = std::bit_cast<float>(*alpha);
                if (std::isfinite(a) && a >= 0 && a <= 1) {
                    map_prompts.native_alpha = a;
                    map_prompts.panel = layout;
                    map_prompts.pass = 3;
                }
            }
        }
        return map_prompts.Root(memory, layout, stack_pointer, wide);
    }

    // Read the map's native backdrop before its temporary draw transform. Its
    // bounds, rather than the scrolling floor artwork, define the fixed window.
    template <class Memory>
    std::optional<std::array<float, 4>> MapWindow(Memory& memory) {
        if (!LayoutNamed(memory, backgrounds[1], "BackGround"))
            return {};
        auto group = panel_scratch.Child(memory, backgrounds[1] + 8, "backGround");
        auto pane = group ? panel_scratch.Child(memory, group, "map_base") : 0;
        auto geo = pane ? memory.Read(pane + PaneField::Geometry) : std::optional<U32>{};
        if (!geo || !Pointer(*geo, RectField::Size))
            return {};
        auto kind = memory.Read(*geo + 4);
        if (!kind || (*kind & 65535) != 6)
            return {};
        const auto f = [&](U32 at) -> std::optional<float> {
            auto bits = memory.Read(at);
            if (!bits)
                return {};
            float v = std::bit_cast<float>(*bits);
            return std::isfinite(v) ? std::optional<float>(v) : std::nullopt;
        };
        auto x = f(pane + PaneField::TranslateX), y = f(pane + PaneField::TranslateY),
             sx = f(pane + PaneField::XX), sy = f(pane + PaneField::YY), xy = f(pane + PaneField::XY),
             yx = f(pane + PaneField::YX), gx = f(*geo + RectField::X), gy = f(*geo + RectField::Y),
             w = f(*geo + RectField::Width), h = f(*geo + RectField::Height);
        if (!x || !y || !sx || !sy || !xy || !yx || !gx || !gy || !w || !h || *sx <= 0 ||
            *sy <= 0 || *w <= 0 || std::abs(*xy) > .0001f || std::abs(*yx) > .0001f)
            return {};
        const auto p = frame[Background];
        const float left = (*x + *sx * *gx) * p.scale + p.x, right = left + *sx * *w * p.scale,
                    top = (*y + *sy * *gy) * p.scale + p.y;
        if (!std::isfinite(left) || !std::isfinite(right) || !std::isfinite(top) || right <= left)
            return {};
        return std::array{left, right, top, top + *sy * *h * p.scale};
    }

    template <class Memory>
    U32 PanelRoot(Memory& memory, U32 layout, U32 stack_pointer, U32 content = 0) {
        panel_scratch.frames.emplace_back();
        auto& saved = panel_scratch.frames.back();
        const U32 root = content ? content : layout + 8;
        const bool foreground = border_overlay && pass == 2 && layout == backgrounds[0];
        const bool sides = side_panels.load(), top = top_strip.load();
        if ((!sides && !top) || !valid || !dungeon ||
            (!foreground && (pass != 1 || layout != backgrounds[0])) ||
            !LayoutNamed(memory, backgrounds[0], "CommonBottomBg") ||
            std::find(routed.begin(), routed.end(), layout) == routed.end())
            return root;
        const auto window = border_overlay ? MapWindow(memory) : std::nullopt;
        if (foreground && !window)
            return root;
        const auto all = panel_scratch.Child(memory, backgrounds[0] + 8, "all");
        std::array<U32, 2> sources{panel_scratch.Child(memory, all, "common_bottom_bg_pane0"),
                                   panel_scratch.Child(memory, all, "common_bottom_bg_pane1")};
        if (!all || !sources[0] || !sources[1])
            return root;
        const float dark = panel_darkness.load();
        if (!std::isfinite(dark) || dark < 0 || dark > 1)
            return root;
        std::array<ButtonPose, 2> poses;
        for (unsigned i = 0; i < 2; ++i) {
            poses[i] = {panels[i].x.load(), panels[i].y.load(), panels[i].scale.load()};
            const auto p = poses[i];
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale) ||
                p.scale <= 0)
                return root;
        }
        const ButtonPose strip{top_panel.x.load(), top_panel.y.load(), top_panel.scale.load()};
        if (top && (!std::isfinite(strip.x) || !std::isfinite(strip.y) ||
                    !std::isfinite(strip.scale) || strip.scale <= 0))
            return root;
        const unsigned side_count = sides ? 14 : 0, count = side_count + (top ? 8 : 0);
        constexpr U32 Size = 0x3000;
        if (stack_pointer < 0x104000 || (stack_pointer & 7))
            return root;
        const U32 base = stack_pointer - Size;
        for (U32 at = base - Size; at < stack_pointer; at += 4)
            if (!memory.Read(at))
                return root;
        std::array<U32, Size / 4> words{};
        const auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        const auto f = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        const auto copy = [&](U32 at, U32 from, U32 size) {
            for (U32 j = 0; j < size; j += 4) {
                auto v = memory.Read(from + j);
                if (!v)
                    return false;
                put(at + j, *v);
            }
            return true;
        };
        if (!copy(0, root, PaneField::Size))
            return root;
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildCount, count);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        // This root contains border pieces only. Existing UI roots remain in
        // their native queues, after the border, without any added nesting.
        // Both native halves form a complete320x240 panel. Repeat above it,
        // exactly like Items/Masks/Gear; never crop/stretch one half into a panel.
        for (unsigned i = 0; i < count; ++i) {
            const bool top_tile = i >= side_count, shadow = !top_tile && i >= 8;
            const unsigned side = shadow ? (i - 8) / 3 : i / 4;
            const unsigned half = shadow ? 0 : (top_tile ? i - side_count : i) % 2;
            const unsigned upper = shadow || top_tile ? 0 : (i % 4) / 2,
                           band = shadow ? (i - 8) % 3 : 0;
            const auto source = sources[half];
            auto geo = memory.Read(source + PaneField::Geometry),
                 alpha = memory.Read(source + PaneField::Alpha);
            if (!geo || !Pointer(*geo, RectField::Size) || !alpha)
                return root;
            auto kind = memory.Read(*geo + 4);
            if (!kind || (*kind & 65535) != 6)
                return root;
            const float a = std::bit_cast<float>(*alpha);
            if (!std::isfinite(a) || a < 0 || a > 1)
                return root;
            const U32 node = 0x200 + i * 0x200, g = node + PaneField::Size;
            if (!copy(node, source, PaneField::Size) || !copy(g, *geo, RectField::Size))
                return root;
            put(PaneField::Size + i * 4, base + node);
            put(node + PaneField::Geometry, base + g);
            put(node + PaneField::Children, 0);
            put(node + PaneField::ChildCount, 0);
            put(node + PaneField::ChildLayout, 0);
            put(node + PaneField::ChildGroup, 0xffff);
            auto p = top_tile ? strip : poses[side];
            // Four complete panels, edge-to-edge; one pose moves/scales them all.
            if (top_tile)
                p.x += ((i - side_count) / 2) * 320 * p.scale;
            for (unsigned j = 0; j < 8; ++j)
                f(node + PaneField::XX + j * 4, (j == 0 || j == 5) ? p.scale : 0);
            f(node + PaneField::TranslateX, p.x);
            f(node + PaneField::TranslateY, p.y + (shadow  ? 240 + 2.f * band
                                                   : upper ? -240.f
                                                           : 0.f) *
                                                      p.scale);
            for (unsigned c = 0; c < 3; ++c) {
                const float color = std::bit_cast<float>(words[(node + PaneField::Red + c * 4) / 4]);
                if (!std::isfinite(color))
                    return root;
                f(node + PaneField::Red + c * 4, shadow ? 0 : color * (1 - dark));
            }
            if (shadow) {
                f(node + PaneField::Alpha, a * (.32f - .09f * band));
                f(g + 0x14, 0);
                f(g + 0x18, 0);
                f(g + 0x20, 320);
                f(g + 0x24, 2);
            }
            if (window) {
                // Split each tile into disjoint background/foreground pieces.
                // Keeping the UV transform preserves texel proportions, even
                // for the mirrored right half. Disjoint pieces also preserve
                // native fade opacity instead of drawing translucent tiles twice.
                const U32 axis = top_tile ? 1 : 0;
                const auto get = [&](U32 at) { return std::bit_cast<float>(words[at / 4]); };
                const U32 basis = node + (axis ? PaneField::YY : PaneField::XX),
                          translation = node + (axis ? PaneField::TranslateY : PaneField::TranslateX);
                const float origin = get(g + 0x14 + axis * 4), extent = get(g + 0x20 + axis * 4),
                            scale = get(basis);
                const float begin = get(translation) + origin * scale, end = begin + extent * scale;
                const float edge = (*window)[top_tile ? 2 : side ? 1 : 0];
                if (!std::isfinite(begin) || !std::isfinite(end) || end <= begin)
                    return root;
                const bool keep_before =
                    foreground ? (top_tile || side == 0) : (!top_tile && side == 1);
                const float lo = keep_before ? begin : std::max(begin, edge),
                            hi = keep_before ? std::min(end, edge) : end;
                if (hi <= lo)
                    put(node + PaneField::Flags, words[(node + PaneField::Flags) / 4] & ~1u);
                else if (lo != begin || hi != end) {
                    const float fraction = (lo - begin) / (end - begin),
                                ratio = (hi - lo) / (end - begin);
                    f(basis, scale * ratio);
                    f(translation, lo - origin * scale * ratio);
                    const float uv_origin = get(g + 0x28 + axis * 4),
                                uv_extent = get(g + 0x30 + axis * 4);
                    if (!std::isfinite(uv_origin) || !std::isfinite(uv_extent))
                        return root;
                    for (U32 row : {PaneField::UvTransform, PaneField::UvSecondRow}) {
                        const float uv_basis = get(node + row + axis * 4),
                                    offset = get(node + row + 8);
                        if (!std::isfinite(uv_basis) || !std::isfinite(offset))
                            return root;
                        f(node + row + axis * 4, uv_basis * ratio);
                        f(node + row + 8,
                          offset + uv_basis * (uv_origin * (1 - ratio) + fraction * uv_extent));
                    }
                }
            }
        }
        for (U32 i = 0; i < words.size(); ++i)
            saved.writes.push_back({base + 4 * i, *memory.Read(base + 4 * i), words[i]});
        for (auto w : saved.writes)
            memory.Write(w.address, w.after);
        saved.sp = stack_pointer;
        return base;
    }

    template <class Memory>
    void RememberDescription(Memory& memory, U32 layout) {
        if (IsDescription(memory, layout))
            description_layout = layout;
    }

    // Exclude the live description plate from side-shadow geometry. The plate
    // is translucent: drawing shadows earlier still leaves dark bands visible
    // through it. Use its final world rectangle, including editor placement.
    template <class Memory>
    std::optional<std::array<float, 4>> DescriptionBounds(Memory& memory) const {
        // The shared message manager can point at another window. Prefer the
        // actual map description seen during native layout calculation, then
        // validate its context/message again before using it on this frame.
        U32 layout = description_layout;
        if (!IsDescription(memory, layout))
            layout = memory.Read(GuestAddress::MessageWindowPointer).value_or(0);
        if (!IsDescription(memory, layout))
            return {};
        const auto panels = MessageLayout::Read(memory, layout, false);
        std::optional<std::array<float, 4>> bounds;
        for (const auto& p : panels) {
            const auto& x = p.transform[0];
            const auto& y = p.transform[1];
            // Opening animations and mirrored panes need not have perfectly
            // axis-aligned, positive bases. Bound all four transformed corners.
            std::array<float, 4> rect{x[0], y[0], x[0], y[0]};
            for (unsigned corner = 1; corner < 4; ++corner) {
                const float px = x[0] + (corner & 1 ? x[3] : 0) + (corner & 2 ? x[2] : 0),
                            py = y[0] + (corner & 1 ? y[3] : 0) + (corner & 2 ? y[2] : 0);
                rect[0] = std::min(rect[0], px);
                rect[1] = std::min(rect[1], py);
                rect[2] = std::max(rect[2], px);
                rect[3] = std::max(rect[3], py);
            }
            if (rect[0] >= rect[2] || rect[1] >= rect[3])
                continue;
            if (!bounds)
                bounds = rect;
            else {
                (*bounds)[0] = std::min((*bounds)[0], rect[0]);
                (*bounds)[1] = std::min((*bounds)[1], rect[1]);
                (*bounds)[2] = std::max((*bounds)[2], rect[2]);
                (*bounds)[3] = std::max((*bounds)[3], rect[3]);
            }
        }
        return bounds;
    }

    using Rectangle = std::array<float, 4>;

    static std::vector<Rectangle> Outside(Rectangle box, const std::optional<Rectangle>& cover) {
        if (!cover)
            return {box};
        const float l = std::max(box[0], (*cover)[0]), t = std::max(box[1], (*cover)[1]),
                    r = std::min(box[2], (*cover)[2]), b = std::min(box[3], (*cover)[3]);
        if (l >= r || t >= b)
            return {box};
        std::vector<Rectangle> pieces;
        const auto add = [&](Rectangle part) {
            if (part[0] < part[2] && part[1] < part[3])
                pieces.push_back(part);
        };
        add({box[0], box[1], box[2], t});
        add({box[0], b, box[2], box[3]});
        add({box[0], t, l, b});
        add({r, t, box[2], b});
        return pieces;
    }

    template <class Memory>
    U32 ShadowRoot(Memory& memory, U32 layout, U32 stack_pointer, U32 content = 0) {
        shadow_scratch.frames.emplace_back();
        auto& saved = shadow_scratch.frames.back();
        const U32 root = content ? content : layout + 8;
        const bool foreground = border_overlay && pass == 2 && layout == backgrounds[1];
        // A disabled/invalid shadow must never redraw the map backdrop above
        // the floor artwork. Return an empty container for this extra pass.
        const auto fallback = [&]() -> U32 {
            if (!foreground)
                return root;
            constexpr U32 EmptySize = PaneField::Size;
            if (stack_pointer < 0x104000 || (stack_pointer & 7))
                return root;
            const U32 base = stack_pointer - EmptySize;
            std::vector<Write> empty;
            for (U32 off = 0; off < EmptySize; off += 4) {
                auto old = memory.Read(base + off), value = memory.Read(root + off);
                if (!old || !value)
                    return root;
                if (off == 0x14 || off == 0x18 || off == 0x20 || off == 0x28)
                    *value = 0;
                empty.push_back({base + off, *old, *value});
            }
            saved.writes = std::move(empty);
            saved.sp = stack_pointer;
            for (auto w : saved.writes)
                memory.Write(w.address, w.after);
            return base;
        };
        if (!valid || !dungeon || (!foreground && (pass != 1 || layout != backgrounds[1])) ||
            !LayoutNamed(memory, backgrounds[1], "BackGround") ||
            std::find(routed.begin(), routed.end(), layout) == routed.end())
            return fallback();
        // The foreground map pass owns its shadow. Drawing the earlier copy too
        // would darken it twice while the menu fades.
        if (!foreground && border_overlay)
            return fallback();
        const float width = NativeInventory::shadow_width.load(),
                    opacity = NativeInventory::shadow_opacity.load();
        const bool shadows = std::isfinite(width) && width > 0 && width <= 3 &&
                             std::isfinite(opacity) && opacity > 0 && opacity <= 1;
        auto all = shadow_scratch.Child(memory, backgrounds[1] + 8, "backGround");
        auto source = all ? shadow_scratch.Child(memory, all, "map_base") : 0;
        if (!source)
            return fallback();
        auto geometry = memory.Read(source + PaneField::Geometry),
             flags = memory.Read(source + PaneField::Flags);
        const auto xy = memory.Read(source + PaneField::XY), yx = memory.Read(source + PaneField::YX);
        // Native animation can leave -0.0 in the off-axis terms. It describes
        // the same axis-aligned rectangle as +0.0; compare numbers, not bits.
        if (!geometry || !Pointer(*geometry, RectField::Size) || !flags || !(*flags & 1) || !xy ||
            !yx || std::bit_cast<float>(*xy) != 0.f || std::bit_cast<float>(*yx) != 0.f)
            return fallback();
        auto type = memory.Read(*geometry + 4);
        if (!type || (*type & 65535) != 6)
            return fallback();
        const auto read = [&](U32 at) -> std::optional<float> {
            auto bits = memory.Read(at);
            if (!bits)
                return {};
            float v = std::bit_cast<float>(*bits);
            return std::isfinite(v) ? std::optional<float>(v) : std::nullopt;
        };
        auto x = read(source + PaneField::TranslateX), sx = read(source + PaneField::XX),
             gx = read(*geometry + RectField::X), gw = read(*geometry + RectField::Width),
             alpha = read(source + PaneField::Alpha);
        if (!x || !sx || !gx || !gw || !alpha || *sx <= 0 || *gw <= 0 || *alpha <= 0 || *alpha > 1)
            return fallback();
        // Begin has already applied the background pose in this layout.
        const auto background = GearMenu::Pose{};
        const float left = (*x + *gx * *sx) * background.scale + background.x,
                    right = left + *gw * *sx * background.scale,
                    band_width = 16.f * *sx * background.scale * width / 12.f;
        // Begin applied the live backdrop transform. Fill just the gap between
        // its top edge and the screen edge while the title slides over it.
        const auto y = read(source + PaneField::TranslateY), sy = read(source + PaneField::YY),
                   gy = read(*geometry + RectField::Y), gh = read(*geometry + RectField::Height),
                   v = read(*geometry + 0x2c), dv = read(*geometry + 0x34);
        const float top = y && sy && gy ? *y + *sy * *gy : 0;
        // Extend the two shadow bands in screen pixels at any map scale.
        // Keep their original bottom edge and clip the added height at screen Y=0.
        const float extend = sy && *sy > 0 && gh && *gh > 0 && top > 0
                                 ? std::min(shadow_extension_up.load(), top) / *sy
                                 : 0.f;
        const bool strip = top > 0 && top <= 240 && sy && *sy > 0 && gh && *gh > 0 && v && dv;
        const float blend =
            strip && foreground ? std::min({top_blend.load(), 240.f - top, *gh * *sy * .5f}) : 0.f;
        if (!shadows && !strip)
            return fallback();
        const auto description = shadows ? DescriptionBounds(memory) : std::nullopt;
        const U32 first_node = description ? 0x300 : 0x200;
        const U32 Size = (shadows ? (description ? 0xc400u : 0x3200u) : first_node) +
                         (strip ? 0x200u : 0u) + (blend > 0 ? 0x200u : 0u);
        if (stack_pointer < 0x104000 || (stack_pointer & 7))
            return fallback();
        const U32 base = stack_pointer - Size;
        for (U32 at = base - Size; at < stack_pointer; at += 4)
            if (!memory.Read(at))
                return fallback();
        std::vector<U32> words(Size / 4);
        const auto put = [&](U32 at, U32 value) { words[at / 4] = value; };
        const auto f = [&](U32 at, float value) { put(at, std::bit_cast<U32>(value)); };
        const auto copy = [&](U32 at, U32 from, U32 size) {
            for (U32 j = 0; j < size; j += 4) {
                auto v = memory.Read(from + j);
                if (!v)
                    return false;
                put(at + j, *v);
            }
            return true;
        };
        if (!copy(0, root, PaneField::Size))
            return fallback();
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        if (!foreground)
            put(PaneField::Size, root);
        // Match the brown background's twelve-band quadratic falloff. Bands
        // sit entirely beyond either edge, so they cannot darken the map itself.
        unsigned emitted = 0;
        for (unsigned side = 0; shadows && side < 2; ++side)
            for (unsigned band = 0; band < 12; ++band) {
                const unsigned index = emitted;
                const U32 node = (description ? 0x300u : 0x200u) + index * 0x200,
                          geo = node + PaneField::Size;
                if (!copy(node, source, PaneField::Size) || !copy(geo, *geometry, RectField::Size))
                    return fallback();
                put(node + PaneField::Geometry, base + geo);
                put(node + PaneField::Children, 0);
                put(node + PaneField::ChildCount, 0);
                put(node + PaneField::ChildLayout, 0);
                put(node + PaneField::ChildGroup, 0xffff);
                if (extend > 0) {
                    f(geo + RectField::Y, *gy - extend);
                    f(geo + RectField::Height, *gh + extend);
                }
                const float scale = band_width / *gw, t = (band + .5f) / 12.f;
                const float x = side ? left - (band + 1) * band_width : right + band * band_width;
                f(node + PaneField::XX, scale);
                f(node + PaneField::TranslateX, x - *gx * scale);
                if (foreground) {
                    const float y = std::bit_cast<float>(words[(node + PaneField::TranslateY) / 4]);
                    const float sy = std::bit_cast<float>(words[(node + PaneField::YY) / 4]);
                    if (!std::isfinite(y) || !std::isfinite(sy))
                        return fallback();
                    f(node + PaneField::TranslateY, y * background.scale + background.y);
                    f(node + PaneField::YY, sy * background.scale);
                }
                for (unsigned c = 0; c < 3; ++c)
                    f(node + PaneField::Red + c * 4, 0);
                f(node + PaneField::Alpha, *alpha * opacity * .5f * (1 - t) * (1 - t));
                if (!description) {
                    put(PaneField::Size + (emitted++ + (foreground ? 0 : 1)) * 4, base + node);
                    continue;
                }
                const auto get = [&](U32 at) { return std::bit_cast<float>(words[at / 4]); };
                const float gy = get(geo + RectField::Y), gh = get(geo + RectField::Height),
                            sy = get(node + PaneField::YY),
                            y = get(node + PaneField::TranslateY) + gy * sy;
                if (!std::isfinite(y) || !std::isfinite(gh) || !std::isfinite(sy) || gh <= 0 ||
                    sy <= 0)
                    return fallback();
                const Rectangle full{x, y, x + band_width, y + gh * sy};
                std::array<U32, 0x200 / 4> original{};
                std::copy_n(words.begin() + node / 4, original.size(), original.begin());
                for (const auto& part : Outside(full, description)) {
                    if (emitted >= 96)
                        return fallback();
                    const U32 dest = (description ? 0x300u : 0x200u) + emitted * 0x200,
                              dg = dest + PaneField::Size;
                    std::copy(original.begin(), original.end(), words.begin() + dest / 4);
                    put(PaneField::Size + (emitted++ + (foreground ? 0 : 1)) * 4, base + dest);
                    put(dest + PaneField::Geometry, base + dg);
                    for (unsigned axis = 0; axis < 2; ++axis) {
                        const float extent = full[axis + 2] - full[axis],
                                    ratio = (part[axis + 2] - part[axis]) / extent,
                                    fraction = (part[axis] - full[axis]) / extent;
                        const U32 basis = dest + (axis ? PaneField::YY : PaneField::XX),
                                  translation =
                                      dest + (axis ? PaneField::TranslateY : PaneField::TranslateX);
                        const float scaled = get(basis) * ratio;
                        f(basis, scaled);
                        f(translation, part[axis] - get(dg + 0x14 + axis * 4) * scaled);
                        const float uv_origin = get(dg + 0x28 + axis * 4),
                                    uv_extent = get(dg + 0x30 + axis * 4);
                        for (U32 row : {PaneField::UvTransform, PaneField::UvSecondRow}) {
                            const float uv_basis = get(dest + row + axis * 4),
                                        offset = get(dest + row + 8);
                            f(dest + row + axis * 4, uv_basis * ratio);
                            f(dest + row + 8,
                              offset + uv_basis * (uv_origin * (1 - ratio) + fraction * uv_extent));
                        }
                    }
                }
            }
        if (strip) {
            const U32 node = first_node + emitted * 0x200, geo = node + PaneField::Size;
            if (!copy(node, source, PaneField::Size) || !copy(geo, *geometry, RectField::Size))
                return fallback();
            put(node + PaneField::Geometry, base + geo);
            put(node + PaneField::Children, 0);
            put(node + PaneField::ChildCount, 0);
            put(node + PaneField::ChildLayout, 0);
            put(node + PaneField::ChildGroup, 0xffff);
            // Sample past the dark rim when feathering. At the seam the cover
            // below starts on exactly the same texel as the reflected strip.
            const float local_height = top / *sy, overlap = blend / *sy;
            const float join_v = *v + *dv * (overlap / *gh);
            const float uv_height = *dv * std::min(local_height / *gh, 1.f - overlap / *gh);
            f(geo + RectField::Y, *gy - local_height);
            f(geo + RectField::Height, local_height);
            f(geo + 0x2c, join_v + uv_height);
            f(geo + 0x34, -uv_height);
            put(PaneField::Size + (emitted++ + (foreground ? 0 : 1)) * 4, base + node);
            if (blend > 0) {
                // The early foreground pass draws after the dungeon floor and
                // before buttons and arrows. Fade this private copy of map_base
                // over the room art, keeping custom textures and native opacity.
                const U32 cover = node + 0x200, cg = cover + PaneField::Size;
                std::copy_n(words.begin() + node / 4, 0x200 / 4, words.begin() + cover / 4);
                put(cover + PaneField::Geometry, base + cg);
                f(cg + 0x18, *gy);
                f(cg + 0x24, overlap);
                f(cg + 0x2c, join_v);
                f(cg + 0x34, *dv * (overlap / *gh));
                const U32 flags = words[(geo + 0xc) / 4];
                put(cg + 0xc, flags & ~0x00ffff00u);
                for (unsigned corner = 0; corner < 4; ++corner)
                    for (unsigned channel = 0; channel < 4; ++channel) {
                        const U32 i = 4 * corner + channel;
                        // Uniform white/alpha, uniform RGBA or four vertex colors.
                        const U32 value =
                            (flags & 0xff0000u)
                                ? (channel == 3 ? words[(geo + 0x48) / 4] : std::bit_cast<U32>(1.f))
                                : words[(geo + 0x3c) / 4 + ((flags & 0xff00u) ? channel : i)];
                        put(cg + 0x3c + 4 * i, corner >= 2 && channel == 3 ? 0 : value);
                    }
                put(PaneField::Size + (emitted++ + (foreground ? 0 : 1)) * 4, base + cover);
            }
        }
        put(PaneField::ChildCount, emitted + (foreground ? 0 : 1));
        for (U32 i = 0; i < words.size(); ++i)
            saved.writes.push_back({base + 4 * i, *memory.Read(base + 4 * i), words[i]});
        for (auto w : saved.writes)
            memory.Write(w.address, w.after);
        saved.sp = stack_pointer;
        return base;
    }

    template <class Memory>
    void End(Memory& memory) {
        if (frames.empty())
            return;
        for (auto it = frames.back().rbegin(); it != frames.back().rend(); ++it)
            memory.Write(it->address, it->before);
        frames.pop_back();
    }

    template <class Memory>
    void RestoreMarkerStyle(Memory& memory) {
        if (marker_style_restore)
            memory.Write(GuestAddress::MinimapMarkerStyle, *marker_style_restore);
        marker_style_restore.reset();
    }

    template <class Memory>
    void BeforeMap(Memory& memory) {
        RestoreMarkerStyle(memory);
        precise_markers = false;
        marker_return = 0;
        armed = valid && NativeMinimap::Hook::Queue(memory, 6, before);
        if (!armed || !dungeon ||
            memory.Read(0x36e2a0) != std::optional<U32>(GuestAddress::SettingsBase))
            return;
        // Native MapTransformUpdate sets Radar+837 from the zoom mode during
        // Calc, but the first opening draw can precede that update. The map
        // builder reads the current mode while marker builders use this cached
        // byte (small atlas/quad for mode3, large for modes1/2). Match them for
        // this draw so the gameplay minimap's small icons cannot flash on entry.
        auto mode = memory.Read(GuestAddress::MotionAndMapMode),
             style = memory.Read(GuestAddress::MinimapMarkerStyle);
        if (!mode || !style || (*mode >> 24) < 1 || (*mode >> 24) > 3)
            return;
        precise_markers = (*mode >> 24) == 1;
        const U32 current = (*style & 0x00ffffffu) | ((*mode >> 24) == 3 ? 0u : 0x01000000u);
        if (current != *style) {
            marker_style_restore = *style;
            memory.Write(GuestAddress::MinimapMarkerStyle, current);
        }
    }

    template <class Memory>
    void AfterMap(Memory& memory) {
        precise_markers = false;
        marker_return = 0;
        RestoreMarkerStyle(memory);
        if (!std::exchange(armed, false) || !valid)
            return;
        using namespace NativeMinimap;
        std::vector<Entry> bottom, top, selected, retained;
        if (!NativeMinimap::Hook::Queue(memory, 6, bottom) ||
            !NativeMinimap::Hook::Queue(memory, 4, top))
            return;
        auto map0 = memory.Read(0x6890ec), map1 = memory.Read(0x6890f0),
             radar = memory.Read(GuestAddress::MinimapRadar);
        if (!map0 || !map1 || !radar)
            return;
        auto unmatched = before;
        for (auto e : bottom) {
            auto old = std::find_if(unmatched.begin(), unmatched.end(), [&](auto v) {
                return v.object == e.object && v.priority == e.priority;
            });
            if (old != unmatched.end()) {
                unmatched.erase(old);
                retained.push_back(e);
                continue;
            }
            if (e.object != *map0 && e.object != *map1 && e.object != *radar)
                return;
            selected.push_back(e);
        }
        if (!unmatched.empty() || selected.size() > 2 || top.size() + selected.size() > Capacity)
            return;
        std::vector<Write> writes;
        if (dungeon)
            for (auto e : selected) {
                for (unsigned q = 0; q < 8; ++q) {
                    std::vector<Entry> entries;
                    if (!NativeMinimap::Hook::Queue(memory, q, entries))
                        return;
                    unsigned count = 0;
                    for (auto v : entries)
                        count += v.object == e.object;
                    if (count != (q == 6 ? 1u : 0u))
                        return;
                }
                if (!NativeInventory::Pointer(e.object, 0x3a8))
                    return;
                auto n = memory.Read(e.object + 0x2c8), cap = memory.Read(e.object + 0x2c4),
                     pos = memory.Read(e.object + 0x2b8), size = memory.Read(e.object + 0x2c0);
                if (!n || !cap || !pos || !size || *n > *cap || *n > 4096 ||
                    !NativeInventory::Pointer(*pos, *n * 12) ||
                    !NativeInventory::Pointer(*size, *n * 12))
                    return;
                const auto p = frame[Map];
                for (U32 i = 0; i < *n; ++i)
                    for (auto [at, offset] :
                         std::array<std::pair<U32, float>, 4>{{{*pos + i * 12, p.x},
                                                               {*pos + i * 12 + 4, p.y},
                                                               {*size + i * 12, 0},
                                                               {*size + i * 12 + 4, 0}}}) {
                        auto bits = memory.Read(at);
                        if (!bits)
                            return;
                        float v = std::bit_cast<float>(*bits), result = v * p.scale + offset;
                        if (!std::isfinite(v) || !std::isfinite(result) ||
                            !helper.Stage(memory, writes, at, std::bit_cast<U32>(result)))
                            return;
                    }
                top.push_back(e);
            }
        std::stable_sort(top.begin(), top.end(),
                         [](auto a, auto b) { return a.priority < b.priority; });
        for (unsigned i = 0; i < top.size(); ++i)
            if (!memory.Read(NativeMinimap::Pointer(4, i)) || !memory.Read(Priority(4, i)))
                return;
        for (auto w : writes)
            memory.Write(w.address, w.after);
        for (auto [q, entries] : {std::pair{6u, &retained}, std::pair{4u, &top}}) {
            for (unsigned i = 0; i < entries->size(); ++i) {
                memory.Write(NativeMinimap::Pointer(q, i), (*entries)[i].object);
                memory.Write(Priority(q, i), (*entries)[i].priority);
            }
            memory.Write(NativeMinimap::Count(q), entries->size());
        }
    }
};
}
