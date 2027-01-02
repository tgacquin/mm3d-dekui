// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/notebook_prompt.h"
#include "mm3d/classic_owl_presentation.h"
#include <string_view>
#include "mm3d/ui_layout.h"

namespace MM3D::ClassicSaving {

struct OwlDraw {
    using U32 = std::uint32_t;
    NotebookPrompt::Hook scratch;
    std::vector<std::vector<NativeInventory::Hook::Write>> frames;

    template <class Memory>
    U32 Root(Memory& memory, U32 layout, U32 root, U32 sp, const OwlPresentation& prompt) {
        const U32 window = prompt.window;
        frames.emplace_back();
        auto& edits = frames.back();
        scratch.frames.emplace_back();
        auto& frame = scratch.frames.back();
        if (!enabled || !window || (layout != window && memory.Read(window + 0x358) != layout))
            return root;
        owl_draw_status.fetch_or(1);
        NativeInventory::Hook helper;
        std::vector<NativeInventory::Hook::Write> unused;
        std::vector<U32> nodes;
        if (!helper.Transform(memory, root, unused, nodes, {1, 0, 0, 1, 0, 0}))
            return root;
        auto stage = [&](U32 at, U32 value) {
            auto old = memory.Read(at);
            if (old)
                edits.push_back({at, *old, value});
        };
        const auto arrow = memory.Read(window + 0x318);
        U32 plate = 0;
        for (U32 node : nodes) {
            if (arrow && node == *arrow) {
                owl_draw_status.fetch_or(4);
                auto flags = memory.Read(node + PaneField::Flags);
                if (flags)
                    stage(node + PaneField::Flags, *flags & ~PaneField::Visible);
                stage(node + PaneField::Alpha, 0); // computed alpha, after native animation
            }
            auto geo = memory.Read(node + PaneField::Geometry);
            if (!geo || !NativeInventory::Pointer(*geo, TextField::Size))
                continue;
            auto type = memory.Read(*geo + 4);
            if (!type)
                continue;
            if ((*type & 65535) == 6 && !plate)
                plate = node;
            if ((*type & 65535) != 3)
                continue;
            auto font = memory.Read(*geo + TextField::Font),
                 glyphs = memory.Read(*geo + TextField::Glyphs),
                 count = memory.Read(*geo + TextField::GlyphCount),
                 visible = memory.Read(*geo + TextField::VisibleGlyphs);
            if (!font || !glyphs || !count || !visible)
                continue;
            *count = std::min(*count, *visible);
            if (*count < 4 || *count > 256)
                continue;
            // Match Unicode glyphs, not UTF-8 bytes (Spanish Sí has two glyphs).
            // Keep positions and glyph counts intact while flashing/hiding choices.
            const auto& labels = prompt.choice_glyphs;
            if (labels.empty() || *count < labels.size())
                continue;
            bool match = true;
            for (unsigned i = 0; i < labels.size() && match; ++i) {
                const auto expected = NotebookFont::Lookup(memory, *font, labels[i], 0);
                if (!expected) {
                    match = false;
                    break;
                }
                const U32 at = *glyphs + (*count - labels.size() + i) * TextField::GlyphBytes;
                for (unsigned word : {0u, 10u, 11u, 12u, 13u})
                    if (memory.Read(at + 4 * word) != expected->words[word])
                        match = false;
            }
            if (!match)
                continue;
            owl_draw_status.fetch_or(2);
            // Color indices address float RGBA entries at geometry+0x78.
            // Reserve an unused entry, leaving the question's red words intact.
            std::array<bool, 15> used{};
            for (U32 i = 0; i < *count; ++i) {
                auto color = memory.Read(*glyphs + i * TextField::GlyphBytes + 56);
                if (color && *color < used.size())
                    used[*color] = true;
            }
            int slot = 14;
            while (slot >= 0 && used[slot])
                --slot;
            if (slot >= 0) {
                const float brightness =
                    .70f + .30f * std::cos(float(prompt.frames % 36) * 6.2831853f / 36.f);
                const auto original_color =
                    memory.Read(*glyphs + (*count - labels.size()) * TextField::GlyphBytes + 56);
                std::array<float, 4> rgba{1, 1, 1, 1};
                bool valid = original_color.has_value();
                if (original_color && *original_color != 0xffffffffu) {
                    valid = *original_color < 15;
                    for (unsigned c = 0; c < 4 && valid; ++c) {
                        auto value = memory.Read(*geo + 0x78 + *original_color * 16 + c * 4);
                        if (!value) {
                            valid = false;
                            break;
                        }
                        rgba[c] = std::bit_cast<float>(*value);
                        valid = std::isfinite(rgba[c]);
                    }
                }

                // Dim the original choice color, preserving its hue and alpha.
                if (valid)
                    for (unsigned c = 0; c < 4; ++c)
                        stage(*geo + 0x78 + slot * 16 + c * 4,
                              std::bit_cast<U32>(rgba[c] * (c == 3 ? 1.f : brightness)));
                else
                    slot = -1;
            }
            for (unsigned i = 0; i < labels.size(); ++i) {
                const U32 glyph = *glyphs + (*count - labels.size() + i) * TextField::GlyphBytes;
                if (i >= prompt.yes_glyphs)
                    stage(glyph + 32, 0); // No: zero width, no reflow
                else if (slot >= 0)
                    stage(glyph + 56, U32(slot));
            }
        }
        for (auto e : edits)
            memory.Write(e.address, e.after);
        const float alpha = exit_world_alpha.load();
        if (layout != window || !plate || alpha <= 0)
            return root;
        constexpr U32 Size = 0x800, Node = 0x180, Geo = 0x2c0;
        if (sp < 0x102000 || (sp & 7))
            return root;
        const U32 base = sp - Size;
        for (U32 at = base - Size; at < sp; at += 4)
            if (!memory.Read(at))
                return root;
        std::array<U32, Size / 4> words{};
        auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        auto number = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        auto copy = [&](U32 at, U32 from, U32 size) {
            for (U32 n = 0; n < size; n += 4) {
                auto v = memory.Read(from + n);
                if (!v)
                    return false;
                put(at + n, *v);
            }
            return true;
        };
        if (!copy(0, root, PaneField::Size) || !copy(Node, plate, PaneField::Size))
            return root;
        auto geometry = memory.Read(plate + PaneField::Geometry);
        if (!geometry || !copy(Geo, *geometry, RectField::Size))
            return root;
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildCount, 2);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        // Native traversal visits children from last to first.
        put(PaneField::Size, root);
        put(0x144, base + Node);
        put(Node + PaneField::Children, 0);
        put(Node + PaneField::ChildCount, 0);
        put(Node + PaneField::ChildLayout, 0);
        put(Node + PaneField::ChildGroup, 0xffff);
        put(Node + PaneField::Geometry, base + Geo);
        put(Node + PaneField::Flags, 15);
        put(Node + 0xdc, words[(Node + 0xdc) / 4] & ~0xff00u);
        for (unsigned i = 0; i < 8; ++i)
            number(Node + PaneField::XX + i * 4, (i == 0 || i == 5) ? 1.f : 0.f);
        for (unsigned i = 0; i < 3; ++i)
            number(Node + PaneField::Red + i * 4, 0);
        number(Node + PaneField::Alpha, std::clamp(alpha, 0.f, 1.f));
        // Keep the type-6 sprite/vtable, but remove its optional texture.
        // The native emitter then selects its untextured color shader.
        put(Geo + 0x10, 0);
        put(Geo + 0xc, 0x00000100);
        put(Geo + 0x38, 0);
        number(Geo + RectField::X, -2048);
        number(Geo + RectField::Y, -2048);
        number(Geo + 0x1c, 0);
        number(Geo + RectField::Width, 4096);
        number(Geo + RectField::Height, 4096);
        for (unsigned c = 0; c < 16; ++c)
            number(Geo + 0x3c + c * 4, 1.f);
        for (U32 i = 0; i < words.size(); ++i)
            frame.writes.push_back({base + 4 * i, *memory.Read(base + 4 * i), words[i]});
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        owl_draw_status.fetch_or(8);
        if (alpha >= 1)
            exit_world_black_drawn = true;
        return base;
    }

    template <class Memory>
    U32 End(Memory& memory) {
        const auto sp = scratch.End(memory);
        if (!frames.empty()) {
            for (auto it = frames.back().rbegin(); it != frames.back().rend(); ++it)
                memory.Write(it->address, it->before);
            frames.pop_back();
        }
        return sp;
    }
};
} // namespace MM3D::ClassicSaving
