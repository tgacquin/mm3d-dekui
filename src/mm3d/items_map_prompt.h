// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/ocarina_prompt.h"
#include "mm3d/dungeon_map.h"
#include <cstdio>
#include "mm3d/ui_layout.h"

namespace MM3D::ItemsMapPrompt {

using namespace NativeInventory;
inline std::atomic<float> opacity{1.f}; // Shared with the menu button legend.

inline float Opacity() {
    const float a = opacity.load();
    return std::isfinite(a) ? std::clamp(a, 0.f, 1.f) : 1.f;
}

inline constexpr ButtonPose DefaultPose{9.f, -89.6f, .6f};
inline constexpr std::array<ButtonPose, 3> DefaultElements{
    {{6.f, -1.8f, 1.f}, {0, 0, .71f}, {0, -5.4f, 1.f}}};
inline AtomicButtonPose pose{9.f, -89.6f, .6f};
inline std::array<AtomicButtonPose, 3> elements{
    {{6.f, -1.8f, 1.f}, {0, 0, .71f}, {0, -5.4f, 1.f}}}; // R, arrow, label
inline constexpr ButtonPose ReturnDefaultPose{-DefaultPose.x, DefaultPose.y, DefaultPose.scale};
inline constexpr std::array<ButtonPose, 3> ReturnDefaultElements{
    {{-6.f, -1.8f, 1.f}, {0, 0, .71f}, {0, -5.4f, 1.f}}};

struct ReturnOptions {
    ButtonPose pose = ReturnDefaultPose;
    std::array<ButtonPose, 3> elements = ReturnDefaultElements;
};

inline AtomicButtonPose return_pose{-9.f, -89.6f, .6f};
inline std::array<AtomicButtonPose, 3> return_elements{
    {{-6.f, -1.8f, 1.f}, {0, 0, .71f}, {0, -5.4f, 1.f}}};

inline void ApplyReturn(const ReturnOptions& o) {
    return_pose.x = o.pose.x;
    return_pose.y = o.pose.y;
    return_pose.scale = o.pose.scale;
    for (unsigned i = 0; i < 3; ++i) {
        return_elements[i].x = o.elements[i].x;
        return_elements[i].y = o.elements[i].y;
        return_elements[i].scale = o.elements[i].scale;
    }
}

inline float BobY(std::int64_t guest_us) {
    // MessageWindow/keyWait, waitIcon Y:3 ->5 ->3 at frames0/15/30 (30Hz).
    // Use only its vertical displacement, relative to the saved prompt pose.
    const float phase = float(std::max<std::int64_t>(0, guest_us) % 1000000) / 1000000.f;
    return phase <= .5f ? 4.f * phase : 4.f * (1.f - phase);
}

struct Hook {
    OcarinaPrompt::Hook prompt;
    U32 description = 0, description_panel = 0;
    unsigned last_diagnostic = ~0u;

    // Resolve the persistent MessageWindow before it draws, including on an
    // empty inventory opened immediately after loading a save/state. Its font
    // is usable even when there is no active item-description message.
    template <class Memory>
    void ResolveDescription(Memory& memory, U32 owner, U32 panel) {
        description = description_panel = 0;
        if (!Pointer(owner, 0x170))
            return;
        auto context = memory.Read(owner + UiField::Game);
        if (!context || !Pointer(*context))
            return;
        // Restoration v110 MessageMgr::Instance return and singleton literal.
        constexpr U32 manager = GuestAddress::MessageManager;
        if (memory.Read(0x1c527c) != 0xe59f0004u || memory.Read(0x1c5280) != 0xe8bd8070u ||
            memory.Read(0x1c5288) != manager)
            return;
        auto window = memory.Read(manager + 0x2c);
        if (!window || !LayoutNamed(memory, *window, "MessageWindow") ||
            memory.Read(*window + MessageField::Game) != context)
            return;
        description = *window;
        description_panel = panel;
    }

    template <class Memory>
    void Templates(Memory& memory, NativeInventory::Hook& inventory, U32 layout,
                   std::string_view label = "Map") {
        std::vector<NativeInventory::Hook::Write> probe;
        std::vector<U32> nodes;
        if (!inventory.Transform(memory, layout + 8, probe, nodes, {1, 0, 0, 1, 0, 0}))
            return;
        for (auto node : nodes) {
            auto geo = memory.Read(node + PaneField::Geometry);
            if (!geo || !Pointer(*geo, 8))
                continue;
            auto kind = memory.Read(*geo + 4);
            if (!kind)
                continue;
            if (!prompt.icon && (*kind & 65535) == 6 && Pointer(*geo, RectField::Size))
                prompt.icon = node;
            if (!prompt.text && (*kind & 65535) == 3 && Pointer(*geo, TextField::Size)) {
                auto font = memory.Read(*geo + 0x28);
                const auto codes = PromptText::Codes(PromptText::Get(memory, label));
                if (font && !codes.empty() &&
                    std::all_of(codes.begin(), codes.end(), [&](char32_t c) {
                        return bool(NotebookFont::Lookup(memory, *font, c, 0));
                    }))
                    prompt.text = node;
            }
        }
    }

    template <class Memory, class MapHook>
    U32 MapRoot(Memory& memory, MapHook& map, U32 layout, U32 sp, U32 content, bool wide,
                std::int64_t guest_us = 0) {
        prompt.pass = ~0u;
        auto mode = DungeonMap::Dungeon(memory, map.owner);
        const bool no_world_map = mode && DungeonMap::MaplessArea(memory, map.owner, *mode);
        // Native Map Draw submits UpWorldMapHud in top pass2; the
        // relocated dungeon panel uses top pass3. Neither is a bottom draw.
        // Region6 (the early-game no-map view) skips UpWorldMapHud entirely,
        // but still submits owner+20 SubMenuTitle in pass2. Attach there only
        // in that state so navigation survives without duplicating the prompt.
        const bool active =
            enabled && map.valid && mode && map.pass == (*mode ? 3u : 2u) &&
            memory.Read(map.controller + 8) == map.owner &&
            (*mode          ? (layout == map.panel &&
                      std::find(map.routed.begin(), map.routed.end(), layout) != map.routed.end())
             : no_world_map ? (memory.Read(map.owner + 0x20) == layout &&
                               LayoutNamed(memory, layout, "SubMenuTitle"))
                            : (memory.Read(map.owner + 0x1c) == layout &&
                               LayoutNamed(memory, layout, "UpWorldMapHud")));
        if (active) {
            prompt.icon = prompt.text = 0;
            prompt.texture = prompt.Parts(memory);
            Templates(memory, map.helper, layout, "Items");
            if (!prompt.icon || !prompt.text)
                Templates(memory, map.helper, map.panel, "Items");
            U32 fade = prompt.scratch.Child(memory, layout + 8, "all");
            if (*mode) {
                auto group = prompt.scratch.Child(memory, map.backgrounds[1] + 8, "backGround");
                fade = group ? prompt.scratch.Child(memory, group, "map_base") : 0;
            }
            auto alpha = fade ? memory.Read(fade + PaneField::Alpha) : std::optional<U32>{};
            if (alpha && prompt.icon && prompt.text && prompt.texture) {
                const float a = std::bit_cast<float>(*alpha);
                if (std::isfinite(a) && a >= 0 && a <= 1) {
                    prompt.native_alpha = a * Opacity();
                    prompt.panel = layout;
                    prompt.pass = 3;
                }
            }
        }

        // Negate offsets before mirroring so positive editor X moves right.
        OcarinaPrompt::SinglePrompt single{
            {-return_pose.x.load(), return_pose.y.load(), return_pose.scale.load()},
            content,
            prompt.Parts(memory, 8)};
        single.reverse = true;
        for (unsigned i = 0; i < return_elements.size(); ++i)
            single.elements[i] = {-return_elements[i].x.load(), return_elements[i].y.load(),
                                  return_elements[i].scale.load()};
        for (unsigned i = 0; i < 2; ++i)
            single.elements[i].y += BobY(guest_us);
        auto root = prompt.Root(memory, layout, sp, wide, &single);
        return root == layout + 8 ? content : root;
    }

    template <class Memory>
    U32 Root(Memory& memory, NativeInventory::Hook& inventory, U32 layout, U32 sp, U32 content,
             bool wide, std::int64_t guest_us = 0) {
        prompt.pass = ~0u;
        const bool active = enabled && inventory.inventory_page && inventory.pass == 3 &&
                            layout == inventory.panel && LayoutNamed(memory, layout, "MenuItem") &&
                            std::find(inventory.routed.begin(), inventory.routed.end(), layout) !=
                                inventory.routed.end();
        if (active) {
            prompt.icon = prompt.text = 0;
            prompt.texture = prompt.Parts(memory);
            Templates(memory, inventory, layout);
            // Items tab labels are textures. The actual text/font lives in the
            // separately rendered item-description MessageWindow.
            if (!prompt.text && description_panel == layout &&
                LayoutNamed(memory, description, "MessageWindow"))
                Templates(memory, inventory, description);
            const U32 all = prompt.scratch.Child(memory, layout + 8, "all");
            auto alpha = memory.Read((all ? all : layout + 8) + PaneField::Alpha);
            if (alpha && prompt.icon && prompt.text && prompt.texture) {
                const float a = std::bit_cast<float>(*alpha);
                if (std::isfinite(a) && a >= 0 && a <= 1) {
                    prompt.native_alpha = a * Opacity();
                    prompt.panel = layout;
                    prompt.pass = 3;
                }
            }
        }
        OcarinaPrompt::SinglePrompt single{
            {pose.x.load(), pose.y.load(), pose.scale.load()}, content, prompt.Parts(memory, 8)};
        for (unsigned i = 0; i < elements.size(); ++i)
            single.elements[i] = {elements[i].x.load(), elements[i].y.load(),
                                  elements[i].scale.load()};
        // Keep the label stationary; native font positioning snaps small motion.
        for (unsigned i = 0; i < 2; ++i)
            single.elements[i].y += BobY(guest_us);
        const auto root = prompt.Root(memory, layout, sp, wide, &single);
        if (active) {
            const unsigned state = (prompt.icon ? 1 : 0) | (prompt.text ? 2 : 0) |
                                   (prompt.texture ? 4 : 0) |
                                   (root != content && root != layout + 8 ? 8 : 0);
            if (state != last_diagnostic) {
                std::fprintf(
                    stderr,
                    "[MM3D MapPrompt] top-pass icon=%08x text=%08x description=%08x atlas=%08x built=%u\n",
                    prompt.icon, prompt.text, description, prompt.texture, (state >> 3) & 1);
                last_diagnostic = state;
            }
        }
        return root == layout + 8 ? content : root;
    }
};
}
