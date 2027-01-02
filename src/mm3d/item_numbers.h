// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/counter_font.h"
#include "mm3d/double_time.h"
#include "mm3d/hd_font.h"
#include "mm3d/ui_layout.h"

namespace MM3D::ItemNumbers {

using namespace NativeInventory;

// Custom texture IDs for num_all00.ctxb, in tiled and legacy decoded form.
inline constexpr std::uint64_t TiledAtlasHash = 0x8dab73fa02a36db6ULL;
inline constexpr std::uint64_t LegacyAtlasHash = 0x44be8fbca24d6476ULL;

// Layouts have already resolved their animation, native tint and enclosing icon
// transforms when this hook runs. Undo every draw-time edit at layout return.
struct Hook {
    NotebookPrompt::Hook scratch;
    DoubleTime::Hook embedded;

    struct Digit {
        U32 pane;
    };

    template <class Memory>
    Digit Find(Memory& memory, U32 parent, const char* rank, const char* name) {
        const U32 group = VisiblePath(memory, parent, {rank}),
                  pane = VisiblePath(memory, group, {name});
        if (!pane || memory.Read(group + PaneField::ChildCount) != 1 ||
            !(std::bit_cast<float>(memory.Read(pane + PaneField::Alpha).value_or(0)) > 0))
            return {};
        const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, RectField::Size) || (memory.Read(geo + 4).value_or(0) & 65535) != 6 ||
            memory.Read(geo + 0x30) != std::bit_cast<U32>(11.f / 128) ||
            memory.Read(geo + 0x34) != std::bit_cast<U32>(12.f / 128))
            return {};
        return {pane};
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout, bool menu, bool custom_numbers = false) {
        auto& frame = scratch.frames.emplace_back();
        if (!HDFont::enabled.load() || (custom_numbers && HDFont::custom_overrides.load()))
            return;
        const bool gear = LayoutNamed(memory, layout, "MenuCollect");
        const bool items = LayoutNamed(memory, layout, "MenuItem"),
                   masks = LayoutNamed(memory, layout, "MenuMask");
        const bool inventory = items || masks;
        U32 root = layout + PaneField::RootOffset;
        if (gear)
            root = VisiblePath(memory, root, {"all", "left_base_g"});
        else if (inventory)
            root = VisiblePath(memory, root, {"all"});
        else if (LayoutNamed(memory, layout, "Hud2"))
            root = VisiblePath(memory, root, {"all", "item_button_g"});
        else if (LayoutNamed(memory, layout, "Hud"))
            root = VisiblePath(memory, root, {"all", "action_button_g", "b_action_button"});
        else if (!LayoutNamed(memory, layout, "ItemIconButton") &&
                 !LayoutNamed(memory, layout, "ItemIcon") &&
                 !LayoutNamed(memory, layout, "HudItemIconSet") &&
                 !LayoutNamed(memory, layout, "HudDpad") &&
                 !LayoutNamed(memory, layout, "BActionIcon") &&
                 !LayoutNamed(memory, layout, "ItemIconSet"))
            return;
        const auto style = CounterFont::GetAmmo();
        if (!root || !(gear ? style.fishing_pass_enabled : style.enabled))
            return;
        const auto pose = gear || inventory || menu ? style.menu : style.hud;
        const auto counter = [&](U32 parent) {
            const Digit tens = Find(memory, parent, gear ? "f_tickets_rank10" : "rank_ten",
                                    gear ? "f_tickets_rank10_pane" : "rank_ten_pane");
            const Digit ones = Find(memory, parent, gear ? "f_tickets_rank1" : "rank_a",
                                    gear ? "f_tickets_rank1_pane" : "rank_a_pane");
            if (!ones.pane && !tens.pane)
                return;
            const bool pair = ones.pane && tens.pane;
            // Native MM3D pane centers are nine units apart. SariaUI uses twelve.
            const float advance =
                12 + (gear || inventory || menu ? style.spacing : style.hud_spacing);
            const auto read = [&](U32 at) {
                return std::bit_cast<float>(memory.Read(at).value_or(0));
            };
            const auto put = [&](U32 at, U32 value) {
                auto old = memory.Read(at);
                if (old && *old != value)
                    frame.writes.push_back({at, *old, value});
            };
            const auto number = [&](U32 at, float value) { put(at, std::bit_cast<U32>(value)); };
            for (auto d : {tens, ones}) {
                if (!d.pane)
                    continue;
                const float shift = pair && d.pane == tens.pane ? 9 - advance * pose.scale : 0;
                const float dx = pose.x + 11 * (1 - pose.scale) + shift;
                const float dy = pose.y + 12 * (1 - pose.scale);
                for (U32 row : {PaneField::XX, PaneField::YX}) {
                    const float x = read(d.pane + row), y = read(d.pane + row + 4);
                    number(d.pane + row, x * pose.scale);
                    number(d.pane + row + 4, y * pose.scale);
                    number(d.pane + row + 12, read(d.pane + row + 12) + x * dx + y * dy);
                }
            }
        };
        if (gear)
            counter(root);
        else {
            // Embedded ItemIcon layouts are drawn recursively without another
            // layout submission. Visit only visible branches of the item owners.
            unsigned visited = 0;
            const auto walk = [&](auto&& self, U32 node, unsigned depth) -> void {
                if (!node || depth > 24 || ++visited > 512 ||
                    !(memory.Read(node + PaneField::Flags).value_or(0) & PaneField::Visible))
                    return;
                if (Named(memory, node, "icon_number")) {
                    counter(node);
                    return;
                }
                if (const U32 child = embedded.EmbeddedRoot(memory, node))
                    self(self, child, depth + 1);
                else
                    VisibleChildren(memory, node, [&](U32 child) { self(self, child, depth + 1); });
            };
            if (inventory) {
                // During the in/out tracks the page owns the button draws. Once
                // detached, the same buttons come through Begin individually.
                const U32 grid =
                    VisiblePath(memory, root, {items ? "item_set_pos_g" : "mask_set_pos_g"});
                VisibleChildren(memory, grid, [&](U32 slot) {
                    visited = 0;
                    walk(walk, slot, 0);
                });
                visited = 0;
                walk(walk, VisiblePath(memory, root, {"right_item_set_l"}), 0);
            } else
                walk(walk, root, 0);
        }
        for (const auto& edit : frame.writes)
            memory.Write(edit.address, edit.after);
    }
};
}
