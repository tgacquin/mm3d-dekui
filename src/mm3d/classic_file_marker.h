// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_saving.h"
#include "mm3d/native_file_select.h"
#include "mm3d/ocarina_prompt.h"
#include "mm3d/ui_layout.h"

namespace MM3D::ClassicSaving {

struct FileMarker {
    using U32 = std::uint32_t;
    NotebookPrompt::Hook scratch;

    // Read the detailed card's own file-number animation. Selection transition
    // players on FileSelect can remain bound at frame zero after completion;
    // their presence does not identify which file this card is displaying.
    template <class Memory>
    unsigned DetailSlot(Memory& memory, U32 layout) {
        auto players = memory.Read(layout + 0x14c), count = memory.Read(layout + 0x150);
        if (!players || !count || *count > 64 || !NativeInventory::Pointer(*players, *count * 4))
            return 3;
        for (unsigned i = 0; i < *count; ++i) {
            auto player = memory.Read(*players + i * 4);
            if (!player)
                continue;
            auto anim = memory.Read(*player + 0xc), time = memory.Read(*player + 0x10);
            if (!anim || !time)
                continue;
            auto name = memory.Read(*anim + 8);
            if (!name || !DialogueScale::Name(memory, *name, "switch_file_num_ani"))
                continue;
            const float frame = std::bit_cast<float>(*time);
            if (std::isfinite(frame) && frame >= 0 && frame <= 2 && frame == std::floor(frame))
                return unsigned(frame);
        }
        return 3;
    }

    // Native Hud.icon_sakasa_uta_pane: main resource15, (368,240,16,16).
    template <class Memory>
    U32 Root(Memory& memory, const NativeFileSelect::Hook& files, U32 layout, U32 content, U32 sp,
             unsigned mask, std::uint64_t time_us) {
        scratch.frames.emplace_back();
        auto& frame = scratch.frames.back();
        if (!enabled || !mask || !files.active)
            return content;
        const bool cards = layout == files.panel && files.pass == 3;
        const bool detail = layout == files.summary && files.pass < 4;
        if ((!cards && !detail) || files.stone_opacity == 0)
            return content;
        OcarinaPrompt::Hook resources;
        const U32 texture = resources.Parts(memory, 15);
        if (!texture)
            return content;
        NativeInventory::Hook helper;

        struct Entry {
            U32 name, icon, geo;
            float x, y;
        };

        std::vector<Entry> entries;
        auto collect = [&](U32 card) {
            std::vector<NativeInventory::Hook::Write> unused;
            std::vector<U32> nodes;
            if (!helper.Transform(memory, card + 8, unused, nodes, {1, 0, 0, 1, 0, 0}))
                return;
            U32 name = 0, icon = 0, geo = 0;
            for (U32 n : nodes) {
                auto g = memory.Read(n + PaneField::Geometry);
                if (!g || !*g)
                    continue;
                auto type = memory.Read(*g + 4);
                if (!type)
                    continue;
                if ((*type & 65535) == 3 && NativeInventory::Named(memory, n, "name"))
                    name = n;
                if ((*type & 65535) == 6 && !icon) {
                    icon = n;
                    geo = *g;
                }
            }
            if (!name || !icon)
                return;
            auto g = memory.Read(name + PaneField::Geometry),
                 flags = memory.Read(name + PaneField::Flags),
                 alpha = memory.Read(name + PaneField::Alpha);
            if (!g || !flags || !(*flags & 1) || !alpha || std::bit_cast<float>(*alpha) <= 0)
                return;
            auto glyphs = memory.Read(*g + TextField::Glyphs),
                 count = memory.Read(*g + TextField::GlyphCount),
                 visible = memory.Read(*g + TextField::VisibleGlyphs);
            if (!glyphs || !count || !visible)
                return;
            const U32 n = std::min(*count, *visible);
            if (!n || n > 16)
                return;
            const auto body = Region::active_title.load(std::memory_order_relaxed) == Region::Japan
                                  ? HDFont::JapaneseBody
                                  : HDFont::Latin;
            float right = -1e6f, flag_y = 1e6f;
            for (U32 i = 0; i < n; ++i) {
                auto x = memory.Read(*glyphs + i * TextField::GlyphBytes + 20),
                     y = memory.Read(*glyphs + i * TextField::GlyphBytes + 24),
                     w = memory.Read(*glyphs + i * TextField::GlyphBytes + 32);
                if (!x || !y || !w)
                    return;
                float px = std::bit_cast<float>(*x), py = std::bit_cast<float>(*y),
                      width = std::bit_cast<float>(*w);
                if (!std::isfinite(px) || !std::isfinite(py) || !std::isfinite(width))
                    return;
                float anchor = py - 3.f;
                if (memory.Read(*glyphs + i * TextField::GlyphBytes + 12) == body.width) {
                    auto h = memory.Read(*glyphs + i * TextField::GlyphBytes + 36);
                    if (!h)
                        return;
                    const float height = std::bit_cast<float>(*h);
                    if (!(height > 0 && height <= 160))
                        return;
                    // The outline expands the name quad around its center.
                    // Ink sits ~0.5 above center. Flag and glow center at y=9.5.
                    anchor = py + height * .5f - .5f - 9.5f;
                }
                right = std::max(right, px + width);
                flag_y = std::min(flag_y, anchor);
            }
            entries.push_back({name, icon, geo, right + 4, flag_y});
        };
        if (cards) {
            auto list = memory.Read(layout + 0x154), count = memory.Read(layout + 0x158);
            if (!list || !count || *count > 512)
                return content;
            constexpr const char* names[] = {"plate_x_n", "plate_y_n", "plate_z_n"};
            for (U32 i = 0; i < *count; ++i) {
                auto node = memory.Read(*list + i * 4);
                if (!node)
                    continue;
                if (NativeInventory::Named(memory, *node, "null_plate_g")) {
                    auto flags = memory.Read(*node + PaneField::Flags);
                    if (!flags || !(*flags & 1))
                        return content;
                }
                for (unsigned slot = 0; slot < 3; ++slot)
                    if ((mask & (1u << slot)) &&
                        NativeInventory::Named(memory, *node, names[slot])) {
                        auto card = memory.Read(*node + PaneField::ChildLayout);
                        if (card && NativeInventory::LayoutNamed(memory, *card, "FilePlate"))
                            collect(*card);
                    }
            }
        } else {
            const unsigned slot = DetailSlot(memory, layout);
            if (slot < 3 && (mask & (1u << slot)))
                collect(layout);
        }
        if (entries.empty() || entries.size() > 3)
            return content;
        constexpr U32 Size = 0x1000;
        if (sp < 0x104000 || (sp & 7))
            return content;
        const U32 base = sp - Size;
        for (U32 at = base - Size; at < sp; at += 4)
            if (!memory.Read(at))
                return content;
        std::array<U32, Size / 4> words{};
        auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        auto f = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        auto copy = [&](U32 at, U32 from, U32 size) {
            for (U32 i = 0; i < size; i += 4) {
                auto v = memory.Read(from + i);
                if (!v)
                    return false;
                put(at + i, *v);
            }
            return true;
        };
        if (!copy(0, content, PaneField::Size))
            return content;
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildCount, entries.size() * 2 + 1);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        put(PaneField::Size + entries.size() * 8, content);
        const float pulse = .5f + .5f * std::cos(float(time_us % 1200000) * 6.2831853f / 1200000.f);
        for (unsigned i = 0; i < entries.size(); ++i)
            for (unsigned layer = 0; layer < 2; ++layer) {
                const bool glow = layer == 1;
                const auto e = entries[i];
                const U32 node = 0x180 + (i * 2 + layer) * 0x200, geo = node + PaneField::Size;
                if (!copy(node, e.name, PaneField::Size) || !copy(geo, e.geo, RectField::Size))
                    return content;
                // Reverse native traversal: steady flag first, glow over it.
                put(PaneField::Size + (i * 2 + (glow ? 0 : 1)) * 4, base + node);
                put(node + PaneField::Geometry, base + geo);
                put(node + PaneField::Children, 0);
                put(node + PaneField::ChildCount, 0);
                put(node + PaneField::ChildLayout, 0);
                put(node + PaneField::ChildGroup, 0xffff);
                put(node + 0xdc, words[(node + 0xdc) / 4] & ~0xff00u);
                for (unsigned c = 0; c < 6; ++c)
                    f(node + PaneField::UvTransform + c * 4, (c == 0 || c == 4) ? 1.f : 0.f);
                // Neutral modulation preserves the original atlas colors.
                for (unsigned c = 0; c < 3; ++c)
                    f(node + PaneField::Red + c * 4, 1.f);
                if (glow)
                    f(node + PaneField::Alpha,
                      std::bit_cast<float>(words[(node + PaneField::Alpha) / 4]) * pulse);
                put(geo + 0xc, 0x00010101);
                put(geo + 0x10, texture);
                f(geo + RectField::X, e.x - (glow ? 1.f : 0.f));
                f(geo + RectField::Y, e.y);
                f(geo + 0x1c, 0);
                f(geo + RectField::Width, glow ? 18.f : 16.f);
                f(geo + RectField::Height, 16);
                f(geo + 0x28, (glow ? 344.f : 368.f) / 512);
                f(geo + 0x2c, 240.f / 256);
                f(geo + 0x30, (glow ? 18.f : 16.f) / 512);
                f(geo + 0x34, 16.f / 256);
                put(geo + 0x38, 0);
                for (unsigned c = 0; c < 16; ++c)
                    f(geo + 0x3c + c * 4, 1);
            }
        for (U32 i = 0; i < words.size(); ++i)
            frame.writes.push_back({base + 4 * i, *memory.Read(base + 4 * i), words[i]});
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        return base;
    }
};
}
