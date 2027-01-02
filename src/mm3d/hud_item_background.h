// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/double_time.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/ui_layout.h"

namespace MM3D::HudItemBackground {

using namespace NativeInventory;

struct Hook {
    DoubleTime::Hook helper;
    NotebookPrompt::Hook scratch;

    // 0x59a8a4 reads the Y/X/I/II assignments, and 0x1ae704..0x1ae7c8
    // selects alpha 128 for buttons disabled by the current form. Limit
    // resolved opacity only during this draw, including embedded circles.
    template <class Memory>
    void DimEmpty(Memory& memory, NotebookPrompt::Hook::Frame& frame, U32 all, U32 group) {
        constexpr float disabled = 128.f / 255.f;
        const auto opacity = [&](U32 node) {
            return std::bit_cast<float>(memory.Read(node + PaneField::Alpha).value_or(0));
        };
        const float parent = opacity(all), current = opacity(group);
        const float target = parent * disabled;
        if (!(parent > 0.f && parent <= 1.f && current > target && current <= 1.f))
            return;
        const float factor = target / current;
        std::vector<NativeInventory::Hook::Write> unused;
        std::vector<U32> panes;
        if (!helper.helper.helper.Transform(memory, group, unused, panes, {1, 0, 0, 1, 0, 0}))
            return;
        for (U32 pane : panes) {
            const float alpha = opacity(pane);
            if (alpha > 0.f && alpha <= 1.f)
                frame.writes.push_back({pane + PaneField::Alpha, std::bit_cast<U32>(alpha),
                                        std::bit_cast<U32>(alpha * factor)});
        }
    }

    // Replace only the four item-slot background instances. ItemIconBase can
    // also be used by the real B button, so matching that layout alone is unsafe.
    template <class Memory>
    U32 Root(Memory& memory, U32 layout, U32 content, U32 sp) {
        const bool nested = std::any_of(scratch.frames.begin(), scratch.frames.end(),
                                        [](const auto& f) { return !f.writes.empty(); });
        scratch.frames.emplace_back();
        auto& frame = scratch.frames.back();
        if (nested)
            return content;
        U32 root = 0;
        if (LayoutNamed(memory, layout, "HudItemIconSet"))
            root = layout + PaneField::RootOffset;
        else if (LayoutNamed(memory, layout, "Hud2")) {
            const auto all = scratch.Child(memory, layout + 8, "all");
            const auto group = scratch.Child(memory, all, "item_button_g");
            const auto set = scratch.Child(memory, group, "item_icon_set");
            if (set)
                root = helper.EmbeddedRoot(memory, set);
        }
        if (!root)
            return content;
        const auto all = scratch.Child(memory, root, "all");
        if (!all)
            return content;
        constexpr std::array<const char*, 4> groups{"icon_item_x_g", "icon_item_y_g",
                                                    "icon_item_1_g", "icon_item_2_g"};
        constexpr std::array<const char*, 4> bases{"icon_x_base", "icon_y_base", "icon_1_base",
                                                   "icon_2_base"};
        constexpr std::array<const char*, 4> items{"icon_x_btn", "icon_y_btn", "icon_c_btn01",
                                                   "icon_c_btn03"};
        constexpr std::array<const char*, 4> labels{"disp_x_pane", "disp_y_pane", "disp_1_pane",
                                                    "disp_2_pane"};
        // Follow the assigned slot even when controls swap its screen position.
        constexpr std::array<U32, 4> offsets{0x154, 0x153, 0x155, 0x156};
        // The guest visits children in reverse order. Submit circle, item, then
        // glyph; use the opposite side of the native item/glyph depth separation.
        for (unsigned i = 0; i < groups.size(); ++i) {
            const U32 group = scratch.Child(memory, all, groups[i]);
            const U32 list = memory.Read(group + PaneField::Children).value_or(0);
            if (memory.Read(group + PaneField::ChildCount) != 3 || !Pointer(list, 12))
                continue;
            const U32 item = memory.Read(list).value_or(0),
                      glyph = memory.Read(list + 4).value_or(0);
            if (!Named(memory, item, items[i]) || !Named(memory, glyph, labels[i]) ||
                !Named(memory, memory.Read(list + 8).value_or(0), bases[i]))
                continue;
            const U32 offset = offsets[i];
            const auto assigned = memory.Read(GuestAddress::ActiveSave + (offset & ~3u));
            if (assigned && ((*assigned >> ((offset & 3) * 8)) & 255) == 0xff)
                DimEmpty(memory, frame, all, group);
            frame.writes.push_back({list, item, glyph});
            frame.writes.push_back({list + 4, glyph, item});
            const auto a = memory.Read(item + 0x10c), b = memory.Read(glyph + 0x10c);
            if (a && b) {
                const float z = std::bit_cast<float>(*a), old = std::bit_cast<float>(*b);
                if (std::isfinite(z) && std::isfinite(old) && z > old)
                    frame.writes.push_back({glyph + 0x10c, *b, std::bit_cast<U32>(z + (z - old))});
            }
        }
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        if (!HudAdjustments::mirror_item_buttons.load())
            return content;
        constexpr U32 Size = 0x1200;
        if (sp < 0x100000 + Size * 2 || (sp & 7))
            return content;
        const U32 base = sp - Size;
        for (U32 at = base - Size; at < sp; at += 4)
            if (!memory.Read(at))
                return content;
        std::array<U32, Size / 4> words{};
        std::vector<NativeInventory::Hook::Write> links;
        std::array<U32, 4> owners{};
        const auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        const auto number = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        const auto copy = [&](U32 to, U32 from, U32 size) {
            for (U32 i = 0; i < size; i += 4) {
                auto v = memory.Read(from + i);
                if (!v)
                    return false;
                put(to + i, *v);
            }
            return true;
        };
        if (!copy(0, content, PaneField::Size))
            return content;
        for (unsigned i = 0; i < 4; ++i) {
            const auto group = scratch.Child(memory, all, groups[i]);
            const auto instance = scratch.Child(memory, group, bases[i]);
            const auto owner = helper.EmbeddedRoot(memory, instance);
            const auto pane = scratch.Child(memory, owner, "bb00_ybtn");
            if (!pane || memory.Read(owner + 0x18) != std::optional<U32>(1))
                return content;
            if (std::find(owners.begin(), owners.end(), owner) != owners.end())
                return content;
            owners[i] = owner;
            const auto geometry = memory.Read(pane + PaneField::Geometry),
                       children = memory.Read(owner + 0x14);
            if (!geometry || !children || !Pointer(*geometry, RectField::Size) ||
                (memory.Read(*geometry + 4).value_or(0) & 65535) != 6)
                return content;
            const auto read = [&](U32 offset) -> std::optional<float> {
                auto v = memory.Read(*geometry + offset);
                if (!v)
                    return {};
                const float n = std::bit_cast<float>(*v);
                return std::isfinite(n) ? std::optional<float>(n) : std::nullopt;
            };
            const auto y = read(0x18), height = read(0x24), v = read(0x2c), dv = read(0x34);
            if (!y || !height || !v || !dv || *height <= 0 || *height > 512 || *dv == 0 ||
                std::abs(*dv) > 1)
                return content;
            const U32 block = 0x180 + i * 0x400;
            for (unsigned half = 0; half < 2; ++half) {
                const U32 node = block + 0x10 + half * 0x200, geo = node + PaneField::Size;
                if (!copy(node, pane, PaneField::Size) || !copy(geo, *geometry, RectField::Size))
                    return content;
                put(block + half * 4, base + node);
                put(node + PaneField::Geometry, base + geo);
                put(node + PaneField::Children, 0);
                put(node + PaneField::ChildCount, 0);
                put(node + PaneField::ChildLayout, 0);
                put(node + PaneField::ChildGroup, 0xffff);
                // Keep the original world matrix, tint, opacity and texture.
                // Top: bottom edge -> middle. Bottom: middle -> bottom edge.
                // Both halves meet exactly, with no stretch or changed bounds.
                number(geo + RectField::Y, *y + half * *height * .5f);
                number(geo + RectField::Height, *height * .5f);
                number(geo + 0x2c, *v + *dv * (half ? .5f : 1.f));
                number(geo + 0x34, *dv * (half ? .5f : -.5f));
            }
            links.push_back({owner + 0x14, *children, base + block});
            links.push_back({owner + 0x18, 1, 2});
        }

        // Commit only after all four instances and the entire scratch area are
        // valid. Neither shared atlas data nor the native geometry is edited.
        for (U32 i = 0; i < words.size(); ++i)
            frame.writes.push_back({base + i * 4, *memory.Read(base + i * 4), words[i]});
        frame.writes.insert(frame.writes.end(), links.begin(), links.end());
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        return base;
    }
};
}
