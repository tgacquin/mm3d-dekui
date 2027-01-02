// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <initializer_list>
#include <utility>
#include <vector>
#include "mm3d/dialogue_scale.h"
#include "mm3d/gear_menu.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/hud_sampling.h"
#include "mm3d/native_menu_rate.h"
#include "mm3d/photo_capture.h"
#include "mm3d/ui_layout.h"
#include "mm3d/widescreen.h"

namespace MM3D::NativeInventory {

using U32 = std::uint32_t;
inline std::atomic<bool> enabled{true};
inline std::atomic<float> x{0.f}, y{32.f}, scale{.8f};
inline std::atomic<float> masks_x{0.f}, masks_y{0.f}, masks_scale{1.f};
inline std::atomic<bool> bar_enabled{true};
inline std::atomic<bool> bar_header_shadow{true};
inline std::atomic<float> bar_shadow_depth{4.f}, bar_shadow_opacity{.5f};
inline std::atomic<bool> shared_slide{true};
inline std::atomic<float> bar_x{0.f}, bar_y{20.f}, bar_scale{.65f}, bar_spacing{64.f};

struct ButtonPose {
    float x = 0.f, y = 0.f, scale = 1.f;
};

struct AtomicButtonPose {
    std::atomic<float> x{0.f}, y{0.f}, scale{1.f};
};

inline std::atomic<bool> buttons_enabled{true};
inline std::array<AtomicButtonPose, 3> buttons; // Back, Masks, Items
inline std::atomic<bool> background_enabled{true};
inline std::atomic<float> background_darkness{0.f};
inline AtomicButtonPose background_pose, bar_letter_pose, bar_item_pose;
inline std::atomic<float> inventory_background_y_offset{0.f};

// Give Item, Songs and Song of Time use the shared position directly.
inline float InventoryBackgroundY() {
    return background_pose.y.load() + inventory_background_y_offset.load();
}
inline std::atomic<float> shadow_width{1.f}, shadow_opacity{1.f};
inline std::atomic<unsigned> status{0}, routed_icons{0};

inline float BarSlideDistance() {
    // Include oversized or lowered content when moving the entire strip off the top edge.
    const float item_bottom = 32.f + bar_item_pose.y.load() + 32.f * bar_item_pose.scale.load();
    const float letter_extra =
        bar_letter_pose.y.load() + 16.f * std::max(0.f, bar_letter_pose.scale.load() - 1.f);
    const float bottom =
        bar_y.load() + bar_scale.load() * std::max({64.f, item_bottom, 64.f + letter_extra});
    return 64.f + std::max(0.f, bottom);
}

inline std::optional<float> HorizontalSlideDistance(bool masks) {
    const std::array<float, 6> p{x.load(),
                                 scale.load(),
                                 masks ? masks_x.load() : 0.f,
                                 masks ? masks_scale.load() : 1.f,
                                 background_pose.x.load(),
                                 background_pose.scale.load()};
    for (float v : p)
        if (!std::isfinite(v))
            return {};
    const float grid_right = p[0] + p[2] + 320 * std::max(p[1], .0001f) * std::max(p[3], .0001f);
    const float bg_right = background_enabled.load() ? p[4] + 400 * std::max(p[5], .0001f) : 0.f;
    return 64 + std::max({0.f, grid_right, bg_right});
}

// Restoration + HD HUD v110; instruction substitutions leave guest code unchanged.
constexpr std::array<U32, 4> PCs{0x59e3e8, 0x126814, 0x1262f0, 0x1262fc};
constexpr std::array<U32, 4> Words{0xe1a04000, 0xe1a04000, 0xe2842008, 0xe5860000};
constexpr U32 FirstSVC = 0xfffff0;
constexpr U32 OpeningCursorPC = 0x5c2640, OpeningCursorSVC = FirstSVC + 4;
constexpr U32 GearOpeningCursorPC = 0x5a69b4, GearOpeningCursorSVC = FirstSVC + 5;

inline U32 Instruction(U32 pc, U32 word) {
    if (pc == GearOpeningCursorPC && word == 0xe5c45196)
        return 0xef000000 | GearOpeningCursorSVC;
    if (pc == OpeningCursorPC && word == 0xea000005)
        return 0xef000000 | OpeningCursorSVC;
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (pc == PCs[i] && word == Words[i])
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory, U32 pc = 0) {
    if (pc == GearOpeningCursorPC) {
        // The selected slot has been positioned. +196 controls cursor submission.
        return memory.Read(0x5a699c) == 0xebfffa4du && memory.Read(pc) == 0xe5c45196u &&
               memory.Read(0x5a5f94) == 0xe5d40196u && memory.Read(0x5a5fa4) == 0xe5941130u;
    }
    if (pc == OpeningCursorPC) {
        // Shared opening stack frame, both callers, their instant-open frame
        // refresh calls, and the native enable-selection sequence we return to.
        return memory.Read(0x5c2504) == 0xe92d41f0u &&
               memory.Read(OpeningCursorPC) == 0xea000005u &&
               memory.Read(0x59e750) == 0xeb008f6bu && memory.Read(0x59e7a8) == 0xebfffea1u &&
               memory.Read(0x59f960) == 0xeb008ae7u && memory.Read(0x59f9bc) == 0xebfffe5au &&
               memory.Read(0x5c2650) == 0xe3a01001u && memory.Read(0x5c2654) == 0xe1a00004u &&
               memory.Read(0x5c2658) == 0xebff7bd4u && memory.Read(0x5c25d4) == 0xebff7bcau &&
               memory.Read(0x5a15b8) == 0x13821001u && memory.Read(0x5a15c0) == 0xe5c0101cu;
    }
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (memory.Read(PCs[i]) != std::optional<U32>(Words[i]))
            return false;
    return memory.Read(0x1262f8) == std::optional<U32>(0xeb003ab0) &&
           memory.Read(0x59e3f4) == std::optional<U32>(0xe59410c0);
}

template <class Memory, class Registers>
void ShowOpeningCursors(Memory& memory, Registers& regs) {
    // The animated path has positioned its cursor and initialized all slots.
    // Run the page's own equipped-frame refresh, then enable the selection
    // cursor using the same native call as the instant-open path.
    const auto caller = memory.Read(regs[13] + 20); // saved LR in the shared opener
    U32 refresh;
    if (caller == 0x59e754u)
        refresh = 0x59e234;
    else if (caller == 0x59f964u)
        refresh = 0x59f32c;
    else {
        regs[15] = 0x5c265c;
        return;
    } // original branch
    regs[0] = regs[4];
    regs[14] = 0x5c2650;
    regs[15] = refresh;
}

inline bool Pointer(U32 p, U32 bytes = 4) {
    return p >= 0x100000 && !(p & 3) && p < 0x40000000 && bytes <= 0x40000000 - p;
}

template <class Memory>
bool Named(Memory& memory, U32 widget, const char* name) {
    if (!Pointer(widget, PaneField::Size))
        return false;
    auto p = memory.Read(widget + PaneField::Name);
    return p && DialogueScale::Name(memory, *p, name);
}

template <class Memory, class F>
void VisibleChildren(Memory& memory, U32 node, F visit) {
    if (!Pointer(node, PaneField::Size) ||
        !(memory.Read(node + PaneField::Flags).value_or(0) & PaneField::Visible))
        return;
    const U32 list = memory.Read(node + PaneField::Children).value_or(0),
              count = memory.Read(node + PaneField::ChildCount).value_or(0);
    if (count > 256 || !Pointer(list, count * 4))
        return;
    for (unsigned i = 0; i < count; ++i) {
        const U32 child = memory.Read(list + 4 * i).value_or(0);
        if (Pointer(child, PaneField::Size) &&
            (memory.Read(child + PaneField::Flags).value_or(0) & PaneField::Visible))
            visit(child);
    }
}

template <class Memory>
U32 VisiblePath(Memory& memory, U32 node, std::initializer_list<const char*> path) {
    for (const char* name : path) {
        U32 found = 0;
        VisibleChildren(memory, node, [&](U32 child) {
            if (Named(memory, child, name))
                found = child;
        });
        if (!found)
            return 0;
        node = found;
    }
    return node;
}

template <class Memory>
bool LayoutNamed(Memory& memory, U32 layout, const char* name) {
    if (!Pointer(layout, 0x16c))
        return false;
    auto resource = memory.Read(layout + 4);
    if (!resource || !Pointer(*resource, 0x1c))
        return false;
    auto p = memory.Read(*resource + 0x18);
    return p && DialogueScale::Name(memory, *p, name);
}

// Visible textured panel bounds in top-screen layout units, after native animation.
struct PanelRect {
    float left{}, top{}, right{}, bottom{};

    bool Visible() const {
        return right > left && bottom > top;
    }

    PanelRect Intersect(const PanelRect& b) const {
        return {std::max(left, b.left), std::max(top, b.top), std::min(right, b.right),
                std::min(bottom, b.bottom)};
    }
};

struct PanelFace {
    PanelRect box;
    float scale{}, opacity{};
};

template <class Memory>
PanelFace ReadPanelFace(Memory& memory, U32 pane) {
    if (!Pointer(pane, PaneField::Size) ||
        !(memory.Read(pane + PaneField::Flags).value_or(0) & PaneField::Visible))
        return {};
    const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
    if (!Pointer(geo, RectField::Size) || (memory.Read(geo + 4).value_or(0) & 65535) != 6)
        return {};
    const auto read = [&](U32 at) {
        return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000u));
    };
    const float xx = read(pane + PaneField::XX), xy = read(pane + PaneField::XY),
                yx = read(pane + PaneField::YX), yy = read(pane + PaneField::YY);
    const bool straight = xy == 0 && yx == 0 && xx != 0 && yy != 0;
    const bool rotated = xx == 0 && yy == 0 && xy != 0 && yx != 0;
    const float w = read(geo + RectField::Width), h = read(geo + RectField::Height),
                alpha = read(pane + PaneField::Alpha);
    if (!(straight || rotated) || !(w > 0 && h > 0 && alpha > 0 && alpha <= 1))
        return {};
    const float x = read(geo + RectField::X), y = read(geo + RectField::Y);
    const float x0 = read(pane + PaneField::TranslateX) + xx * x + xy * y, x1 = x0 + xx * w + xy * h;
    const float y0 = read(pane + PaneField::TranslateY) + yx * x + yy * y, y1 = y0 + yx * w + yy * h;
    if (!std::isfinite(x0) || !std::isfinite(x1) || !std::isfinite(y0) || !std::isfinite(y1))
        return {};
    return {{std::min(x0, x1), std::min(y0, y1), std::max(x0, x1), std::max(y0, y1)},
            std::abs(straight ? yy : yx),
            alpha};
}

// Begin and End bracket one submitted layout. Stage records the old value
// with each edit. Nested layouts get separate frames, and End undoes writes
// in reverse order so repeated edits to one address restore the original.
struct Hook {
    U32 panel = 0, pass = ~0u, inventory_owner = 0;
    std::array<U32, 2> flying{};
    U32 gameplay_items_open = 0;
    bool slide_active = false;
    float slide_x = 0, bar_slide_y = 0, bar_native_x = 0;
    bool inventory_page = false;
    unsigned grid_columns = 0;
    U32 transition_header = 0;
    float header_native_y = 0;
    float slide_remaining = 0;
    std::optional<float> closing_prompt_opacity;
    unsigned background_draw = 0;
    unsigned brown_shadow_steps = 0;
    bool upper_background = false;
    U32 shadow_layout = 0, shadow_group = 0, shadow_pane = 0;
    unsigned shadow_draw = 0;
    float frame_shadow_width = 1, frame_shadow_opacity = 1;
    bool gear = false, gear_slide_active = false;
    float gear_slide_x = 0, gear_left_x = 0, gear_right_x = 0;
    U32 gear_page = 0;
    unsigned gear_cursor_part = GearMenu::Panel;
    unsigned gear_cursor_slot = 0;
    bool gear_horizontal = false;
    std::array<GearMenu::Pose, 4> gear_frame{};
    U32 background = 0, routed_background = 0;
    U32 background_pass = 0;
    std::array<PanelFace, 4> drawn_brown_tiles{};
    ButtonPose frame_background{}, bar_letters{}, bar_items{};
    std::array<U32, 24> icons{}; // Items: 20; Masks: 24
    std::array<U32, 2> cursors{};
    std::array<U32, 4> bar_icons{};
    bool bar_ready = false, frame_bar = false;
    bool frame_buttons = false;
    std::array<ButtonPose, 3> frame_button_poses{};
    float row_x = 0, row_y = 20, row_scale = .65f, row_spacing = 64;

    struct Affine {
        float xx, xy, yx, yy, tx, ty;
    };

    // ItemIconSet2.mfl item_set2_pos00..03: verified independent icon anchors.
    static constexpr std::array<std::array<float, 2>, 4> Anchors{
        {{292, 28}, {293, 95}, {283, 146}, {292, 211}}};

    Affine Slide(Affine pose, float native_x = 0) const {
        if (slide_active) {
            pose.tx += slide_x - pose.xx * native_x;
            pose.ty -= pose.yx * native_x;
        }
        return pose;
    }

    Affine GridTransform(float native_x = 0) const {
        return Slide({frame_scale, 0, 0, frame_scale, frame_x, frame_y}, native_x);
    }

    template <class Memory>
    float NativeShift(Memory& memory, U32 widget) const {
        if (!slide_active || slide_remaining == 0)
            return 0;
        auto world = memory.Read(widget + PaneField::TranslateX),
             local = memory.Read(widget + PaneField::LocalX);
        if (!world || !local)
            return 0;
        float dx = std::bit_cast<float>(*world) - std::bit_cast<float>(*local);
        return std::isfinite(dx) && std::abs(dx) <= 512.f ? dx : 0.f;
    }

    template <class Memory>
    void ReadTransition(Memory& memory) {
        slide_active = false;
        slide_remaining = 0;
        slide_x = bar_slide_y = bar_native_x = 0;
        closing_prompt_opacity.reset();
        if (gear || !enabled.load() ||
            !(LayoutNamed(memory, panel, "MenuItem") || LayoutNamed(memory, panel, "MenuMask")))
            return;
        const bool masks = LayoutNamed(memory, panel, "MenuMask");
        auto players = memory.Read(panel + 0x14c), count = memory.Read(panel + 0x150);
        if (!players || !count || *count > 64 || !Pointer(*players, *count * 4))
            return;
        for (unsigned i = 0; i < *count; ++i) {
            auto player = memory.Read(*players + i * 4);
            if (!player || !Pointer(*player, 0x18))
                continue;
            auto name = memory.Read(*player + 4), anim = memory.Read(*player + 0xc),
                 frame = memory.Read(*player + 0x10);
            if (!name || !DialogueScale::Name(memory, *name, "leftPaneTransition") || !anim ||
                !Pointer(*anim, 0x18) || !frame)
                continue;
            auto anim_name = memory.Read(*anim + 8);
            if (!anim_name)
                return;
            const bool opening = DialogueScale::Name(
                memory, *anim_name, masks ? "in_menu_mask_anim" : "in_menu_item_anim");
            if (!opening &&
                !DialogueScale::Name(memory, *anim_name,
                                     masks ? "out_menu_mask_anim" : "out_menu_item_anim"))
                return;
            const float f = std::bit_cast<float>(*frame);
            if (!std::isfinite(f) || f < 0 || f > 6.f)
                return;
            // Capture: movement occupies frames0..4; native state holds through6.
            const float progress = std::clamp(f / 4.f, 0.f, 1.f);
            if (!opening)
                closing_prompt_opacity = 1.f - progress;
            if (!shared_slide.load() || !bar_enabled.load() || !bar_ready)
                return;
            const float remaining = opening ? 1.f - progress : progress;
            const std::array<float, 8> poses{x.load(),
                                             scale.load(),
                                             bar_x.load(),
                                             bar_scale.load(),
                                             bar_spacing.load(),
                                             background_pose.x.load(),
                                             background_pose.scale.load(),
                                             bar_y.load()};
            for (float v : poses)
                if (!std::isfinite(v))
                    return;
            // Conservative bounds plus margin clear the top viewport at all GUI poses.
            const auto distance = HorizontalSlideDistance(masks);
            if (!distance)
                return;
            auto widgets = memory.Read(panel + 0x154), n = memory.Read(panel + 0x158);
            if (!widgets || !n || *n > 256 || !Pointer(*widgets, *n * 4))
                return;
            for (unsigned j = 0; j < *n; ++j) {
                auto node = memory.Read(*widgets + j * 4);
                if (!node || !Named(memory, *node, "right_item_set_l"))
                    continue;
                auto world_x = memory.Read(*node + PaneField::TranslateX),
                     local_x = memory.Read(*node + PaneField::LocalX);
                if (!world_x || !local_x)
                    return;
                const float native_offset =
                    std::bit_cast<float>(*world_x) - std::bit_cast<float>(*local_x);
                if (!std::isfinite(native_offset) || native_offset < -.01f ||
                    native_offset > 80.01f)
                    return;
                slide_remaining = remaining;
                bar_native_x = native_offset;
                slide_x = -*distance * remaining;
                bar_slide_y = -BarSlideDistance() * remaining;
                slide_active = true;
                if (opening && !masks && gameplay_items_open &&
                    inventory_owner == gameplay_items_open && remaining > 0) {
                    const U32 group = VisiblePath(memory, panel + 8, {"all", "item_panel_g"});
                    const auto first_panel =
                        ReadPanelFace(memory, VisiblePath(memory, group, {"item_panel_pane00"}));
                    const auto second_panel =
                        ReadPanelFace(memory, VisiblePath(memory, group, {"item_panel_pane01"}));
                    if (first_panel.box.Visible() && second_panel.box.Visible()) {
                        // Start the grid at the viewport edge. Its backing and shadow
                        // use this same displacement until the whole panel settles.
                        const float right = poses[0] + std::max(poses[1], .0001f) *
                                                           (std::max(first_panel.box.right,
                                                                     second_panel.box.right) -
                                                            NativeShift(memory, group));
                        const float margin =
                            Widescreen::Active() ? (240.f * Widescreen::Aspect - 400.f) * .5f : 0.f;
                        slide_x += std::clamp(*distance - right - margin, 0.f, -slide_x);
                    }
                }
                return;
            }
            return;
        }
    }

    Affine ButtonTransform(unsigned index) const {
        // Native MenuItem anchors, including each button's backing artwork.
        constexpr std::array<std::array<float, 2>, 3> anchors{{{0, 202}, {64, 206}, {154, 204}}};
        const auto& p = frame_button_poses[index];
        return {p.scale,
                0,
                0,
                p.scale,
                p.x + anchors[index][0] * (1 - p.scale),
                p.y + anchors[index][1] * (1 - p.scale)};
    }

    Affine BarTransform(int slot = -1) const {
        Affine pose = slot < 0
                          ? Affine{0,          row_scale * (64 + 3 * row_spacing) / 240,
                                   -row_scale, 0,
                                   row_x,      row_y + 320 * row_scale}
                          : Affine{row_scale,
                                   0,
                                   0,
                                   row_scale,
                                   row_x + row_scale * (32 + slot * row_spacing - Anchors[slot][0]),
                                   row_y + row_scale * (32 - Anchors[slot][1])};
        if (slide_active) {
            pose.tx -= pose.xx * bar_native_x;
            pose.ty += bar_slide_y - pose.yx * bar_native_x;
        }
        return pose;
    }

    Affine BarItemTransform(int slot) const {
        auto pose = BarTransform(slot);
        const float extra = row_scale * (1.f - bar_items.scale);
        pose.tx += row_scale * bar_items.x + extra * (Anchors[slot][0] + bar_native_x);
        pose.ty += row_scale * bar_items.y + extra * Anchors[slot][1];
        pose.xx = pose.yy = row_scale * bar_items.scale;
        return pose;
    }

    std::vector<U32> routed;
    float frame_x = 0, frame_y = 0, frame_scale = 1;

    struct Write {
        U32 address, before, after;
    };

    std::vector<std::vector<Write>> frames;

    template <class Memory>
    void Capture(Memory& memory, U32 page) {
        closing_prompt_opacity.reset();
        gear = false;
        gear_slide_active = false;
        gear_slide_x = 0;
        inventory_page = false;
        gear_page = 0;
        inventory_owner = 0;
        flying.fill(0);
        slide_active = false;
        slide_remaining = 0;
        slide_x = bar_slide_y = bar_native_x = 0;
        panel = 0;
        background = 0;
        grid_columns = 0;
        icons.fill(0);
        cursors.fill(0);
        bar_icons.fill(0);
        bar_ready = false;
        if (!Pointer(page, 0x130))
            return;
        auto layout = memory.Read(page + 0xc0);
        if (!layout)
            return;
        const bool masks = LayoutNamed(memory, *layout, "MenuMask");
        if (!masks && !LayoutNamed(memory, *layout, "MenuItem"))
            return;
        const unsigned columns = masks ? 6 : 5;
        std::array<U32, 24> found{};
        for (unsigned i = 0; i < 4 * columns; ++i) {
            auto icon = memory.Read(page + 0xd0 + i * 4);
            if (!icon || !LayoutNamed(memory, *icon, "ItemIconButton"))
                return;
            found[i] = *icon;
        }
        panel = *layout;
        inventory_page = true;
        icons = found;
        inventory_owner = page;
        grid_columns = columns;
        auto bg = memory.Read(page + 4);
        if (bg && LayoutNamed(memory, *bg, "CommonBottomBg"))
            background = *bg;
        // The shared item-collection base owns primary/replacement cursors at +8/+c.
        // They are independent layouts, submitted at priorities 6 and 5.
        for (unsigned i = 0; i < cursors.size(); ++i) {
            auto cursor = memory.Read(page + 8 + i * 4);
            if (cursor && LayoutNamed(memory, *cursor, "CursorItemCollect"))
                cursors[i] = *cursor;
        }
        bar_ready = true;
        for (unsigned i = 0; i < bar_icons.size(); ++i) {
            auto icon = memory.Read(page + 0x2c + i * 4);
            if (!icon || !LayoutNamed(memory, *icon, "ItemIconButton")) {
                bar_ready = false;
                break;
            }
            bar_icons[i] = *icon;
        }
    }

    template <class Memory>
    void CaptureGear(Memory& memory, U32 page) {
        Capture(memory, 0);
        if (!Pointer(page, 0x198))
            return;
        auto layout = memory.Read(page + 0x14), cursor = memory.Read(page + 0x130),
             bg = memory.Read(page + 0x18);
        if (!layout || !LayoutNamed(memory, *layout, "MenuCollect") || !cursor ||
            !LayoutNamed(memory, *cursor, "CursorItemCollect"))
            return;
        gear = true;
        gear_page = page;
        panel = *layout;
        cursors[0] = *cursor;
        if (bg && LayoutNamed(memory, *bg, "CommonBottomBg"))
            background = *bg;
    }

    template <class Memory>
    void ReadGearTransition(Memory& memory) {
        gear_slide_active = false;
        gear_slide_x = gear_left_x = gear_right_x = 0;
        if (!gear)
            return;
        closing_prompt_opacity.reset();
        if (!GearMenu::enabled.load() || !LayoutNamed(memory, panel, "MenuCollect"))
            return;
        auto players = memory.Read(panel + 0x14c), count = memory.Read(panel + 0x150);
        if (!players || !count || *count > 64 || !Pointer(*players, *count * 4))
            return;
        std::optional<bool> opening;
        for (unsigned i = 0; i < *count; ++i) {
            auto player = memory.Read(*players + i * 4);
            if (!player || !Pointer(*player, 0x18))
                continue;
            auto anim = memory.Read(*player + 0xc);
            if (!anim || !Pointer(*anim, 0x18))
                continue;
            auto name = memory.Read(*anim + 8);
            if (!name)
                continue;
            const bool in = DialogueScale::Name(memory, *name, "in_menu_collect_anim");
            if (!in && !DialogueScale::Name(memory, *name, "out_menu_collect_anim"))
                continue;
            if (opening && *opening != in)
                return;
            opening = in;
        }
        if (!opening)
            return;
        auto list = memory.Read(panel + 0x154), n = memory.Read(panel + 0x158);
        if (!list || !n || *n > 256 || !Pointer(*list, *n * 4))
            return;
        unsigned found = 0;
        for (unsigned i = 0; i < *n; ++i) {
            auto node = memory.Read(*list + i * 4);
            if (!node)
                continue;
            const bool left = Named(memory, *node, "left_base_g"),
                       right = Named(memory, *node, "right_base_g");
            if (!left && !right)
                continue;
            auto world = memory.Read(*node + PaneField::TranslateX),
                 local = memory.Read(*node + PaneField::LocalX);
            if (!world || !local)
                return;
            const float dx = std::bit_cast<float>(*world) - std::bit_cast<float>(*local);
            if (!std::isfinite(dx) ||
                (left ? (dx < -264.01f || dx > .01f) : (dx < -.01f || dx > 64.01f)))
                return;
            if (left) {
                gear_left_x = dx;
                found |= 1;
            } else {
                gear_right_x = dx;
                found |= 2;
            }
        }
        if (found != 3)
            return;
        const float remaining = std::clamp(-gear_left_x / 264.f, 0.f, 1.f);
        if (!*opening)
            closing_prompt_opacity = 1.f - remaining;
        float edge = 0;
        for (unsigned part : {unsigned(GearMenu::Panel), unsigned(GearMenu::Right),
                              unsigned(GearMenu::Background)}) {
            auto p = GearMenu::Get(part);
            if (part == GearMenu::Background) {
                p.x = background_pose.x.load();
                p.y = InventoryBackgroundY();
                p.scale = background_pose.scale.load();
            }
            float l = p.x, r = p.x + 264 * p.scale, top = p.y, bottom = p.y + 240 * p.scale;
            if (part == GearMenu::Background) {
                top -= 240 * p.scale;
                r = p.x + (320 + 16 * shadow_width.load()) * p.scale;
            }
            if (part == GearMenu::Right) {
                l += 260;
                r = l + (GearMenu::horizontal.load() ? 200 : 58) * p.scale;
                bottom = p.y + (GearMenu::horizontal.load() ? 56 : 200) * p.scale;
            }
            if (!std::isfinite(l) || !std::isfinite(r) || !std::isfinite(top) ||
                !std::isfinite(bottom))
                return;
            if (l < 427 && r > 0 && top < 240 && bottom > 0)
                edge = std::max(edge, r);
        }
        const auto reference = HorizontalSlideDistance(true);
        if (!reference)
            return;
        // Gear first submits its opening at progress 1/4. Keep that real pose
        // fully hidden so the next frame can interpolate from it. The remaining
        // three 30 Hz intervals then cover the same pixels per second as Masks'
        // four animation units (eight 60 Hz submissions). Closing already uses
        // three 30 Hz intervals. Preserve clearance for larger custom Gear poses.
        const float distance = std::max(32 + edge, *reference * .75f);
        const float travel = *opening ? std::min(1.f, remaining / .75f) : remaining;
        gear_slide_x = -distance * travel;
        gear_slide_active = true;
    }

    Affine GearSlide(Affine pose, unsigned part) const {
        if (gear_slide_active && (part == GearMenu::Panel || part == GearMenu::Right)) {
            const float native = part == GearMenu::Panel ? gear_left_x : gear_right_x;
            pose.tx += gear_slide_x - pose.xx * native;
            pose.ty -= pose.yx * native;
        }
        return pose;
    }

    Affine GearTransform(unsigned part, int slot = -1) const {
        const auto& p = gear_frame[part];
        if (part == GearMenu::Right && gear_horizontal) {
            // MenuCollect: background (262,0,56,200), icons at (290,29+47*i).
            if (slot < 0)
                return GearSlide({0, p.scale, -p.scale, 0, 260.f + p.x, p.y + 318.f * p.scale},
                                 part);
            const float cy = 29.f + 47.f * slot;
            return GearSlide({p.scale, 0, 0, p.scale, 260.f + p.x + p.scale * (cy - 290.f),
                              p.y + p.scale * (28.f - cy)},
                             part);
        }

        // Keep the right strip anchored at its native left edge (x=260).
        const float anchor = part == GearMenu::Right ? 260.f : 0.f;
        return GearSlide({p.scale, 0, 0, p.scale, p.x + anchor * (1 - p.scale), p.y}, part);
    }

    template <class Memory>
    bool SamePosition(Memory& memory, U32 a, U32 b) {
        for (U32 offset : {0x44u, 0x48u, 0x4cu}) {
            auto av = memory.Read(a + offset), bv = memory.Read(b + offset);
            if (!av || !bv)
                return false;
            const float af = std::bit_cast<float>(*av), bf = std::bit_cast<float>(*bv);
            if (!std::isfinite(af) || !std::isfinite(bf) || std::abs(af - bf) > .001f)
                return false;
        }
        return true;
    }

    template <class Memory>
    int BarSlot(Memory& memory, U32 layout) {
        if (!frame_bar || !layout)
            return -1;
        if (auto slot = OpeningSelection(memory, layout))
            return *slot >= 24 ? int(*slot) - 24 : -1;
        const bool cursor = std::find(cursors.begin(), cursors.end(), layout) != cursors.end();
        for (unsigned i = 0; i < bar_icons.size(); ++i)
            if (layout == bar_icons[i] || (cursor && SamePosition(memory, layout, bar_icons[i])))
                return i;
        return -1;
    }

    template <class Memory>
    std::optional<unsigned> SelectionSlot(Memory& memory) const {
        if (!grid_columns)
            return {};
        const U32 pos = memory.Read(inventory_owner + 0x18).value_or(~0u);
        const unsigned col = pos & 255, row = (pos >> 8) & 255;
        if (row >= 4 || col > grid_columns)
            return {};
        return col == grid_columns ? 24 + row : row * grid_columns + col;
    }

    template <class Memory>
    std::optional<unsigned> OpeningSelection(Memory& memory, U32 layout) const {
        if (!inventory_owner || layout != cursors[0] ||
            memory.Read(inventory_owner + 0x9c).value_or(0) >> 24 != 1)
            return {};
        // During the entrance buttons are attached to the sliding panel and
        // their local origins can differ from the standalone cursor's position.
        return SelectionSlot(memory);
    }

    template <class Memory>
    bool GridCursor(Memory& memory, U32 layout) {
        if (!layout || std::find(cursors.begin(), cursors.end(), layout) == cursors.end())
            return false;
        if (gear)
            return true;
        if (auto slot = OpeningSelection(memory, layout))
            return *slot < 24;
        // Native cursor setters copy the selected slot's position into root.pos.
        // Compare unmodified poses so sidebar/button focus stays on the bottom.
        for (U32 icon : icons) {
            if (!icon)
                continue;
            bool same = true;
            for (U32 offset : {0x44u, 0x48u, 0x4cu}) {
                auto a = memory.Read(layout + offset), b = memory.Read(icon + offset);
                if (!a || !b) {
                    same = false;
                    break;
                }
                const float av = std::bit_cast<float>(*a), bv = std::bit_cast<float>(*b);
                if (!std::isfinite(av) || !std::isfinite(bv) || std::abs(av - bv) > .001f) {
                    same = false;
                    break;
                }
            }
            if (same)
                return true;
        }
        return false;
    }

    using Buckets = std::array<std::vector<U32>, DrawQueue::Priorities>;

    template <class Memory>
    bool ReadQueue(Memory& memory, U32 queue, Buckets& result) {
        if (!Pointer(queue, DrawQueue::Size))
            return false;
        U32 total = 0;
        for (unsigned p = 0; p < DrawQueue::Priorities; ++p) {
            auto count = memory.Read(DrawQueue::Count(queue, p));
            if (!count || *count > DrawQueue::CapacityPerPriority)
                return false;
            for (unsigned i = 0; i < *count; ++i) {
                auto entry = memory.Read(DrawQueue::Entry(queue, p, i));
                if (!entry || !Pointer(*entry, PaneField::Size))
                    return false;
                result[p].push_back(*entry);
            }
            total += *count;
        }
        return memory.Read(queue + DrawQueue::Total) == std::optional<U32>(total);
    }

    template <class Memory>
    void ReadHeaderTransition(Memory& memory, U32 manager) {
        transition_header = 0;
        header_native_y = 0;
        const bool track_shadow = bar_header_shadow &&
                                  (gear ? GearMenu::enabled && GearMenu::horizontal
                                        : inventory_page && bar_ready && bar_enabled);
        if ((!slide_active && !track_shadow) || !Pointer(manager, 0x24))
            return;
        for (unsigned screen = 0; screen < 4; ++screen) {
            auto queue = memory.Read(manager + 8 + screen * 4);
            Buckets entries;
            if (!queue || !ReadQueue(memory, *queue, entries))
                continue;
            for (const auto& bucket : entries)
                for (U32 layout : bucket) {
                    if (!LayoutNamed(memory, layout, "SubMenuTitle"))
                        continue;
                    auto widgets = memory.Read(layout + 0x154), count = memory.Read(layout + 0x158);
                    if (!widgets || !count || *count > 256 || !Pointer(*widgets, *count * 4))
                        continue;
                    for (unsigned i = 0; i < *count; ++i) {
                        auto node = memory.Read(*widgets + i * 4);
                        if (!node || !Named(memory, *node, "menu_title_base"))
                            continue;
                        auto world = memory.Read(*node + PaneField::TranslateY),
                             local = memory.Read(*node + PaneField::LocalY);
                        if (!world || !local)
                            continue;
                        const float dy =
                            std::bit_cast<float>(*world) - std::bit_cast<float>(*local);
                        if (!std::isfinite(dy) || dy > 0.01f || dy < -40.01f)
                            continue;
                        transition_header = layout;
                        if (!slide_active)
                            return;
                        header_native_y = dy;
                        const float remaining = std::clamp(-dy / 40.f, 0.f, 1.f);
                        bar_slide_y = -BarSlideDistance() * remaining;
                        return;
                    }
                }
        }
    }

    template <class Memory>
    bool CurrentPanel(Memory& memory) const {
        // Menu allocations can be reused after closing a page. Queue membership
        // alone does not prove that the captured address still owns our layout.
        return gear ? LayoutNamed(memory, panel, "MenuCollect")
                    : inventory_page && (LayoutNamed(memory, panel, "MenuItem") ||
                                         LayoutNamed(memory, panel, "MenuMask"));
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen) {
        pass = screen;
        if (screen == 4 || screen == 5) {
            ReadTransition(memory);
            ReadGearTransition(memory);
            ReadHeaderTransition(memory, manager);
        }
        if (screen == 4) {
            BackgroundPass(memory, manager);
            return;
        }
        if (screen != 5)
            return;
        routed.clear();
        routed_icons.store(0);
        status.store(1);
        if (!(gear ? GearMenu::enabled.load() : enabled.load()) || !CurrentPanel(memory) ||
            !Pointer(manager, 0x24))
            return;
        if (gear) {
            gear_horizontal = GearMenu::horizontal.load();
            for (unsigned i = 0; i < gear_frame.size(); ++i) {
                auto p = GearMenu::Get(i);
                if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale))
                    return;
                p.scale = std::max(p.scale, .0001f);
                gear_frame[i] = p;
            }
            auto state = memory.Read(gear_page + 0x194);
            if (!state)
                return;
            gear_cursor_slot = (*state >> 8) & 255;
            gear_cursor_part = gear_cursor_slot < 4 ? GearMenu::Right : GearMenu::Panel;
        }
        frame_buttons = buttons_enabled.load();
        for (unsigned i = 0; i < buttons.size(); ++i) {
            auto& p = frame_button_poses[i];
            p = {buttons[i].x.load(), buttons[i].y.load(), buttons[i].scale.load()};
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale))
                return;
            p.scale = std::max(p.scale, .0001f);
        }
        frame_bar = bar_enabled.load() && bar_ready;
        bar_letters = {bar_letter_pose.x.load(), bar_letter_pose.y.load(),
                       bar_letter_pose.scale.load()};
        bar_items = {bar_item_pose.x.load(), bar_item_pose.y.load(), bar_item_pose.scale.load()};
        row_x = bar_x.load();
        row_y = bar_y.load();
        row_scale = bar_scale.load();
        row_spacing = bar_spacing.load();
        if (!std::isfinite(row_x) || !std::isfinite(row_y) || !std::isfinite(row_scale) ||
            !std::isfinite(row_spacing))
            return;
        row_scale = std::max(row_scale, .0001f);
        auto bottom = memory.Read(manager + 8 + 5 * 4), top = memory.Read(manager + 8 + 3 * 4);
        Buckets from, to;
        status.store(3);
        if (!bottom || !top || *bottom == *top || !ReadQueue(memory, *bottom, from) ||
            !ReadQueue(memory, *top, to))
            return;
        const auto has = [&](const Buckets& q, U32 value) {
            unsigned count = 0;
            for (const auto& bucket : q)
                count += std::count(bucket.begin(), bucket.end(), value);
            return count;
        };
        if (has(from, panel) == 0) {
            status.store(1);
            return;
        }
        if (has(from, panel) != 1 || has(to, panel) != 0)
            return;
        flying.fill(0);
        if (!gear && frame_bar && inventory_owner &&
            (LayoutNamed(memory, panel, "MenuItem") || LayoutNamed(memory, panel, "MenuMask"))) {
            for (unsigned i = 0; i < 2; ++i) {
                auto moving = memory.Read(inventory_owner + 0xb4 + 4 * i);
                if (!moving || !*moving)
                    continue;
                bool owned = false;
                // Button assignment (patched 0x5c116c) copies the selected item
                // into the standalone ItemIcon at +6c, then stores it in +b4.
                // Stylus swaps instead animate the existing button layouts.
                if (memory.Read(inventory_owner + 0x6c) == moving &&
                    LayoutNamed(memory, *moving, "ItemIcon"))
                    owned = true;
                for (auto icon : icons)
                    if (icon && (*moving == icon || memory.Read(icon + 0x1c0) == moving))
                        owned = true;
                for (auto icon : bar_icons)
                    if (icon && (*moving == icon || memory.Read(icon + 0x1c0) == moving))
                        owned = true;
                if (owned && Pointer(*moving, 0x16c))
                    flying[i] = *moving;
            }
        }
        std::vector<U32> selected;
        for (unsigned p = 0; p < 16; ++p) {
            std::vector<U32> retained;
            for (U32 entry : from[p]) {
                const bool flight =
                    entry && std::find(flying.begin(), flying.end(), entry) != flying.end();
                const bool grid = entry == panel;
                const bool icon = std::find(icons.begin(), icons.end(), entry) != icons.end();
                const bool cursor = GridCursor(memory, entry);
                const bool bar = BarSlot(memory, entry) >= 0;
                if (grid || icon || cursor || bar || flight) {
                    if (flight) {
                        bool later = false;
                        for (unsigned q = p + 1; q < 16; ++q)
                            later |=
                                std::find(from[q].begin(), from[q].end(), entry) != from[q].end();
                        if (later)
                            continue; // retain the native priority7 flying draw
                    }
                    const bool already =
                        std::find(selected.begin(), selected.end(), entry) != selected.end();
                    if (already && flight)
                        continue;
                    if (has(to, entry) || already)
                        return;
                    selected.push_back(entry);
                    to[p].push_back(entry);
                }

                // Keep the panel's other branches on the bottom screen.
                if (!icon && !cursor && !bar && !flight)
                    retained.push_back(entry);
            }
            from[p] = std::move(retained);
            if (to[p].size() > 32)
                return;
        }
        const float sx = x.load(), sy = y.load(), ss = scale.load();
        if (!std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(ss))
            return;
        frame_x = sx;
        frame_y = sy;
        frame_scale = std::max(ss, .0001f);
        if (LayoutNamed(memory, panel, "MenuMask")) {
            const float mx = masks_x.load(), my = masks_y.load(), ms = masks_scale.load();
            if (!std::isfinite(mx) || !std::isfinite(my) || !std::isfinite(ms))
                return;
            frame_x += mx;
            frame_y += my;
            frame_scale *= std::max(ms, .0001f);
        }

        // Confirm the complete render trees before moving anything off the bottom.
        for (U32 layout : selected) {
            std::vector<Write> preview;
            if (!Prepare(memory, layout, 3, preview)) {
                status.store(4);
                return;
            }
        }

        // Validate every destination before changing either queue.
        for (auto [address, queue] : {std::pair{*bottom, &from}, std::pair{*top, &to}})
            for (unsigned p = 0; p < 16; ++p)
                for (unsigned i = 0; i < (*queue)[p].size(); ++i)
                    if (!memory.Read(DrawQueue::Entry(address, p, i)))
                        return;
        for (auto [address, queue] : {std::pair{*bottom, &from}, std::pair{*top, &to}}) {
            U32 total = 0;
            for (unsigned p = 0; p < 16; ++p) {
                const auto& bucket = (*queue)[p];
                for (unsigned i = 0; i < bucket.size(); ++i)
                    memory.Write(DrawQueue::Entry(address, p, i), bucket[i]);
                memory.Write(DrawQueue::Count(address, p), static_cast<U32>(bucket.size()));
                total += bucket.size();
            }
            memory.Write(address + DrawQueue::Total, total);
        }
        routed = std::move(selected);
        routed_icons.store(std::count_if(routed.begin(), routed.end(), [&](U32 entry) {
            return std::find(icons.begin(), icons.end(), entry) != icons.end();
        }));
        status.store(2);
    }

    // Gear has no ItemIconSet2, but its shadow texture is in the same live
    // Main.Play resource14 atlas. Recreate shadow_pane01 without another page.
    // Shared UI resource 14 contains a horizontal alpha ramp on its bottom row.
    template <class Memory>
    static U32 ShadowRampTexture(Memory& memory) {
        if (memory.Read(0x13ace8) != 0x7cdc9c)
            return 0;
        auto groups = memory.Read(0x7cdc9c + 0x28), entries = memory.Read(0x7cdc9c + 0x2c);
        if (!groups || !entries || !Pointer(*groups) || !Pointer(*entries))
            return 0;
        auto range = memory.Read(*groups);
        if (!range || (*range & 65535) <= 14)
            return 0;
        const U32 index = (*range >> 16) + 14;
        if (index > 4096)
            return 0;
        auto record = memory.Read(*entries + index * 4);
        return record && Pointer(*record, 0x60) && memory.Read(*record + 4) == (14u << 16)
                   ? *record + 0xc
                   : 0;
    }

    template <class Memory>
    bool PrepareGearShadow(Memory& memory, U32 layout, unsigned draw, std::vector<Write>& writes) {
        const U32 texture = ShadowRampTexture(memory);
        if (draw > 1 || !texture)
            return false;
        std::vector<Write> probe;
        std::vector<U32> nodes;
        if (!Transform(memory, layout + 8, probe, nodes, {1, 0, 0, 1, 0, 0}))
            return false;
        U32 left = 0, right = 0;
        for (auto n : nodes) {
            if (Named(memory, n, "common_bottom_bg_pane0"))
                left = n;
            if (Named(memory, n, "common_bottom_bg_pane1"))
                right = n;
        }
        if (!left || !right)
            return false;
        auto flags = memory.Read(left + PaneField::Flags),
             geo = memory.Read(right + PaneField::Geometry),
             alpha = memory.Read(right + PaneField::Alpha);
        if (!flags || !geo || !Pointer(*geo, RectField::Size) || !alpha)
            return false;
        auto kind = memory.Read(*geo + 4);
        if (!kind || (*kind & 65535) != 6)
            return false;
        const float a = std::bit_cast<float>(*alpha);
        if (!std::isfinite(a) || a < 0 || a > 1)
            return false;
        const auto f = [&](U32 at, float v) {
            return Stage(memory, writes, at, std::bit_cast<U32>(v));
        };
        const auto b = frame_background;
        const float w = b.scale * frame_shadow_width;
        if (!Stage(memory, writes, left + PaneField::Flags, *flags & ~PaneField::Visible))
            return false;
        // Exact native shadow rectangle/UV, mirrored beyond the brown edge.
        for (unsigned i = 0; i < 8; ++i)
            if (!f(right + PaneField::XX + 4 * i, i == 0 ? -w : i == 5 ? b.scale : 0))
                return false;
        if (!f(right + PaneField::TranslateX, b.x + 320 * b.scale + 256 * w) ||
            !f(right + PaneField::TranslateY, b.y - (draw ? 240 * b.scale : 0)))
            return false;
        if (!Stage(memory, writes, *geo + 0x10, texture) ||
            !Stage(memory, writes, *geo + 0xc, 0x10101))
            return false;
        constexpr std::array<float, 9> geometry{240, 0, 0, 16, 240, .0625f, .96875f, -.0625f, 0};
        for (unsigned i = 0; i < geometry.size(); ++i)
            if (!f(*geo + RectField::X + i * 4, geometry[i]))
                return false;
        if (!Stage(memory, writes, *geo + 0x38, 0))
            return false;
        for (unsigned i = 0; i < 16; ++i)
            if (!f(*geo + 0x3c + i * 4, 1))
                return false;
        for (unsigned i = 0; i < 3; ++i)
            if (!f(right + PaneField::Red + i * 4, frame_shadow_opacity))
                return false;
        return f(right + PaneField::Alpha, a * frame_shadow_opacity);
    }

    // Background-only pages lack ItemIconSet2. Feather a black-tinted native
    // background pane in narrow bands; no dependency on another page's lifetime.
    template <class Memory>
    bool PrepareBrownShadow(Memory& memory, U32 layout, unsigned draw, std::vector<Write>& writes) {
        if (gear && brown_shadow_steps == 2)
            return PrepareGearShadow(memory, layout, draw, writes);
        auto list = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
             count = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!list || count != std::optional<U32>(1))
            return false;
        auto all = memory.Read(*list);
        if (!all || !Named(memory, *all, "all"))
            return false;
        list = memory.Read(*all + PaneField::Children);
        count = memory.Read(*all + PaneField::ChildCount);
        if (!list || count != std::optional<U32>(2) || !Pointer(*list, 8))
            return false;
        U32 left = 0, right = 0;
        for (unsigned i = 0; i < 2; ++i) {
            auto node = memory.Read(*list + 4 * i);
            if (!node)
                return false;
            if (Named(memory, *node, "common_bottom_bg_pane0"))
                left = *node;
            if (Named(memory, *node, "common_bottom_bg_pane1"))
                right = *node;
        }
        if (!left || !right)
            return false;
        auto flags = memory.Read(left + PaneField::Flags),
             alpha = memory.Read(right + PaneField::Alpha);
        if (!flags || !alpha)
            return false;
        const float a = std::bit_cast<float>(*alpha);
        if (!std::isfinite(a) || a < 0 || a > 1)
            return false;
        const unsigned band = draw / 2;
        const bool upper = draw % 2;
        const float t = (band + .5f) / 12.f;
        const auto& b = frame_background;
        const float width = 16 * b.scale * frame_shadow_width / 12.f;
        std::vector<U32> seen;
        if (!Stage(memory, writes, left + PaneField::Flags, *flags & ~PaneField::Visible) ||
            !Transform(memory, right, writes, seen,
                       {width / 160, 0, 0, b.scale, b.x + 320 * b.scale + band * width - width,
                        b.y - (upper ? 240 * b.scale : 0)}))
            return false;
        for (U32 offset : {PaneField::Red, PaneField::Green, PaneField::Blue})
            if (!Stage(memory, writes, right + offset, 0))
                return false;
        return Stage(memory, writes, right + PaneField::Alpha,
                     std::bit_cast<U32>(a * frame_shadow_opacity * .5f * (1 - t) * (1 - t)));
    }

    template <class Memory>
    void ConfigureBrownShadow(Memory& memory, U32 layout, unsigned available, float width,
                              float opacity) {
        brown_shadow_steps = 0;
        frame_shadow_width = width;
        frame_shadow_opacity = opacity;
        if (available < 2 || !std::isfinite(frame_shadow_width) || frame_shadow_width <= 0 ||
            !std::isfinite(frame_shadow_opacity) || frame_shadow_opacity <= 0 ||
            frame_shadow_opacity > 1)
            return;
        std::vector<Write> preview;
        if (gear && PrepareGearShadow(memory, layout, 0, preview)) {
            brown_shadow_steps = 2;
            return;
        }
        preview.clear();
        if (available >= 24 && PrepareBrownShadow(memory, layout, 0, preview))
            brown_shadow_steps = 24;
    }

    template <class Memory>
    bool PrepareShadow(Memory& memory, bool upper, std::vector<Write>& writes) {
        auto count = memory.Read(shadow_group + PaneField::ChildCount),
             list = memory.Read(shadow_group + PaneField::Children);
        if (!count || !list || *count > 64 || !Pointer(*list, *count * 4))
            return false;
        bool found = false;
        for (unsigned i = 0; i < *count; ++i) {
            auto child = memory.Read(*list + 4 * i);
            if (!child)
                return false;
            auto flags = memory.Read(*child + PaneField::Flags);
            if (!flags)
                return false;
            if (*child == shadow_pane)
                found = true;
            else if (!Stage(memory, writes, *child + PaneField::Flags, *flags & ~PaneField::Visible))
                return false;
        }
        if (!found)
            return false;
        auto wx = memory.Read(shadow_pane + PaneField::TranslateX),
             wy = memory.Read(shadow_pane + PaneField::TranslateY);
        if (!wx || !wy)
            return false;
        const auto& b = frame_background;
        const float width = b.scale * frame_shadow_width;
        // Native shadow spans X240..256, dark at256. Mirror it beyond X320.
        Affine pose{-width,
                    0,
                    0,
                    b.scale,
                    b.x + 320 * b.scale + 256 * width + width * std::bit_cast<float>(*wx),
                    b.y - (upper ? 240 * b.scale : 0) - b.scale * std::bit_cast<float>(*wy)};
        std::vector<U32> seen;
        if (!Transform(memory, shadow_pane, writes, seen, Slide(pose)))
            return false;
        for (U32 at : {PaneField::Red, PaneField::Green, PaneField::Blue, PaneField::Alpha}) {
            auto bits = memory.Read(shadow_pane + at);
            if (!bits)
                return false;
            const float alpha = std::bit_cast<float>(*bits);
            if (!std::isfinite(alpha) || alpha < 0 || alpha > 1)
                return false;
            if (!Stage(memory, writes, shadow_pane + at,
                       std::bit_cast<U32>(alpha * frame_shadow_opacity)))
                return false;
        }
        return true;
    }

    template <class Memory>
    void FindShadow(Memory& memory) {
        shadow_layout = shadow_group = shadow_pane = 0;
        shadow_draw = 0;
        if (!inventory_page)
            return;
        auto list = memory.Read(panel + 0x154), count = memory.Read(panel + 0x158);
        if (!list || !count || *count > 256 || !Pointer(*list, *count * 4))
            return;
        for (unsigned i = 0; i < *count; ++i) {
            auto node = memory.Read(*list + 4 * i);
            if (!node || !Named(memory, *node, "right_item_set_l"))
                continue;
            auto layout = memory.Read(*node + PaneField::ChildLayout);
            if (!layout || !LayoutNamed(memory, *layout, "ItemIconSet2"))
                return;
            auto children = memory.Read(*layout + PaneField::RootOffset + PaneField::Children),
                 n = memory.Read(*layout + PaneField::RootOffset + PaneField::ChildCount);
            if (!children || n != std::optional<U32>(1))
                return;
            auto group = memory.Read(*children);
            if (!group || !Named(memory, *group, "all"))
                return;
            auto panes = memory.Read(*group + PaneField::Children),
                 total = memory.Read(*group + PaneField::ChildCount);
            if (!panes || !total || *total > 64 || !Pointer(*panes, *total * 4))
                return;
            for (unsigned j = 0; j < *total; ++j) {
                auto pane = memory.Read(*panes + 4 * j);
                if (!pane || !Named(memory, *pane, "shadow_pane01"))
                    continue;
                shadow_layout = *layout;
                shadow_group = *group;
                shadow_pane = *pane;
                return;
            }
        }
    }

    template <class Memory>
    void BackgroundPass(Memory& memory, U32 manager) {
        drawn_brown_tiles = {};
        routed_background = 0;
        background_draw = 0;
        shadow_layout = 0;
        brown_shadow_steps = 0;
        if (!(gear ? GearMenu::enabled.load() : (enabled.load() && background_enabled.load())) ||
            !CurrentPanel(memory) || !background || !Pointer(manager, 0x24))
            return;
        // Gear retains the live scene: pass 0 is covered by that scene. Pass 1
        // is after scene rendering and before the separate preview-model layer.
        background_pass = gear ? 1u : 0u;
        auto bottom = memory.Read(manager + 8 + 4 * 4),
             top = memory.Read(manager + 8 + background_pass * 4),
             foreground = memory.Read(manager + 8 + 5 * 4);
        Buckets from, to, items;
        if (!bottom || !top || !foreground || *bottom == *top ||
            !ReadQueue(memory, *bottom, from) || !ReadQueue(memory, *top, to) ||
            !ReadQueue(memory, *foreground, items))
            return;
        unsigned occurrences = 0;
        bool active = false;
        for (unsigned p = 0; p < 16; ++p) {
            occurrences += std::count(from[p].begin(), from[p].end(), background);
            if (std::find(to[p].begin(), to[p].end(), background) != to[p].end())
                return;
            active |= std::find(items[p].begin(), items[p].end(), panel) != items[p].end();
        }

        // The shared background also belongs to other menus. Require the Items
        // panel to be submitted in this frame, rather than trusting a stale pointer.
        const unsigned layers = (inventory_page || gear) ? 2u : 1u;
        if (!active || occurrences != 1 || to[DrawQueue::LastPriority].size() + layers > 32 ||
            !LayoutNamed(memory, background, "CommonBottomBg"))
            return;
        frame_background = {background_pose.x.load(), InventoryBackgroundY(),
                            background_pose.scale.load()};
        auto& b = frame_background;
        if (!std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.scale))
            return;
        b.scale = std::max(b.scale, .0001f);
        // Clamp the user's placement, not the animation's offscreen travel.
        if (gear)
            frame_background.x += gear_slide_x;
        std::vector<Write> preview;
        if (!Prepare(memory, background, background_pass, preview))
            return;
        frame_shadow_width = shadow_width.load();
        frame_shadow_opacity = shadow_opacity.load();
        if (std::isfinite(frame_shadow_width) && std::isfinite(frame_shadow_opacity) &&
            frame_shadow_width > 0 && frame_shadow_opacity > 0 && frame_shadow_opacity <= 1) {
            FindShadow(memory);
            std::vector<Write> shadow_preview;
            if (shadow_layout && (to[DrawQueue::LastPriority].size() + layers + 2 > 32 ||
                                  !PrepareShadow(memory, false, shadow_preview)))
                shadow_layout = 0;
        }
        if (gear)
            ConfigureBrownShadow(memory, background, 32 - to[DrawQueue::LastPriority].size() - layers,
                                 shadow_width.load(), shadow_opacity.load());
        for (auto& bucket : from)
            bucket.erase(std::remove(bucket.begin(), bucket.end(), background), bucket.end());
        // Last in the selected backdrop pass, before preview-model rendering.
        if (shadow_layout) {
            to[DrawQueue::LastPriority].push_back(shadow_layout);
            to[DrawQueue::LastPriority].push_back(shadow_layout);
        }
        for (unsigned i = 0; i < layers + brown_shadow_steps; ++i)
            to[DrawQueue::LastPriority].push_back(background);
        for (auto [address, queue] : {std::pair{*bottom, &from}, std::pair{*top, &to}})
            for (unsigned p = 0; p < 16; ++p)
                for (unsigned i = 0; i < (*queue)[p].size(); ++i)
                    if (!memory.Read(DrawQueue::Entry(address, p, i)))
                        return;
        for (auto [address, queue] : {std::pair{*bottom, &from}, std::pair{*top, &to}}) {
            U32 total = 0;
            for (unsigned p = 0; p < 16; ++p) {
                for (unsigned i = 0; i < (*queue)[p].size(); ++i)
                    memory.Write(DrawQueue::Entry(address, p, i), (*queue)[p][i]);
                memory.Write(DrawQueue::Count(address, p), static_cast<U32>((*queue)[p].size()));
                total += (*queue)[p].size();
            }
            memory.Write(address + DrawQueue::Total, total);
        }
        routed_background = background;
    }

    template <class Memory>
    bool Stage(Memory& memory, std::vector<Write>& writes, U32 address, U32 value) {
        auto before = memory.Read(address);
        if (!before)
            return false;
        writes.push_back({address, *before, value});
        return true;
    }

    // Follow exactly the branches consumed by native Widget rendering (0x134dc0).
    template <class Memory>
    int WidgetSlot(Memory& memory, U32 node, unsigned& part) {
        constexpr std::array<std::array<const char*, 4>, 4> names{
            {{"item_set2_pos00", "disp_1_pane", "btn_corner01_g", "bb00_cbtn01"},
             {"item_set2_pos01", "disp_x_pane", "btn_x_g", "bb00_xbtn"},
             {"item_set2_pos02", "disp_y_pane", "btn_y_g", "bb00_ybtn"},
             {"item_set2_pos03", "disp_2_pane", "btn_corner03_g", "bb00_cbtn03"}}};
        for (unsigned slot_index = 0; slot_index < names.size(); ++slot_index)
            for (unsigned part_index = 0; part_index < names[slot_index].size(); ++part_index)
                if (Named(memory, node, names[slot_index][part_index])) {
                    part = part_index;
                    return slot_index;
                }
        return -1;
    }

    template <class Memory>
    bool Transform(Memory& memory, U32 node, std::vector<Write>& writes, std::vector<U32>& visited,
                   const Affine& mapping, bool on_item_bar = false, int slot = -1,
                   unsigned depth = 0) {
        // Guard all three paths through the widget tree. A layout can reference
        // another layout, a named group, or an ordinary list of children.
        constexpr unsigned max_depth = 64, max_nodes = 4096;
        if (!Pointer(node, PaneField::Size) || depth > max_depth || visited.size() >= max_nodes)
            return false;
        if (std::find(visited.begin(), visited.end(), node) != visited.end())
            return false;
        visited.push_back(node);
        unsigned part = 4;
        if (on_item_bar) {
            const int child_slot = WidgetSlot(memory, node, part);
            if (child_slot >= 0)
                slot = child_slot;
        }
        Affine transform = on_item_bar ? BarTransform(slot) : mapping;
        if (on_item_bar && part == 0) {
            // Attached ItemIconButton layouts inherit the same pose as separately queued slots.
            transform = BarItemTransform(slot);
            on_item_bar = false;
        } else if (on_item_bar && part == 1) {
            transform.tx += row_scale * bar_letters.x;
            transform.ty += row_scale * bar_letters.y;
            if (bar_letters.scale != 1.f) {
                const U32 geometry = memory.Read(node + PaneField::Geometry).value_or(0);
                if (!Pointer(geometry, 0x28))
                    return false;
                // The pane's rectangle contains the letter's position inside the strip.
                // Resize around its own center so changing scale doesn't shift the label.
                for (U32 offset : {0x14u, 0x18u}) {
                    const auto origin = memory.Read(geometry + offset),
                               extent = memory.Read(geometry + offset + 12);
                    if (!origin || !extent)
                        return false;
                    const float size = std::bit_cast<float>(*extent);
                    const float position =
                        std::bit_cast<float>(*origin) + size * (1.f - bar_letters.scale) * .5f;
                    if (!std::isfinite(position) || !std::isfinite(size))
                        return false;
                    writes.push_back({geometry + offset, *origin, std::bit_cast<U32>(position)});
                    writes.push_back({geometry + offset + 12, *extent,
                                      std::bit_cast<U32>(size * bar_letters.scale)});
                }
            }
        }
        for (unsigned row = 0; row < 2; ++row)
            for (unsigned column = 0; column < 4; ++column) {
                const U32 address = node + PaneField::XX + row * 16 + column * 4;
                auto original_bits = memory.Read(address),
                     x_bits = memory.Read(node + PaneField::XX + column * 4),
                     y_bits = memory.Read(node + PaneField::YX + column * 4);
                if (!original_bits || !x_bits || !y_bits)
                    return false;
                const float source_x = std::bit_cast<float>(*x_bits),
                            source_y = std::bit_cast<float>(*y_bits);
                const float result = row == 0 ? transform.xx * source_x + transform.xy * source_y +
                                                    (column == 3 ? transform.tx : 0.f)
                                              : transform.yx * source_x + transform.yy * source_y +
                                                    (column == 3 ? transform.ty : 0.f);
                if (!std::isfinite(source_x) || !std::isfinite(source_y) || !std::isfinite(result))
                    return false;
                writes.push_back({address, *original_bits, std::bit_cast<U32>(result)});
            }
        auto embedded_layout = memory.Read(node + PaneField::ChildLayout),
             group_index = memory.Read(node + 0x24);
        if (!embedded_layout || !group_index)
            return false;
        if (*embedded_layout)
            return Pointer(*embedded_layout, 0x148) &&
                   Transform(memory, *embedded_layout + 8, writes, visited, transform, on_item_bar,
                             slot, depth + 1);
        if ((*group_index & 0xffff) != 0xffff) {
            auto owner = memory.Read(node + 4);
            if (!owner || !Pointer(*owner, 0x14c))
                return false;
            auto count = memory.Read(*owner + 0x148), entries = memory.Read(*owner + 0x144);
            if (!count || !entries || (*group_index & 0xffff) >= *count ||
                !Pointer(*entries, *count * 4) || *count > 1024)
                return false;
            auto target = memory.Read(*entries + (*group_index & 0xffff) * 4);
            return target && (!*target || (Pointer(*target, 0x144) &&
                                           Transform(memory, *target + 4, writes, visited,
                                                     transform, on_item_bar, slot, depth + 1)));
        }
        auto count = memory.Read(node + PaneField::ChildCount),
             entries = memory.Read(node + PaneField::Children);
        if (!count || !entries || *count > 256 || (*count && !Pointer(*entries, *count * 4)))
            return false;
        for (unsigned i = 0; i < *count; ++i) {
            auto child = memory.Read(*entries + i * 4);
            if (!child || (*child && !Transform(memory, *child, writes, visited, transform,
                                                on_item_bar, slot, depth + 1)))
                return false;
        }
        return true;
    }

    template <class Memory>
    bool GridBranch(Memory& memory, U32 node) {
        for (const char* name : {"item_panel_g", "item_set_pos_g", "mask_panel_g", "mask_set_pos_g",
                                 "set_frame0_g", "set_frame1_g", "set_frame2_g", "set_frame3_g"})
            if (Named(memory, node, name))
                return true;
        return false;
    }

    template <class Memory>
    bool TransformMenuButtons(Memory& memory, U32 group, std::vector<Write>& writes,
                              std::vector<U32>& seen) {
        auto count = memory.Read(group + PaneField::ChildCount),
             list = memory.Read(group + PaneField::Children);
        if (!count || *count != 4 || !list || !Pointer(*list, 16))
            return false;
        float native_y = 0, down = 0;
        if (slide_active) {
            auto world = memory.Read(group + PaneField::TranslateY),
                 local = memory.Read(group + PaneField::LocalY);
            if (!world || !local)
                return false;
            native_y = std::bit_cast<float>(*world) - std::bit_cast<float>(*local);
            if (!std::isfinite(native_y) || native_y < -.01f || native_y > 40.01f)
                return false;
            const auto& a = frame_button_poses[1];
            const auto& b = frame_button_poses[2];
            // Shared distance preserves spacing and clears even moved/scaled buttons.
            const float top = 160 + std::min(a.y, b.y) - 64 * std::max(a.scale, b.scale);
            down = (64 + std::max(0.f, 240 - top)) * slide_remaining;
        }
        unsigned found = 0;
        for (unsigned i = 0; i < 4; ++i) {
            auto child = memory.Read(*list + i * 4);
            if (!child)
                return false;
            int role = -1;
            constexpr std::array<const char*, 4> names{"btn_omen_l", "bb_item_omen_pane00",
                                                       "btn_item_l", "bb_item_omen_pane01"};
            for (unsigned j = 0; j < names.size(); ++j)
                if (Named(memory, *child, names[j]))
                    role = j;
            if (role < 0 || (found & (1u << role)))
                return false;
            found |= 1u << role;
            auto pose = ButtonTransform(role < 2 ? 1 : 2);
            pose.ty += down - pose.yy * native_y;
            if (!Transform(memory, *child, writes, seen, pose))
                return false;
        }
        return found == 15;
    }

    template <class Memory>
    bool Flight(Memory& memory, U32 layout, std::vector<Write>& writes) {
        auto state = memory.Read(inventory_owner + 0x18);
        if (!state)
            return false;
        const unsigned equipped_column = LayoutNamed(memory, panel, "MenuMask") ? 6u : 5u;
        std::array<float, 2> nx{}, ny{}, tx{}, ty{}, sc{};
        for (unsigned i = 0; i < 2; ++i) {
            auto xb = memory.Read(inventory_owner + 0x84 + i * 12),
                 yb = memory.Read(inventory_owner + 0x88 + i * 12);
            if (!xb || !yb)
                return false;
            nx[i] = std::bit_cast<float>(*xb);
            ny[i] = std::bit_cast<float>(*yb);
            unsigned c = (*state >> (i * 16)) & 255, r = (*state >> (i * 16 + 8)) & 255;
            if (c > equipped_column || r >= 4 || !std::isfinite(nx[i]) || !std::isfinite(ny[i]))
                return false;
            if (c == equipped_column) {
                sc[i] = row_scale * bar_items.scale;
                tx[i] = row_x + row_scale * (32 + r * row_spacing + bar_items.x);
                ty[i] = row_y + row_scale * (32 + bar_items.y) + bar_slide_y;
            } else {
                sc[i] = frame_scale;
                tx[i] = frame_x + frame_scale * nx[i] + slide_x;
                ty[i] = frame_y + frame_scale * ny[i];
            }
        }
        auto xb = memory.Read(layout + 0x44), yb = memory.Read(layout + 0x48);
        if (!xb || !yb)
            return false;
        const float px = std::bit_cast<float>(*xb), py = std::bit_cast<float>(*yb);
        const float dx = nx[1] - nx[0], dy = ny[1] - ny[0], length = dx * dx + dy * dy;
        if (!std::isfinite(px) || !std::isfinite(py) || !std::isfinite(length))
            return false;
        const float t = length > 0.0001f
                            ? std::clamp(((px - nx[0]) * dx + (py - ny[0]) * dy) / length, 0.f, 1.f)
                            : 0.f;
        const float scale = sc[0] + t * (sc[1] - sc[0]);
        std::vector<U32> seen;
        return Transform(memory, layout + 8, writes, seen,
                         {scale, 0, 0, scale, tx[0] + t * (tx[1] - tx[0]) - scale * px,
                          ty[0] + t * (ty[1] - ty[0]) - scale * py});
    }

    template <class Memory>
    bool Prepare(Memory& memory, U32 layout, U32 screen, std::vector<Write>& writes) {
        std::vector<U32> seen;
        if (layout && std::find(flying.begin(), flying.end(), layout) != flying.end())
            return screen == 3 && Flight(memory, layout, writes);
        if (layout == background && background) {
            const auto& b = frame_background;
            if (screen != background_pass ||
                !Transform(memory, layout + 8, writes, seen,
                           Slide({b.scale, 0, 0, b.scale, b.x,
                                  b.y - (upper_background ? 240 * b.scale : 0)})))
                return false;
            const float darkness = background_darkness.load();
            if (darkness > 0.f) {
                for (const U32 pane : seen) {
                    if (!Named(memory, pane, "common_bottom_bg_pane0") &&
                        !Named(memory, pane, "common_bottom_bg_pane1"))
                        continue;
                    for (const U32 offset : {PaneField::Red, PaneField::Green, PaneField::Blue}) {
                        const U32 address = pane + offset;
                        const auto bits = memory.Read(address);
                        if (!bits)
                            return false;
                        const float tint = std::bit_cast<float>(*bits) * (1.f - darkness);
                        if (!std::isfinite(tint))
                            return false;
                        writes.push_back({address, *bits, std::bit_cast<U32>(tint)});
                    }
                }
            }
            return true;
        }
        if (layout == panel) {
            const U32 root = layout + PaneField::RootOffset;
            auto list = memory.Read(root + PaneField::Children);
            if (!list || !Pointer(*list) ||
                memory.Read(root + PaneField::ChildCount) != std::optional<U32>(1))
                return false;
            auto all = memory.Read(*list);
            if (!all || !Named(memory, *all, "all"))
                return false;
            auto count = memory.Read(*all + PaneField::ChildCount),
                 children = memory.Read(*all + PaneField::Children);
            if (!count || !children || *count != (gear ? 5u : 9u) ||
                !Pointer(*children, *count * 4))
                return false;
            if (gear) {
                unsigned found = 0;
                constexpr std::array<const char*, 5> names{"btn_return_top_g", "left_base_g",
                                                           "right_base_g", "btn_option_g",
                                                           "btn_return_l"};
                for (unsigned i = 0; i < 5; ++i) {
                    auto child = memory.Read(*children + i * 4);
                    if (!child)
                        return false;
                    int role = -1;
                    for (unsigned j = 0; j < 5; ++j)
                        if (Named(memory, *child, names[j]))
                            role = j;
                    if (role < 0 || (found & (1u << role)))
                        return false;
                    found |= 1u << role;
                    if (screen == 5 || role == 3) { // Gear Options is no longer exposed.
                        auto flags = memory.Read(*child + PaneField::Flags);
                        if (!flags || !Stage(memory, writes, *child + PaneField::Flags,
                                             *flags & ~PaneField::Visible))
                            return false;
                    } else if (screen == 3) {
                        const unsigned part = role == 1   ? GearMenu::Panel
                                              : role == 2 ? GearMenu::Right
                                                          : GearMenu::Buttons;
                        if (part == GearMenu::Right && gear_horizontal) {
                            if (!TransformGearStrip(memory, *child, writes, seen))
                                return false;
                        } else if (!Transform(memory, *child, writes, seen, GearTransform(part)))
                            return false;
                    } else
                        return false;
                }
                return found == 31;
            }
            for (unsigned i = 0; i < *count; ++i) {
                auto child = memory.Read(*children + i * 4);
                if (!child || !Pointer(*child, PaneField::Size))
                    return false;
                const bool grid = GridBranch(memory, *child),
                           bar = frame_bar && Named(memory, *child, "right_item_set_l");
                const bool back = frame_buttons && Named(memory, *child, "btn_return_l");
                const bool menu_buttons = frame_buttons && Named(memory, *child, "btn_item_omen_g");
                if ((grid || bar || back || menu_buttons) != (screen == 3)) {
                    auto flags = memory.Read(*child + PaneField::Flags);
                    if (!flags ||
                        !Stage(memory, writes, *child + PaneField::Flags, *flags & ~PaneField::Visible))
                        return false;
                } else if (screen == 3) {
                    if (menu_buttons) {
                        if (!TransformMenuButtons(memory, *child, writes, seen))
                            return false;
                    } else if (!Transform(memory, *child, writes, seen,
                                          back ? ButtonTransform(0)
                                               : GridTransform(NativeShift(memory, *child)),
                                          bar))
                        return false;
                    // The mounted slot strip carries its own bottom shadow. The
                    // foreground now casts onto the brown tiles in InventoryShadow.
                    if (bar) {
                        const U32 strip = memory.Read(*child + PaneField::ChildLayout).value_or(0);
                        if (LayoutNamed(memory, strip, "ItemIconSet2")) {
                            const U32 old =
                                VisiblePath(memory, strip + 8, {"all", "shadow_pane01"});
                            if (old && !Stage(memory, writes, old + PaneField::Flags,
                                              memory.Read(old + PaneField::Flags).value_or(0) & ~1u))
                                return false;
                        }
                    }
                }
            }
        } else {
            const int slot = BarSlot(memory, layout);
            auto pose = gear ? GearTransform(gear_cursor_part, int(gear_cursor_slot))
                             : GridTransform(NativeShift(memory, layout + 8));
            // The Gear cursor stores the resting slot position. Unlike its
            // button it never inherited the panel's native slide displacement.
            if (gear && gear_slide_active) {
                const float native =
                    gear_cursor_part == GearMenu::Right ? gear_right_x : gear_left_x;
                pose.tx += pose.xx * native;
                pose.ty += pose.yx * native;
            }
            if (!gear && slot >= 0)
                pose = layout == bar_icons[slot] ? BarItemTransform(slot) : BarTransform(slot);
            if (slot >= 0 && layout == cursors[0] && OpeningSelection(memory, layout) &&
                slide_active)
                pose.tx += pose.xx * bar_native_x;
            if (screen != 3 || !Transform(memory, layout + 8, writes, seen, pose))
                return false;
        }
        return true;
    }

    template <class Memory>
    bool TransformGearStrip(Memory& memory, U32 group, std::vector<Write>& writes,
                            std::vector<U32>& seen) {
        auto count = memory.Read(group + PaneField::ChildCount),
             list = memory.Read(group + PaneField::Children);
        if (!count || *count != 5 || !list || !Pointer(*list, 20))
            return false;
        constexpr std::array<const char*, 5> names{"icon_event00_l", "icon_event01_l",
                                                   "icon_event02_l", "icon_event03_l",
                                                   "right_base_pane"};
        unsigned found = 0;
        for (unsigned i = 0; i < 5; ++i) {
            auto child = memory.Read(*list + i * 4);
            if (!child)
                return false;
            int role = -1;
            for (unsigned j = 0; j < 5; ++j)
                if (Named(memory, *child, names[j]))
                    role = j;
            if (role < 0 || (found & (1u << role)))
                return false;
            found |= 1u << role;
            if (!Transform(memory, *child, writes, seen,
                           GearTransform(GearMenu::Right, role < 4 ? role : -1)))
                return false;
        }
        return found == 31;
    }

    template <class Memory>
    bool PrepareMenuBackdrop(Memory& memory, U32 layout, std::vector<Write>& writes) {
        // UpCommonBG owns the left/right captured-scene panes used behind Items
        // and Masks. Keep native color/opacity and stereo visibility untouched.
        if (!LayoutNamed(memory, layout, "UpCommonBG"))
            return false;
        auto list = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
             count = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!list || !Pointer(*list) || !count || *count != 1)
            return false;
        auto all = memory.Read(*list);
        if (!all || !Named(memory, *all, "all"))
            return false;
        auto groups = memory.Read(*all + PaneField::Children),
             n = memory.Read(*all + PaneField::ChildCount);
        if (!groups || !Pointer(*groups, 8) || !n || *n != 2)
            return false;
        unsigned found = 0;
        for (unsigned i = 0; i < 2; ++i) {
            auto group = memory.Read(*groups + i * 4);
            if (!group)
                return false;
            if (Named(memory, *group, "picture_left_g"))
                found |= 1;
            else if (Named(memory, *group, "picture_right_g"))
                found |= 2;
            else
                return false;
        }
        if (found != 3)
            return false;
        std::vector<U32> seen;
        constexpr float factor = 16.f / 15.f;
        return Transform(memory, layout + 8, writes, seen,
                         {factor, 0, 0, 1, 200.f * (1.f - factor), 0});
    }

    template <class Memory>
    bool GearPhoto(Memory& memory, U32 layout) const {
        // The photo layout is shared with other screens. Only transform the
        // instance owned by the currently open Gear page, never the pause BG.
        if (!GearMenu::enabled.load() || !Pointer(layout, 0x148))
            return false;
        const auto page = memory.Read(GuestAddress::GearPagePointer);
        return page && Pointer(*page, 0x198) && memory.Read(*page) == 0x63a270 &&
               memory.Read(GuestAddress::CurrentPagePointer) == page &&
               memory.Read(*page + 0x10) == layout;
    }

    template <class Memory>
    bool PhotoBorder(Memory& memory, const std::vector<U32>& nodes, std::vector<Write>& writes) {
        for (const auto node : nodes)
            if (Named(memory, node, "frame_base_pane")) {
                const auto geo = memory.Read(node + PaneField::Geometry);
                if (!geo || !Pointer(*geo, 0x28))
                    continue;
                const auto kind = memory.Read(*geo + 4);
                if (!kind || (*kind & 0xffff) != 5)
                    continue;
                // Verified UpCollect gradient rectangle: [-104,-64,208,128].
                // The picture is 200x120. Widen only the picture's 200 pixels;
                // retain four screen-space pixels of border on every edge.
                if (memory.Read(*geo + RectField::X) != std::bit_cast<U32>(-104.f) ||
                    memory.Read(*geo + RectField::Y) != std::bit_cast<U32>(-64.f) ||
                    memory.Read(*geo + RectField::Width) != std::bit_cast<U32>(208.f) ||
                    memory.Read(*geo + RectField::Height) != std::bit_cast<U32>(128.f))
                    continue;
                if (!Stage(memory, writes, *geo + RectField::X, std::bit_cast<U32>(-103.75f)) ||
                    !Stage(memory, writes, *geo + RectField::Width, std::bit_cast<U32>(207.5f)))
                    return false;
            }
        return true;
    }

    template <class Memory>
    bool PrepareGearPhoto(Memory& memory, U32 layout, std::vector<Write>& writes, bool widescreen) {
        auto p = GearMenu::Get(GearMenu::Photo);
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale))
            return false;
        p.scale = std::max(p.scale, .0001f);
        std::vector<U32> seen;
        // Transform the complete photo layout, including both eyes and frame
        // artwork, around the native top-screen center. Restore after drawing.
        const bool hd_photo = widescreen && PhotoCapture::layout.load() == layout;
        const float sx = p.scale * (hd_photo ? 16.f / 15.f : 1.f);
        return Transform(
                   memory, layout + 8, writes, seen,
                   {sx, 0, 0, p.scale, p.x + 200.f * (1 - sx), p.y + 120.f * (1 - p.scale)}) &&
               (!hd_photo || PhotoBorder(memory, seen, writes));
    }

    // MFL sprites use texture-cell boundaries as UV endpoints. Linear sampling
    // can blend the neighboring sprite into a mirrored join or stretched strip.
    // Keep the full quad and its animation, sampling from texel center to center.
    template <class Memory>
    void InsetCell(Memory& memory, U32 parent, const char* name, int width, int height,
                   std::array<int, 4> cell) {
        const U32 pane = VisiblePath(memory, parent, {name});
        if (!pane)
            return;
        const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, 0x38) || (memory.Read(geo + 4).value_or(0) & 0xffff) != 6)
            return;
        InsetGeometry(memory, geo, width, height, cell);
    }

    template <class Memory>
    void InsetGeometry(Memory& memory, U32 geo, int width, int height, std::array<int, 4> cell,
                       float top = .5f, float bottom = .5f) {
        const auto step = [](int span) { return span < 0 ? -1.f : 1.f; };
        const float du = step(cell[2]), dv = step(cell[3]);
        const std::array<float, 4> inset{(cell[0] + .5f * du) / width,
                                         (cell[1] + top * dv) / height,
                                         cell[2] ? (cell[2] - du) / width : 0.f,
                                         cell[3] ? (cell[3] - (top + bottom) * dv) / height : 0.f};
        std::array<Write, 4> changes;
        for (unsigned i = 0; i < changes.size(); ++i) {
            const U32 at = geo + 0x28 + 4 * i;
            const auto original = memory.Read(at);
            const float expected = float(cell[i]) / (i % 2 ? height : width);
            // MFL exporters occasionally leave a few ulps on integral cell boundaries.
            if (!original || !(std::abs(std::bit_cast<float>(*original) - expected) < 1e-6f))
                return;
            changes[i] = {at, *original, std::bit_cast<U32>(inset[i])};
        }
        for (const auto& change : changes) {
            frames.back().push_back(change);
            memory.Write(change.address, change.after);
        }
    }

    // UpPlateDetail and its embedded ItemIcons author each bitmap quad at one
    // layout unit per source texel. This identifies isolated cells even when an
    // animation selects the next sprite with a separate UV translation.
    template <class Memory>
    void InsetFileSprites(Memory& memory, U32 layout, bool detail) {
        const U32 list = memory.Read(layout + 0x154).value_or(0),
                  count = memory.Read(layout + 0x158).value_or(0);
        if (!count || count > 512 || !Pointer(list, 4 * count))
            return;
        const auto art_height = HudSampling::file_art_height.load(std::memory_order_relaxed);
        for (unsigned i = 0; i < count; ++i) {
            const U32 pane = memory.Read(list + 4 * i).value_or(0);
            if (!Pointer(pane, 0x138))
                continue;
            const U32 embedded = memory.Read(pane + PaneField::ChildLayout).value_or(0);
            if (detail && embedded && LayoutNamed(memory, embedded, "ItemIcon"))
                InsetFileSprites(memory, embedded, false);
            const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
            if (!Pointer(geo, 0x38) || (memory.Read(geo + 4).value_or(0) & 0xffff) != 6)
                continue;
            // Verified source sheets are 512x256 (file art), 512x512 (items),
            // and 128x128 (counter punctuation). Skip stretched or tiled panes.
            const auto value = [&](U32 off) {
                return std::bit_cast<float>(memory.Read(geo + off).value_or(0));
            };
            const float w = value(0x20), h = value(0x24), u = value(0x28), v = value(0x2c),
                        du = value(0x30), dv = value(0x34);
            if (!(w >= 1 && h >= 1 && w <= 512 && h <= 512 && u >= 0 && u <= 1 && v >= 0 && v <= 1))
                continue;
            const int width = std::abs(w - std::abs(du) * 512) < .001f ? 512 : 128;
            const int height = width == 128                               ? 128
                               : std::abs(h - std::abs(dv) * 256) < .001f ? 256
                                                                          : 512;
            if (!(std::abs(w - std::abs(du) * width) < .001f &&
                  std::abs(h - std::abs(dv) * height) < .001f))
                continue;
            const std::array cell{int(std::round(u * width)), int(std::round(v * height)),
                                  int(std::round(du * width)), int(std::round(dv * height))};
            if (detail && width == 512 && height == 256 && cell == std::array{96, 196, 16, 16} &&
                art_height > 256) {
                // All ten songs use the same full-height note. Sample the first pack
                // texel, but guard against the stone bleeding into the last row.
                const float texel = 256.f / art_height;
                InsetGeometry(memory, geo, width, height, cell, .5f * texel,
                              std::min(.5f, 1.5f * texel));
            } else {
                InsetGeometry(memory, geo, width, height, cell);
            }
        }
    }

    template <class Memory>
    static void StageItemIconVerticalInset(Memory& memory, U32 pane, std::vector<Write>& writes) {
        const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, 0x38) || (memory.Read(geo + 4).value_or(0) & 0xffff) != 6 ||
            memory.Read(geo + 0x2c) != 0 ||
            memory.Read(geo + 0x34) != std::bit_cast<U32>(42.f / 512) ||
            memory.Read(pane + 0x11c) != 0)
            return;
        const auto scale = memory.Read(pane + 0x120), offset = memory.Read(pane + 0x124);
        if (!scale || !offset)
            return;
        // item_icon_ani selects the row and its height on a packed 512px atlas.
        // Inset the animated endpoints by half a source texel on each edge.
        const float start = std::bit_cast<float>(*offset) * 512;
        const float span = std::bit_cast<float>(*scale) * 42;
        const float row = std::round(start), height = std::round(span);
        if (!(std::abs(start - row) < .001f && std::abs(span - height) < .001f && row >= 0 &&
              height >= 2 && row + height <= 512))
            return;
        writes.push_back({pane + 0x120, *scale, std::bit_cast<U32>((height - 1) / 42)});
        writes.push_back({pane + 0x124, *offset, std::bit_cast<U32>((row + .5f) / 512)});
    }

    template <class Memory>
    void InsetMessageItem(Memory& memory, U32 layout) {
        const U32 anchor = memory.Read(layout + 0x314).value_or(0);
        if (!Named(memory, anchor, "itemIcon") ||
            !(memory.Read(anchor + PaneField::Flags).value_or(0) & PaneField::Visible))
            return;
        const U32 icon = memory.Read(anchor + PaneField::ChildLayout).value_or(0);
        if (!LayoutNamed(memory, icon, "ItemIcon"))
            return;
        const U32 all = VisiblePath(memory, icon + 8, {"all"});
        for (const auto& [group, name] : std::array{std::pair{"item_icon", "item_icon_pane"},
                                                    std::pair{"effect_icon", "effect_icon_pane"}}) {
            const U32 pane = VisiblePath(memory, all, {group, name});
            if (!pane)
                continue;
            const auto start = frames.back().size();
            StageItemIconVerticalInset(memory, pane, frames.back());
            for (auto i = start; i < frames.back().size(); ++i) {
                const auto& write = frames.back()[i];
                memory.Write(write.address, write.after);
            }
        }
    }

    template <class Memory>
    void InsetSlotStrip(Memory& memory, U32 layout) {
        const U32 all = VisiblePath(memory, layout + 8, {"all"});
        for (const char* name : {"panel_base_r0", "panel_base_r1"})
            InsetCell(memory, all, name, 256, 128, {64, 0, -64, 120});
    }

    template <class Memory>
    void InsetFilteredPanes(Memory& memory, U32 layout) {
        const bool items = LayoutNamed(memory, layout, "MenuItem");
        if (items || LayoutNamed(memory, layout, "MenuMask")) {
            const U32 all = VisiblePath(memory, layout + 8, {"all"});
            const U32 group = VisiblePath(memory, all, {items ? "item_panel_g" : "mask_panel_g"});
            InsetCell(memory, group, items ? "item_panel_pane00" : "mask_panel_pane00", 256, 256,
                      {0, 0, items ? 124 : 128, 200});
            InsetCell(memory, group, items ? "item_panel_pane01" : "mask_panel_pane01", 256, 256,
                      {items ? 124 : 128, 0, items ? -124 : -126, 200});
            const U32 strip = VisiblePath(memory, all, {"right_item_set_l"});
            const U32 embedded = strip ? memory.Read(strip + PaneField::ChildLayout).value_or(0) : 0;
            if (LayoutNamed(memory, embedded, "ItemIconSet2"))
                InsetSlotStrip(memory, embedded);
        } else if (LayoutNamed(memory, layout, "ItemIconSet2")) {
            InsetSlotStrip(memory, layout);
        } else if (LayoutNamed(memory, layout, "MenuSchedule")) {
            const U32 all = VisiblePath(memory, layout + 8, {"all"});
            const U32 box = VisiblePath(memory, all, {"popup_window00_g", "popup_window00"});
            InsetCell(memory, box, "popup_win00_pane00", 512, 256, {432, 72, 20, 120});
            InsetCell(memory, box, "popup_win00_pane01", 512, 256, {452, 72, 0, 120});
            InsetCell(memory, box, "popup_win00_pane02", 512, 256, {452, 72, 20, 120});
            const U32 anchor = VisiblePath(memory, all, {"sche_base_anim", "sche_base_anim_base"});
            const U32 base = anchor ? memory.Read(anchor + PaneField::ChildLayout).value_or(0) : 0;
            if (LayoutNamed(memory, base, "ScheBaseBottom")) {
                // These thin foreground strips end eight pixels into the card.
                // At their inner join, linear filtering reaches the next atlas cell.
                const U32 first = VisiblePath(memory, base + 8, {"all", "sche_base0"});
                InsetCell(memory, first, "sb0_pane00_line", 512, 256, {120, 96, 8, 67});
                InsetCell(memory, first, "sb0_pane01_line", 512, 256, {124, 96, 0, 1});
                const U32 last = VisiblePath(memory, base + 8, {"all", "sche_base2"});
                InsetCell(memory, last, "sb2_pane08_line", 512, 256, {120, 96, 8, 67});
                InsetCell(memory, last, "sb2_pane09_line", 512, 256, {124, 96, 0, 1});
            }
        } else if (LayoutNamed(memory, layout, "SubMenuTitle")) {
            const U32 all = VisiblePath(memory, layout + 8, {"all"});
            // Row 32 of menu_common_parts00 contains other artwork directly below
            // the banner. Filtering its last row otherwise picks up that artwork.
            InsetCell(memory, all, "menu_title_base", 512, 128, {0, 0, 400, 32});
            const U32 clock = VisiblePath(memory, all, {"time_g"});
            InsetCell(memory, VisiblePath(memory, clock, {"title_day"}), "title_day_pane", 128, 32,
                      {0, 0, 42, 24});
            InsetCell(memory, VisiblePath(memory, clock, {"icon_noon_night"}),
                      "icon_noon_night_pane", 512, 128, {400, 0, 24, 24});
            InsetCell(memory, clock, "bb00", 512, 128, {440, 24, 8, 28});
            InsetCell(memory, clock, "bb01", 512, 128, {445, 24, 0, 28});
        }
    }

    // ItemIcon's return player also plays the eight-frame equip flash. Its three
    // baked tracks truncate the player's fractional frame before scaling and fading.
    template <class Memory>
    void DrawEquipFlash(Memory& memory, U32 button) {
        const U32 icon = memory.Read(button + 0x1c0).value_or(0);
        if (!Pointer(icon, 0x1c8))
            return;
        const U32 player = memory.Read(icon + 0x1b0).value_or(0),
                  clip = memory.Read(icon + 0x1c4).value_or(0);
        if (!Pointer(player, 0x18) || !Pointer(clip, 0x18) || memory.Read(player + 12) != clip ||
            !(memory.Read(player + 8).value_or(0) & 255))
            return;
        const auto number = [&](U32 at) {
            return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000u));
        };
        const float frame = number(player + 0x10);
        if (!(frame > 0 && frame < 8) || frame == std::floor(frame) ||
            !LayoutNamed(memory, icon, "ItemIcon") || memory.Read(clip + 12) != 8 ||
            memory.Read(clip + 20) != 3)
            return;
        const U32 tracks = memory.Read(clip + 16).value_or(0);
        if (!Pointer(tracks, 12))
            return;
        constexpr std::array<U32, 3> properties{3, 4, 18};
        std::array<float, 3> values;
        const auto index = static_cast<U32>(frame);
        for (unsigned i = 0; i < properties.size(); ++i) {
            const U32 track = memory.Read(tracks + 4 * i).value_or(0);
            if (!Pointer(track, 8))
                return;
            const U32 data = memory.Read(track + 4).value_or(0);
            if (!Pointer(data, 48) || memory.Read(data) != ((properties[i] << 16) | 7u) ||
                memory.Read(data + 4) != (2u << 16) || memory.Read(data + 8) != 8)
                return;
            const float a = number(data + 12 + 4 * index), b = number(data + 16 + 4 * index);
            const float sample = std::lerp(a, b, frame - index);
            if (!std::isfinite(sample) || (i < 2 && !(a > 0)))
                return;
            values[i] = i < 2 ? sample / a : sample;
        }
        const U32 all = VisiblePath(memory, icon + 8, {"all"});
        const U32 group = VisiblePath(memory, all, {"effect_icon"});
        const U32 pane = VisiblePath(memory, group, {"effect_icon_pane"});
        if (!pane)
            return;
        // The pane shares the effect group's origin. Its resolved basis already
        // includes the editor's placement and scale. Both nodes are alpha-culled.
        const float alpha = number(all + PaneField::Alpha) * values[2];
        const std::array<U32, 6> addresses{pane + PaneField::XX,     pane + PaneField::YX,
                                           pane + PaneField::XY,     pane + PaneField::YY,
                                           group + PaneField::Alpha, pane + PaneField::Alpha};
        const std::array<float, 6> resolved{number(addresses[0]) * values[0],
                                            number(addresses[1]) * values[0],
                                            number(addresses[2]) * values[1],
                                            number(addresses[3]) * values[1],
                                            alpha,
                                            alpha * number(pane + 0xd0)};
        for (unsigned i = 0; i < addresses.size(); ++i)
            if (!std::isfinite(resolved[i]) || !memory.Read(addresses[i]))
                return;
        for (unsigned i = 0; i < addresses.size(); ++i) {
            const U32 at = addresses[i], before = *memory.Read(at),
                      after = std::bit_cast<U32>(resolved[i]);
            if (before != after) {
                frames.back().push_back({at, before, after});
                memory.Write(at, after);
            }
        }
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout, bool widescreen = false) {
        BeginLayout(memory, layout, widescreen);
        const auto scene = NativeMenuRate::scene.load(std::memory_order_relaxed);
        if (inventory_page && NativeMenuRate::Inventory(scene) && layout) {
            if (std::ranges::find(bar_icons, layout) != bar_icons.end() ||
                std::ranges::find(icons, layout) != icons.end())
                DrawEquipFlash(memory, layout);
            else if (layout == panel)
                for (U32 slot : bar_icons)
                    if (slot)
                        DrawEquipFlash(memory, slot);
        }
        const auto sampling = HudSampling::active.load(std::memory_order_relaxed);
        if (sampling != HudSampling::Mode::Nearest && LayoutNamed(memory, layout, "MessageWindow"))
            InsetMessageItem(memory, layout);
        if (sampling != HudSampling::Mode::Nearest && LayoutNamed(memory, layout, "FileSelect")) {
            const U32 frame = VisiblePath(memory, layout + 8, {"all", "message_g", "bb_message_g"});
            // MenuFileSelect stretches a single atlas column between two 32px end caps.
            InsetCell(memory, frame, "bb_message_pane00", 512, 256, {360, 144, 32, 40});
            InsetCell(memory, frame, "bb_message_pane01", 512, 256, {392, 144, 0, 40});
            InsetCell(memory, frame, "bb_message_pane02", 512, 256, {392, 144, 32, 40});
        }
        if (sampling != HudSampling::Mode::Nearest && LayoutNamed(memory, layout, "PopupWindow")) {
            // Overwrite joins a 16px cap to a 104px localized label stored on
            // another atlas row. Clamp both pieces to their own texel centers.
            const U32 button =
                VisiblePath(memory, layout + 8, {"all", "btn_overwrite_g", "btn_overwrite"});
            const U32 idle = VisiblePath(memory, button, {"idle"}),
                      pressed = VisiblePath(memory, button, {"pressed"});
            InsetCell(memory, idle, "btn_overwrite_pane", 256, 256, {152, 110, 16, 34});
            InsetCell(memory, idle, "btn_overwrite_pane01", 256, 256, {152, 144, 104, 34});
            InsetCell(memory, pressed, "btn_overwrite_press_pane", 256, 256, {152, 110, 16, 34});
            InsetCell(memory, pressed, "btn_overwrite_press_pane01", 256, 256, {152, 144, 104, 34});
        }
        if (sampling != HudSampling::Mode::Nearest && LayoutNamed(memory, layout, "LapTimeSong")) {
            const U32 box =
                VisiblePath(memory, layout + 8, {"all", "popup_window00_g", "popup_window00"});
            // The native instruction box stretches two rows of three atlas slices.
            // The center columns each repeat a single texel across 256 layout units.
            for (unsigned row = 0; row < 2; ++row) {
                const int y = row == 0 ? 72 : 148;
                char name[] = "popup_window00_pane00";
                for (unsigned col = 0; col < 3; ++col) {
                    name[sizeof(name) - 2] = '0' + 3 * row + col;
                    InsetCell(memory, box, name, 512, 256,
                              {col == 0 ? 432 : 452, y, col == 1 ? 0 : 20, 44});
                }
            }
        }
        if (sampling != HudSampling::Mode::Nearest && LayoutNamed(memory, layout, "SubMenuTitle")) {
            InsetFilteredPanes(memory, layout);
            return;
        }
        if (sampling != HudSampling::Mode::Linear)
            return;
        if (scene == NativeMenuRate::Scene::FileSelect &&
            LayoutNamed(memory, layout, "UpPlateDetail"))
            InsetFileSprites(memory, layout, true);
        else if (NativeMenuRate::PauseLayout(scene) || scene == NativeMenuRate::Scene::Notebook)
            InsetFilteredPanes(memory, layout);
    }

    template <class Memory>
    void BeginLayout(Memory& memory, U32 layout, bool widescreen) {
        frames.emplace_back();
        if (widescreen && PhotoCapture::layout.load() == layout && !GearPhoto(memory, layout) &&
            !LayoutNamed(memory, layout, "MenuPhotoPresen")) {
            std::vector<Write> writes;
            std::vector<U32> seen;
            if (Transform(memory, layout + 8, writes, seen,
                          {16.f / 15.f, 0, 0, 1, -200.f / 15.f, 0}) &&
                PhotoBorder(memory, seen, writes)) {
                for (const auto& w : writes)
                    memory.Write(w.address, w.after);
                frames.back() = std::move(writes);
            }
            return;
        }
        if (GearPhoto(memory, layout)) {
            std::vector<Write> writes;
            if (!PrepareGearPhoto(memory, layout, writes, widescreen))
                return;
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(writes);
            return;
        }
        if (widescreen && pass == 0 && LayoutNamed(memory, layout, "UpCommonBG")) {
            std::vector<Write> writes;
            if (!PrepareMenuBackdrop(memory, layout, writes))
                return;
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(writes);
            return;
        }
        if (layout == shadow_layout && shadow_layout && pass == background_pass) {
            std::vector<Write> writes;
            if (!PrepareShadow(memory, shadow_draw++ % 2 == 1, writes))
                return;
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(writes);
            return;
        }
        if (slide_active && layout == transition_header && pass < 4) {
            std::vector<Write> writes;
            std::vector<U32> seen;
            if (!Transform(memory, layout + 8, writes, seen,
                           {1, 0, 0, 1, 0, bar_slide_y - header_native_y}))
                return;
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(writes);
            return;
        }
        const bool bg = layout == routed_background && routed_background && pass == background_pass;
        if (!bg && (std::find(routed.begin(), routed.end(), layout) == routed.end() ||
                    (pass != 3 && pass != 5)))
            return;
        std::vector<Write> writes;
        if (bg && background_draw < brown_shadow_steps) {
            if (!PrepareBrownShadow(memory, layout, background_draw++, writes))
                return;
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(writes);
            return;
        }
        upper_background = bg && (inventory_page || gear) && (background_draw++ % 2 == 1);
        const unsigned tile = upper_background ? 2 : 0;
        const bool prepared = Prepare(memory, layout, pass, writes);
        upper_background = false;
        if (!prepared) {
            status.store(4);
            return;
        }
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        if (bg) {
            const U32 all = VisiblePath(memory, layout + 8, {"all"});
            drawn_brown_tiles[tile] =
                ReadPanelFace(memory, VisiblePath(memory, all, {"common_bottom_bg_pane0"}));
            drawn_brown_tiles[tile + 1] =
                ReadPanelFace(memory, VisiblePath(memory, all, {"common_bottom_bg_pane1"}));
        }
        frames.back() = std::move(writes);
    }

    template <class Memory>
    U32 SubmittedInterpolationOwner(Memory& memory, U32 manager, bool world_map_only = false) {
        if (!Pointer(manager, 0x20))
            return 0;
        U32 owner = 0;
        // World-map HUD uses native top queue 2; relocated inventory pages
        // and Double Time use 3/5. Common backgrounds/titles alone cannot establish ownership.
        for (unsigned screen : {2u, 3u, 5u}) {
            if (world_map_only && screen != 2)
                continue;
            Buckets submitted;
            const auto queue = memory.Read(manager + 8 + 4 * screen);
            if (!queue || !ReadQueue(memory, *queue, submitted))
                continue;
            for (const auto& bucket : submitted)
                for (const auto layout : bucket) {
                    const bool menu = screen == 2
                                          ? LayoutNamed(memory, layout, "UpWorldMapHud")
                                          : LayoutNamed(memory, layout, "MenuItem") ||
                                                LayoutNamed(memory, layout, "MenuMask") ||
                                                LayoutNamed(memory, layout, "MenuCollect") ||
                                                LayoutNamed(memory, layout, "MenuMapDungeon") ||
                                                LayoutNamed(memory, layout, "MenuMusicList") ||
                                                LayoutNamed(memory, layout, "LapTimeSong");
                    if (menu && (!owner || layout < owner))
                        owner = layout;
                }
        }
        return owner;
    }

    template <class Memory>
    void End(Memory& memory) {
        if (frames.empty())
            return;
        for (auto it = frames.back().rbegin(); it != frames.back().rend(); ++it)
            memory.Write(it->address, it->before);
        frames.pop_back();
    }
};
}
