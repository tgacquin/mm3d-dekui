// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/song_list.h"
#include "mm3d/ui_layout.h"

namespace MM3D::MinigameHud {

struct Options {
    float x = 0, y = 0, scale = 1;
};

inline std::atomic<float> x{0}, y{0}, scale{1};

inline void Apply(const Options& o) {
    x = o.x;
    y = o.y;
    scale = o.scale;
}

struct Hook {
    SongList::Hook helper;
    using Write = NativeInventory::Hook::Write;
    std::vector<std::vector<Write>> frames;

    template <class Memory>
    void Begin(Memory& memory, NativeInventory::U32 layout) {
        const bool nested =
            std::any_of(frames.begin(), frames.end(), [](const auto& f) { return !f.empty(); });
        frames.emplace_back();
        if (nested || !NativeInventory::LayoutNamed(memory, layout, "Hud"))
            return;
        // Installed Restoration Hud.mfl: root -> all -> minigame_g.
        auto all = helper.Child(memory, layout + 8, "all");
        auto node = all ? helper.Child(memory, all, "minigame_g") : 0;
        if (!node)
            return;
        const float dx = x.load(), dy = y.load(), s = scale.load();
        if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(s) || s <= 0)
            return;
        auto xb = memory.Read(node + PaneField::TranslateX),
             yb = memory.Read(node + PaneField::TranslateY);
        if (!xb || !yb)
            return;
        const float cx = std::bit_cast<float>(*xb), cy = std::bit_cast<float>(*yb);
        if (!std::isfinite(cx) || !std::isfinite(cy))
            return;
        std::vector<Write> writes;
        std::vector<NativeInventory::U32> seen;
        if (!helper.helper.Transform(memory, node, writes, seen,
                                     {s, 0, 0, s, dx + cx * (1 - s), dy + cy * (1 - s)}))
            return;
        for (auto w : writes)
            memory.Write(w.address, w.after);
        frames.back() = std::move(writes);
    }

    template <class Memory>
    void End(Memory& memory) {
        if (frames.empty())
            return;
        for (auto i = frames.back().rbegin(); i != frames.back().rend(); ++i)
            memory.Write(i->address, i->before);
        frames.pop_back();
    }
};
}
