// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/notebook_prompt.h"
#include "mm3d/hud_appearance.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/ui_layout.h"

namespace MM3D::MagicBorder {

using namespace NativeInventory;
inline constexpr float MaxThickness = 8.f;

struct Options {
    bool enabled = true;
    float thickness = 1.18f, roundness = .53f, opacity = 1, softness = 0, x = 0, y = 0;
    std::array<float, 3> color{1, 1, 1};
    bool shadow_enabled = true;
    float shadow_x = 1.5f, shadow_y = 2, shadow_softness = 1, shadow_opacity = .6f;
};

inline Options options;
inline std::mutex options_mutex;

inline void Apply(const Options& o) {
    std::scoped_lock lock(options_mutex);
    options = o;
}

inline Options Snapshot() {
    std::scoped_lock lock(options_mutex);
    return options;
}

inline Options DrawStyle() {
    auto style = Snapshot();
    const float zoom = HudAdjustments::LayoutZoom();
    // Player adjustments leave the authored pixel width intact.
    style.thickness =
        std::min(MaxThickness, style.thickness * HudAdjustments::magic_border_scale.load()) * zoom;
    style.x *= zoom;
    style.y *= zoom;
    style.shadow_x *= zoom;
    style.shadow_y *= zoom;
    style.shadow_softness *= zoom;
    return style;
}

struct Hook {
    NotebookPrompt::Hook scratch;

    // Hud2 and the original TouchPanel each own a copy of the magic-use
    // animation. Set the native track rate so every magic user shares the
    // 300 ms cycle used by SariaUI, including with the native frame artwork.
    template <class Memory>
    static void SetPulseRate(Memory& memory, U32 layout) {
        const U32 resource = memory.Read(layout + 4).value_or(0);
        if (!Pointer(resource, 0x1c))
            return;
        const U32 count = memory.Read(resource + 0x10).value_or(0) >> 16;
        const U32 tracks = memory.Read(resource + 0x14).value_or(0);
        if (!count || count > 64 || !Pointer(tracks, count * 0x18))
            return;
        for (U32 i = 0; i < count; ++i) {
            const U32 anim = tracks + i * 0x18;
            if (memory.Read(anim + 0xc) == 30 && memory.Read(anim + 0x14) == 3 &&
                memory.Read(anim + 4) == std::bit_cast<U32>(30.f) &&
                DialogueScale::Name(memory, memory.Read(anim + 8).value_or(0), "magic_use_ani")) {
                memory.Write(anim + 4, std::bit_cast<U32>(100.f));
                return;
            }
        }
    }

    template <class Memory>
    U32 Root(Memory& memory, U32 layout, U32 sp) {
        scratch.frames.emplace_back();
        auto& frame = scratch.frames.back();
        const U32 root = layout + PaneField::RootOffset;
        const bool hud = LayoutNamed(memory, layout, "Hud2");
        if (hud || LayoutNamed(memory, layout, "TouchPanel"))
            SetPulseRate(memory, layout);
        if (!hud || !HudAppearance::renderer_active)
            return root;
        // Verified native mode5 stage: RGB replaces with previous/constant,
        // alpha multiplies previous alpha by texture alpha. Color word varies.
        if (memory.Read(0x6561ac) != std::optional<U32>(0x0e3f0eef) ||
            memory.Read(0x6561b0) != std::optional<U32>(0x804f00c8) ||
            memory.Read(0x6561b4) != std::optional<U32>(0) ||
            memory.Read(0x6561b8) != std::optional<U32>(0x10000))
            return root;
        const auto style = DrawStyle();
        const float rim = style.enabled && style.opacity > 0 ? style.thickness : 0.f;
        const bool shadow = style.shadow_enabled && style.shadow_opacity > 0;
        std::array<U32, 3> panes{};
        std::array<U32, 2> fills{};
        std::vector<U32> pending{root}, visited;
        while (!pending.empty()) {
            const U32 n = pending.back();
            pending.pop_back();
            if (!Pointer(n, PaneField::Size) || visited.size() > 512 ||
                std::find(visited.begin(), visited.end(), n) != visited.end())
                return root;
            visited.push_back(n);
            auto flags = memory.Read(n + PaneField::Flags), alpha = memory.Read(n + PaneField::Alpha);
            if (!flags || !alpha)
                return root;
            if (!(*flags & 1) || std::bit_cast<float>(*alpha) <= 0)
                continue;
            if (Named(memory, n, "gauge_pane"))
                fills[0] = n;
            if (Named(memory, n, "gauge_yellow_pane"))
                fills[1] = n;
            if (Named(memory, n, "gauge_base00"))
                panes[0] = n;
            if (Named(memory, n, "gauge_base01_pane"))
                panes[1] = n;
            if (Named(memory, n, "gauge_base02_pane"))
                panes[2] = n;
            auto list = memory.Read(n + 0x14), count = memory.Read(n + 0x18);
            if (!list || !count || *count > 256)
                return root;
            for (unsigned i = 0; i < *count; ++i) {
                auto child = memory.Read(*list + 4 * i);
                if (!child)
                    return root;
                if (*child)
                    pending.push_back(*child);
            }
        }
        if (!panes[0] || !panes[1] || !panes[2])
            return root;
        // Only these three native frame sprites are replaced. The game still
        // draws and animates its green and yellow fill at the original bounds.
        const auto f = [&](U32 at) -> std::optional<float> {
            auto v = memory.Read(at);
            if (!v)
                return {};
            float x = std::bit_cast<float>(*v);
            if (!std::isfinite(x))
                return {};
            return x;
        };
        const U32 src = panes[1];
        const auto geom = memory.Read(src + 0x28);
        if (!geom || !Pointer(*geom, RectField::Size) ||
            (memory.Read(*geom + 4).value_or(0) & 65535) != 6)
            return root;
        const U32 geometry = *geom;
        const auto tx = f(src + PaneField::TranslateX), ty = f(src + PaneField::TranslateY),
                   sx = f(src + PaneField::XX), sy = f(src + PaneField::YY);
        const auto x = f(geometry + RectField::X), y = f(geometry + RectField::Y),
                   w = f(geometry + RectField::Width);
        if (!tx || !ty || !sx || !sy || !x || !y || !w || *w <= 0 || *sx <= 0 || *sy <= 0 ||
            f(geometry + RectField::Height) != 9.f || f(src + PaneField::XY) != 0.f ||
            f(src + PaneField::YX) != 0.f)
            return root;

        // The center pane spans the full magic capacity, even during a drain.
        // In the HUD atlas the green and yellow strips occupy rows [2,7).
        // Keep one small gutter in HUD coordinates around that visible area.
        const float gutter = .5f * HudAdjustments::LayoutZoom();
        const float left = *tx + *sx * *x - gutter;
        const float right = *tx + *sx * (*x + *w) + gutter;
        const float top = *ty + *sy * (*y + 2.f) - gutter;
        const float height = *sy * 5.f + 2 * gutter;
        const auto alpha = f(src + PaneField::Alpha);
        if (!alpha || *alpha < 0 || *alpha > 1 || !(right > left) || !(height > 0))
            return root;

        constexpr U32 Size = 0x800;
        if (sp < 0x106000 || (sp & 7))
            return root;
        const U32 base = sp - Size;
        for (U32 at = base - Size; at < sp; at += 4)
            if (!memory.Read(at))
                return root;
        std::array<U32, Size / 4> words{};
        const auto put = [&](U32 at, U32 v) { words[at / 4] = v; };
        const auto number = [&](U32 at, float v) { put(at, std::bit_cast<U32>(v)); };
        const auto copy = [&](U32 at, U32 from, U32 bytes) {
            for (U32 i = 0; i < bytes; i += 4) {
                auto v = memory.Read(from + i);
                if (!v)
                    return false;
                put(at + i, *v);
            }
            return true;
        };
        if (!copy(0, root, PaneField::Size))
            return root;
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        unsigned children = 0;
        const auto add = [&](U32 node, float tag, float grow, float dx, float dy,
                             std::array<float, 3> color, float opacity) {
            const U32 geo = node + PaneField::Size;
            if (!copy(node, src, PaneField::Size) || !copy(geo, geometry, RectField::Size))
                return false;
            put(PaneField::Size + 4 * children++, base + node);
            put(node + PaneField::Geometry, base + geo);
            put(node + PaneField::Children, 0);
            put(node + PaneField::ChildCount, 0);
            put(node + PaneField::ChildLayout, 0);
            put(node + PaneField::ChildGroup, 0xffff);
            put(geo + 0xc, (words[(geo + 0xc) / 4] & ~0x03000000u) | 0x01000000u);
            for (unsigned c = 0; c < 3; ++c)
                number(node + PaneField::Red + 4 * c, color[c]);
            number(node + PaneField::Alpha, *alpha * opacity);
            number(node + PaneField::XX, 1);
            number(node + PaneField::YY, 1);
            number(node + PaneField::TranslateX, left - grow + dx);
            number(node + PaneField::TranslateY, top - grow + dy);
            number(geo + RectField::X, 0);
            number(geo + RectField::Y, 0);
            number(geo + RectField::Width, right - left + 2 * grow);
            number(geo + RectField::Height, height + 2 * grow);
            number(geo + 0x28, tag);
            number(geo + 0x2c, 0);
            number(geo + 0x30, 1);
            number(geo + 0x34, 1);
            return true;
        };

        // HUD sprites are queued front to back. The shadow follows the outer
        // silhouette, even with zero softness or a negative offset.
        const float dx = rim > 0 ? style.x : 0, dy = rim > 0 ? style.y : 0;
        if (rim > 0) {
            // Hud2.magic_use_ani pulses gauge_base from white to 64/255 and
            // back. Its resolved RGB reaches the frame pane before this draw.
            auto color = style.color;
            for (unsigned c = 0; c < color.size(); ++c) {
                const auto native = f(src + PaneField::Red + 4 * c);
                if (!native)
                    return root;
                color[c] *= std::clamp(*native, 0.f, 1.f);
            }
            if (!add(0x200, HudAppearance::RingTag, rim, dx, dy, color, style.opacity))
                return root;
        }
        put(PaneField::Size + 4 * children++, root);
        if (!add(0x400, HudAppearance::TrackTag, 0, 0, 0, {}, .7f))
            return root;
        if (shadow && !add(0x600, HudAppearance::ShadowTag, rim + style.shadow_softness,
                           dx + style.shadow_x, dy + style.shadow_y, {}, style.shadow_opacity))
            return root;
        put(PaneField::ChildCount, children);
        // Give the fill the same rounded clip as the track. Its original
        // position, animated width, tint, fade and texture remain game-owned.
        if (rim > 0 && style.roundness > 0)
            for (unsigned i = 0; i < fills.size(); ++i) {
                const U32 n = fills[i];
                if (!n)
                    continue;
                const auto g = memory.Read(n + PaneField::Geometry);
                if (!g || !Pointer(*g, RectField::Size) || f(*g + 0x28) != (i ? 476.f : 472.f) / 512 ||
                    f(*g + 0x2c) != 0.f || f(*g + 0x34) != 8.f / 256)
                    continue;
                const auto x = f(n + PaneField::TranslateX), y = f(n + PaneField::TranslateY),
                           sx = f(n + PaneField::XX), sy = f(n + PaneField::YY);
                const auto px = f(*g + 0x14), py = f(*g + 0x18), w = f(*g + 0x20), h = f(*g + 0x24);
                if (!x || !y || !sx || !sy || !px || !py || !w || !h || *sx <= 0 || *sy <= 0 ||
                    *w <= 0 || *h <= 0)
                    continue;
                const float u = (*x + *px * *sx - left) / (right - left),
                            v = (*y + *py * *sy - top) / height;
                const float du = *w * *sx / (right - left), dv = *h * *sy / height;
                // The transparent atlas rows can extend past the fitted track.
                if (u < -.1f || u + du > 1.1f || v < -.41f || v + dv > 1.21f)
                    continue;
                const std::array uv{(i ? -5.f : -2.f) + u, v, du, dv};
                for (unsigned c = 0; c < uv.size(); ++c) {
                    const U32 address = *g + 0x28 + c * 4;
                    frame.writes.push_back(
                        {address, *memory.Read(address), std::bit_cast<U32>(uv[c])});
                }
            }
        for (auto pane : panes)
            frame.writes.push_back({pane + PaneField::Alpha, *memory.Read(pane + PaneField::Alpha), 0});
        for (U32 i = 0; i < words.size(); ++i)
            frame.writes.push_back({base + i * 4, *memory.Read(base + i * 4), words[i]});
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        return base;
    }

    template <class Memory>
    U32 End(Memory& memory) {
        return scratch.End(memory);
    }
};
}
