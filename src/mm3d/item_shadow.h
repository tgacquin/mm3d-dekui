// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/hud_appearance.h"
#include "mm3d/notebook_prompt.h"

namespace MM3D::ItemShadow {

using namespace NativeInventory;

struct Options {
    bool enabled = true;
    float x = 2.1f, y = 1.2f, blur = .3f, strength = 1.f;
};

struct CarrotOptions {
    bool enabled = true;
    float x = 1.5f, y = 1.4f, opacity = .4f;
};

inline CarrotOptions carrot_options;
inline Options options;
inline std::mutex mutex;

inline void Apply(const Options& value) {
    std::scoped_lock lock(mutex);
    options = value;
}

inline void ApplyCarrots(const CarrotOptions& value) {
    std::scoped_lock lock(mutex);
    carrot_options = value;
}

inline Options Get() {
    std::scoped_lock lock(mutex);
    return options;
}

constexpr float UVTag = 128.f;

enum Icon : unsigned { Rupee, Key, Count };

constexpr bool MatchesCell(Icon icon, float width, float height) {
    const float pixels = icon == Key ? 24.f : 18.f;
    return width == pixels / 512 && height == pixels / 256;
}

struct Hook {
    NotebookPrompt::Hook scratch;

    template <class Memory>
    U32 Root(Memory& memory, U32 layout, U32 content, U32 sp) {
        scratch.frames.emplace_back();
        if (!HudAppearance::renderer_active || !LayoutNamed(memory, layout, "Hud2"))
            return content;
        Options style;
        CarrotOptions carrot;
        {
            std::scoped_lock lock(mutex);
            style = options;
            carrot = carrot_options;
        }
        if (!(style.enabled && style.strength > 0) && !(carrot.enabled && carrot.opacity > 0))
            return content;
        const U32 group = VisiblePath(memory, layout + 8, {"all", "non_essential_g"});
        if (!group)
            return content;
        const auto counter = [&](const char* row_name, const char* icon_name,
                                 const char* pane_name) -> U32 {
            const U32 row = VisiblePath(memory, group, {row_name});
            if (!row || !(std::bit_cast<float>(memory.Read(row + 0x134).value_or(0)) > 0))
                return 0;
            return VisiblePath(memory, row, {icon_name, pane_name});
        };

        // key_change_anim shifts the key pane's resolved U by -24/512 for the
        // Skulltula token. Cloning the pane retains that transform for the shadow.
        constexpr unsigned MaxPanes = Count + 6 * 2;
        std::array<U32, MaxPanes> panes{};
        if (style.enabled && style.strength > 0) {
            panes[Rupee] = counter("rupee_g", "icon_rupy", "icon_rupy_pane");
            panes[Key] = counter("key_g", "icon_key", "icon_key_pane");
        }
        unsigned pane_count = Count;
        if (carrot.enabled && carrot.opacity > 0) {
            const U32 row = VisiblePath(memory, group, {"carrot_status"});
            VisibleChildren(memory, row, [&](U32 slot) {
                const U32 child = memory.Read(slot + 0x20).value_or(0);
                if (!LayoutNamed(memory, child, "Carrot") || pane_count + 2 > MaxPanes)
                    return;
                const U32 all = VisiblePath(memory, child + 8, {"all"});
                panes[pane_count++] = VisiblePath(memory, all, {"carrot_g", "carrot_pane"});
                panes[pane_count++] =
                    VisiblePath(memory, all, {"carrot_unuseable_g", "carrot_unuseable_pane"});
            });
        }
        const unsigned visible = std::count_if(panes.begin(), panes.begin() + pane_count,
                                               [](U32 pane) { return pane != 0; });
        if (!visible)
            return content;
        constexpr U32 SlotSize = 0x200;
        const U32 size = SlotSize * (1 + visible);
        if (sp < 0x100000 + 2 * size || (sp & 7))
            return content;
        const U32 base = sp - size;
        std::array<U32, (1 + MaxPanes) * SlotSize / 4> words;
        std::fill_n(words.begin(), size / 4, 0u);
        const auto put = [&](U32 off, U32 v) { words[off / 4] = v; };
        const auto set = [&](U32 off, float v) { put(off, std::bit_cast<U32>(v)); };
        const auto copy = [&](U32 off, U32 src, U32 length) {
            for (U32 i = 0; i < length; i += 4) {
                auto v = memory.Read(src + i);
                if (!v)
                    return false;
                put(off + i, *v);
            }
            return true;
        };
        if (!copy(0, layout + 8, 0x140))
            return content;
        put(0x14, base + 0x140);
        put(0x20, 0);
        put(0x24, 0xffff);
        put(0x28, 0);
        put(0x140, content);
        const auto f = [&](U32 off) { return std::bit_cast<float>(words[off / 4]); };
        unsigned children = 1;
        for (unsigned i = 0; i < pane_count; ++i) {
            const bool carrot_face = i >= Count;
            const U32 pane = panes[i];
            if (!pane)
                continue;
            const U32 source = memory.Read(pane + 0x28).value_or(0);
            if (!Pointer(source, 0x7c) || (memory.Read(source + 4).value_or(0) & 65535) != 6)
                continue;
            const U32 n = SlotSize * children, g = n + 0x140;
            if (!copy(n, pane, 0x140) || !copy(g, source, 0x7c))
                continue;
            const float alpha = f(n + 0x134) * (carrot_face ? carrot.opacity : style.strength);
            const float w = f(g + 0x20), h = f(g + 0x24);
            if (!(alpha > 0 && alpha <= 1 && w > 0 && h > 0) ||
                (!carrot_face && !MatchesCell(static_cast<Icon>(i), f(g + 0x30), f(g + 0x34))))
                continue;
            put(0x140 + 4 * children++, base + n);
            put(n + 0x28, base + g);
            put(n + 0x14, 0);
            put(n + 0x18, 0);
            put(n + 0x20, 0);
            put(n + 0x24, 0xffff);
            for (unsigned c = 0; c < 3; ++c)
                set(n + 0x128 + 4 * c, 0);
            set(n + 0x134, alpha);
            if (carrot_face) {
                // Resolved sprite geometry already includes the HUD scale and boost animation.
                // SariaUI displaces the silhouette in screen pixels after that transform.
                set(n + 0xec, f(n + 0xec) + carrot.x);
                set(n + 0xfc, f(n + 0xfc) + carrot.y);
                continue;
            }
            set(n + 0xec, f(n + 0xec) + f(n + 0xe0) * style.x + f(n + 0xe4) * style.y);
            set(n + 0xfc, f(n + 0xfc) + f(n + 0xf0) * style.x + f(n + 0xf4) * style.y);
            // The tag distinguishes the silhouettes even when both quads share a draw call.
            set(g + 0x14, f(g + 0x14) - w * .5f);
            set(g + 0x18, f(g + 0x18) - h * .5f);
            set(g + 0x20, 2 * w);
            set(g + 0x24, 2 * h);
            set(g + 0x28, f(g + 0x28) + UVTag + float(i));
        }
        if (children == 1)
            return content;
        put(0x18, children);
        auto& frame = scratch.frames.back();
        for (U32 at = base - size; at < base; at += 4)
            if (!memory.Read(at))
                return content;
        for (U32 off = 0; off < size; off += 4) {
            auto old = memory.Read(base + off);
            if (!old) {
                frame.writes.clear();
                return content;
            }
            if (*old != words[off / 4])
                frame.writes.push_back({base + off, *old, words[off / 4]});
        }
        for (const auto& w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        return base;
    }
};
}
