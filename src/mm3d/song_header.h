// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/notebook_prompt.h"
#include "mm3d/ui_layout.h"

namespace MM3D::SongHeader {

using namespace NativeInventory;

struct Hook {
    NotebookPrompt::Hook scratch;
    U32 source_layout = 0;

    template <class Memory>
    U32 Root(Memory& memory, U32 layout, U32 content, U32 sp, float x, float y, float width,
             float height, float opacity) {
        scratch.frames.emplace_back();
        auto& frame = scratch.frames.back();
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(width) ||
            !std::isfinite(height) || width <= 0 || height <= 0 || !std::isfinite(opacity) ||
            opacity <= 0 || opacity > 1)
            return content;
        if (!LayoutNamed(memory, source_layout, "MenuOcarina"))
            return content;
        const U32 all = scratch.Child(memory, source_layout + 8, "all");
        const U32 message = scratch.Child(memory, all, "message_g");
        const U32 text_group = scratch.Child(memory, message, "e_message_pane_g");
        const U32 text = scratch.Child(memory, text_group, "e_message_pane");
        const auto tg_opt = memory.Read(text + PaneField::Geometry);
        if (!text || !tg_opt || !Pointer(*tg_opt, TextField::Size) || !memory.Read(*tg_opt + 4) ||
            (*memory.Read(*tg_opt + 4) & 65535) != 3)
            return content;
        const U32 tg = *tg_opt;
        auto font = memory.Read(tg + 0x28);
        if (!font)
            return content;
        const auto label = PromptText::Codes(PromptText::Get(memory, "Songs"));
        if (label.empty() || label.size() > 14)
            return content;
        std::vector<NotebookFont::Glyph> glyphs(label.size());
        float pen = 0, glyph_height = 0;
        unsigned character = 0;
        for (char32_t c : label) {
            auto g = NotebookFont::Lookup(memory, *font, c, pen);
            if (!g)
                return content;
            glyphs[character++] = *g;
            pen += g->advance;
            glyph_height = std::bit_cast<float>(g->words[9]);
        }

        struct Pane {
            U32 node, geometry;
            float x, y, w, h;
        };

        std::array<Pane, 3> panes{};
        float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
        unsigned index = 0;
        // Reuse all three original decorated banner panes, including their
        // texture, UVs, vertex colors and native layer order. No drawn substitute.
        for (const char* name : {"bb_message_pane02", "bb_message_pane01", "bb_message_pane00"}) {
            const U32 n = scratch.Child(memory, message, name);
            auto geo = memory.Read(n + PaneField::Geometry);
            if (!n || !geo || !Pointer(*geo, RectField::Size) || !memory.Read(*geo + 4) ||
                (*memory.Read(*geo + 4) & 65535) != 6)
                return content;
            Pane p{n, *geo};
            float* values[]{&p.x, &p.y, &p.w, &p.h};
            for (unsigned i = 0; i < 4; ++i) {
                auto v = memory.Read(*geo + (i < 2 ? 0x14 + i * 4 : 0x20 + (i - 2) * 4));
                if (!v)
                    return content;
                *values[i] = std::bit_cast<float>(*v);
                if (!std::isfinite(*values[i]))
                    return content;
            }
            if (p.w <= 0 || p.h <= 0)
                return content;
            left = std::min(left, p.x);
            top = std::min(top, p.y);
            right = std::max(right, p.x + p.w);
            bottom = std::max(bottom, p.y + p.h);
            panes[index++] = p;
        }
        if (!std::isfinite(glyph_height) || glyph_height <= 0 || pen <= 0 || right <= left ||
            bottom <= top)
            return content;
        constexpr U32 Size = 0x1c00, Text = 0x1400, TextGeo = 0x1540, Glyphs = 0x1880;
        if (sp < 0x104000 || (sp & 7))
            return content;
        const U32 base = sp - Size;
        for (U32 at = base - Size; at < sp; at += 4)
            if (!memory.Read(at))
                return content;
        std::array<U32, Size / 4> words{};
        const auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        const auto f = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        const auto copy = [&](U32 at, U32 from, U32 count) {
            for (U32 i = 0; i < count; i += 4) {
                auto v = memory.Read(from + i);
                if (!v)
                    return false;
                put(at + i, *v);
            }
            return true;
        };
        const auto node = [&](U32 at, U32 geo, float dx, float dy, float scale) {
            put(at + PaneField::Children, 0);
            put(at + PaneField::ChildCount, 0);
            put(at + PaneField::ChildLayout, 0);
            put(at + PaneField::ChildGroup, 0xffff);
            put(at + PaneField::Geometry, geo);
            put(at + PaneField::Flags, 15);
            put(at + 0xdc, words[(at + 0xdc) / 4] & ~0xff00u);
            for (unsigned i = 0; i < 8; ++i)
                f(at + PaneField::XX + i * 4, (i == 0 || i == 5) ? scale : 0);
            f(at + PaneField::TranslateX, dx);
            f(at + PaneField::TranslateY, dy);
            for (unsigned i = 0; i < 6; ++i)
                f(at + PaneField::UvTransform + i * 4, (i == 0 || i == 4) ? 1 : 0);
            for (unsigned i = 0; i < 3; ++i)
                f(at + PaneField::Red + i * 4, 1);
            f(at + PaneField::Alpha, opacity);
        };
        if (!copy(0, layout + PaneField::RootOffset, PaneField::Size))
            return content;
        node(0, 0, 0, 0, 1);
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildCount, 5);
        put(PaneField::Size, content);
        const float sx = width / (right - left), sy = height / (bottom - top);
        for (unsigned i = 0; i < panes.size(); ++i) {
            const U32 n = 0x200 + i * 0x200, g = n + PaneField::Size;
            const auto& source = panes[i];
            if (!copy(n, source.node, PaneField::Size) || !copy(g, source.geometry, RectField::Size))
                return content;
            put(0x148 + i * 4, base + n);
            node(n, base + g, x - left * sx, y - top * sy, 1);
            f(n + PaneField::XX, sx);
            f(n + PaneField::YY, sy);
            for (unsigned c = 0; c < 3; ++c) {
                auto color = memory.Read(source.node + PaneField::Red + c * 4);
                if (!color)
                    return content;
                put(n + PaneField::Red + c * 4, *color);
            }
        }
        if (!copy(Text, text, PaneField::Size) || !copy(TextGeo, tg, TextField::Size))
            return content;
        const float scale = std::min(height * .5f / glyph_height, (width * .9f) / pen);
        node(Text, base + TextGeo, x + (width - pen * scale) / 2,
             y + (height - glyph_height * scale) / 2, scale);
        // Native message_g visits text before the three background panes.
        // Preserve that order for its depth-tested glyph/background rendering.
        put(0x144, base + Text);
        f(TextGeo + 0x34, 0);
        f(TextGeo + 0x38, 0);
        put(TextGeo + 0x118, words[(TextGeo + 0x118) / 4] & ~0xff00u);
        put(TextGeo + TextField::Glyphs, base + Glyphs);
        for (U32 off : {TextField::GlyphCount, TextField::MiddleCount, TextField::VisibleGlyphs})
            put(TextGeo + off, glyphs.size());
        // The source prompt can retain a dim default text color when hidden.
        // Select an explicit white palette entry; node alpha still follows the list.
        for (unsigned c = 0; c < 4; ++c)
            f(TextGeo + 0x78 + c * 4, 1.f);
        for (unsigned i = 0; i < glyphs.size(); ++i) {
            glyphs[i].words[14] = 0;
            for (unsigned j = 0; j < 15; ++j)
                put(Glyphs + i * TextField::GlyphBytes + j * 4, glyphs[i].words[j]);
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
