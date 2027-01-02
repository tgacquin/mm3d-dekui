// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/notebook_prompt.h"
#include "mm3d/ui_layout.h"

namespace MM3D::SongPanel {

using namespace NativeInventory;

struct Hook {
    NotebookPrompt::Hook scratch;

    template <class Memory>
    U32 Source(Memory& memory, U32 layout) {
        const auto all = scratch.Child(memory, layout + 8, "all");
        const auto staff = scratch.Child(memory, all, "four_line_staff_g");
        const auto pane = scratch.Child(memory, staff, "four_line_staff_pane02");
        const auto geo = memory.Read(pane + PaneField::Geometry);
        if (!pane || !geo || !Pointer(*geo, RectField::Size) ||
            memory.Read(*geo + 4).value_or(0) % 65536 != 6)
            return 0;
        // Retail right cap: 44x86, with a plain strip at its far right.
        for (auto [off, v] : {std::pair{0x20u, 44.f}, std::pair{0x24u, 86.f}})
            if (memory.Read(*geo + off) != std::optional<U32>(std::bit_cast<U32>(v)))
                return 0;
        return pane;
    }

    template <class Memory>
    U32 Root(Memory& memory, U32 layout, U32 content, U32 stack_pointer, float x, float y,
             float width, float height, float opacity, float darkness = 0.f,
             std::array<float, 3> color = {1.f, 1.f, 1.f}, float color_opacity = 0.f) {
        scratch.frames.emplace_back();
        auto& frame = scratch.frames.back();
        const auto source = Source(memory, layout);
        if (!source)
            return content;
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(width) ||
            !std::isfinite(height) || width <= 0 || height <= 0 || !std::isfinite(opacity) ||
            opacity <= 0 || opacity > 1)
            return content;
        if (!std::isfinite(darkness) || darkness < 0 || darkness > 1)
            return content;
        if (!std::isfinite(color_opacity) || color_opacity < 0 || color_opacity > 1)
            return content;
        for (float c : color)
            if (!std::isfinite(c) || c < 0 || c > 1)
                return content;
        const U32 geo = *memory.Read(source + PaneField::Geometry);
        std::array<float, 4> uv{};
        for (unsigned i = 0; i < 4; ++i) {
            auto v = memory.Read(geo + 0x28 + i * 4);
            if (!v)
                return content;
            uv[i] = std::bit_cast<float>(*v);
            if (!std::isfinite(uv[i]))
                return content;
        }
        if (uv[2] <= 0 || uv[3] <= 0)
            return content;
        constexpr U32 Size = 0x1600;
        if (stack_pointer < 0x104000 || (stack_pointer & 7))
            return content;
        const U32 base = stack_pointer - Size;
        for (U32 at = base - Size; at < stack_pointer; at += 4)
            if (!memory.Read(at))
                return content;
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
        if (!copy(0, layout + PaneField::RootOffset, PaneField::Size))
            return content;
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildCount, 4);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        put(PaneField::Size, content);
        // Three full-height strips, with no top/bottom border or corners.
        // Mirror the right edge for the left;
        // use only the last 12 pixels, excluding all staff/clef artwork.
        const float pixel_u = uv[2] / 44, pixel_v = uv[3] / 86;
        const float border = std::min(3.f, std::min(width, height) / 4);
        const float xs[]{x, x + border, x + width - border, x + width};
        const float us[]{uv[0] + uv[2], uv[0] + uv[2] - 12 * pixel_u, uv[0] + uv[2] - 8 * pixel_u};
        const float uw[]{-8 * pixel_u, 4 * pixel_u, 8 * pixel_u};
        for (unsigned col = 0; col < 3; ++col) {
            const unsigned i = col;
            const U32 n = 0x200 + i * 0x200, g = n + PaneField::Size;
            if (!copy(n, source, PaneField::Size) || !copy(g, geo, RectField::Size))
                return content;
            put(0x144 + i * 4, base + n);
            put(n + PaneField::Children, 0);
            put(n + PaneField::ChildCount, 0);
            put(n + PaneField::ChildLayout, 0);
            put(n + PaneField::ChildGroup, 0xffff);
            put(n + PaneField::Geometry, base + g);
            put(n + PaneField::Flags, 15);
            put(n + 0xdc, words[(n + 0xdc) / 4] & ~0xff00u);
            for (unsigned j = 0; j < 8; ++j)
                f(n + PaneField::XX + j * 4, (j == 0 || j == 5) ? 1.f : 0.f);
            for (unsigned j = 0; j < 6; ++j)
                f(n + PaneField::UvTransform + j * 4, (j == 0 || j == 4) ? 1.f : 0.f);
            for (unsigned j = 0; j < 3; ++j)
                f(n + PaneField::Red + j * 4, 1);
            f(n + PaneField::Alpha, opacity);
            f(g + 0x14, xs[col]);
            f(g + 0x18, y);
            f(g + 0x20, xs[col + 1] - xs[col]);
            f(g + 0x24, height);
            f(g + 0x28, us[col]);
            f(g + 0x2c, uv[1] + 16 * pixel_v);
            f(g + 0x30, uw[col]);
            f(g + 0x34, pixel_v);
        }
        if (darkness > 0) {
            // Black backing behind the textured panel: darkens the visible
            // world through its transparent fill without tinting the border.
            constexpr U32 n = 0x800, g = n + PaneField::Size;
            for (U32 j = 0; j < PaneField::Size; j += 4)
                put(n + j, words[(0x200 + j) / 4]);
            for (U32 j = 0; j < RectField::Size; j += 4)
                put(g + j, words[(0x340 + j) / 4]);
            put(PaneField::ChildCount, 5);
            put(0x150, base + n);
            put(n + PaneField::Geometry, base + g);
            for (unsigned c = 0; c < 3; ++c)
                f(n + PaneField::Red + c * 4, 0);
            f(n + PaneField::Alpha, opacity * darkness);
            put(g + 0xc, 0x100);
            put(g + 0x10, 0);
            put(g + 0x38, 0);
            f(g + 0x14, x);
            f(g + 0x18, y);
            f(g + 0x20, width);
            f(g + 0x24, height);
            for (unsigned c = 0; c < 16; ++c)
                f(g + 0x3c + c * 4, 1);
        }
        if (color_opacity > 0) {
            // Native children draw back-to-front. Insert after content so this
            // overlays the panel fill, beneath song stones/text and inside edges.
            constexpr U32 n = 0xa00, g = n + PaneField::Size;
            for (U32 j = 0; j < PaneField::Size; j += 4)
                put(n + j, words[(0x200 + j) / 4]);
            for (U32 j = 0; j < RectField::Size; j += 4)
                put(g + j, words[(0x340 + j) / 4]);
            const U32 count = words[0x18 / 4];
            for (U32 i = count; i > 1; --i)
                put(PaneField::Size + i * 4, words[(PaneField::Size + (i - 1) * 4) / 4]);
            put(0x144, base + n);
            put(PaneField::ChildCount, count + 1);
            put(n + PaneField::Geometry, base + g);
            for (unsigned c = 0; c < 3; ++c)
                f(n + PaneField::Red + c * 4, color[c]);
            f(n + PaneField::Alpha, opacity * color_opacity);
            put(g + 0xc, 0x100);
            put(g + 0x10, 0);
            put(g + 0x38, 0);
            f(g + 0x14, x + border);
            f(g + 0x18, y);
            f(g + 0x20, width - 2 * border);
            f(g + 0x24, height);
            for (unsigned c = 0; c < 16; ++c)
                f(g + 0x3c + c * 4, 1);
        }
        for (U32 i = 0; i < words.size(); ++i)
            frame.writes.push_back({base + 4 * i, *memory.Read(base + 4 * i), words[i]});
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = stack_pointer;
        return base;
    }
};
}
