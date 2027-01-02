// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/song_list.h"
#include "mm3d/ui_layout.h"

namespace MM3D::DoubleTime {

using namespace NativeInventory;

enum Part : unsigned { Background, Prompt, Timeline, Instructions, Buttons, Count };

struct Options {
    bool enabled = true, current_day_only = true;
    std::array<GearMenu::Pose, Count> poses;

    Options() {
        for (auto& p : poses)
            p = {40, 0, 1};
    }
};

inline std::atomic<bool> enabled{true}, current_day_only{true};
inline std::array<GearMenu::AtomicPose, Count> poses;

inline void Apply(const Options& o) {
    enabled = o.enabled;
    current_day_only = o.current_day_only;
    for (unsigned i = 0; i < Count; ++i) {
        poses[i].x = o.poses[i].x;
        poses[i].y = o.poses[i].y;
        poses[i].scale = o.poses[i].scale;
    }
}

struct Hook {
    SongList::Hook helper;
    using Write = NativeInventory::Hook::Write;
    U32 panel = 0, background = 0, pass = ~0u;
    NotebookPrompt::Hook shade_scratch;
    float shade_alpha = 0;
    std::array<GearMenu::Pose, Count> frame;
    std::vector<std::vector<Write>> frames;

    // Follow the same embedded-layout/group references as the native tree walk.
    template <class Memory>
    U32 EmbeddedRoot(Memory& memory, U32 node) {
        auto embedded = memory.Read(node + PaneField::ChildLayout), group = memory.Read(node + 0x24);
        if (!embedded || !group)
            return 0;
        if (*embedded)
            return Pointer(*embedded, 0x148) ? *embedded + 8 : 0;
        if ((*group & 0xffff) == 0xffff)
            return 0;
        auto owner = memory.Read(node + 4);
        if (!owner || !Pointer(*owner, 0x14c))
            return 0;
        auto count = memory.Read(*owner + 0x148), list = memory.Read(*owner + 0x144);
        if (!count || !list || *count > 1024 || (*group & 0xffff) >= *count ||
            !Pointer(*list, *count * 4))
            return 0;
        auto target = memory.Read(*list + 4 * (*group & 0xffff));
        return target && Pointer(*target, 0x144) ? *target + 4 : 0;
    }

    template <class Memory>
    bool Prepare(Memory& memory, std::vector<Write>& w) {
        auto all = helper.Child(memory, panel + 8, "all");
        if (!all)
            return false;
        const std::array<std::pair<const char*, Part>, 9> groups{
            {{"message_g", Prompt},
             {"link_icon_g", Timeline},
             {"disp_time_g", Timeline},
             {"sche_base_g", Timeline},
             {"popup_window00_g", Instructions},
             {"btn_advance_g", Buttons},
             {"btn_quit_g", Buttons},
             {"touch_rect_center_l", Timeline},
             {"touch_rect_link_l", Timeline}}};
        for (auto [name, part] : groups) {
            auto node = helper.Child(memory, all, name);
            if (!node)
                return false;
            auto p = frame[part];
            std::vector<U32> seen;
            if (!helper.helper.Transform(memory, node, w, seen, {p.scale, 0, 0, p.scale, p.x, p.y}))
                return false;
        }
        if (current_day_only) {
            // Original5F4C68 stores the opening/current day (0..2) at220.
            // Native day animation already positions that day's card and markers.
            auto day = memory.Read(panel + 0x220);
            if (!day || *day > 2)
                return false;
            auto base = helper.Child(memory, all, "sche_base_g");
            auto link = helper.Child(memory, base, "sche_base_l");
            if (!link)
                return false;
            auto root = EmbeddedRoot(memory, link);
            if (!root)
                return false;
            auto days = helper.Child(memory, root, "all");
            if (!days)
                return false;
            constexpr const char* names[]{"sche_base0", "sche_base1", "sche_base2"};
            for (unsigned i = 0; i < 3; ++i) {
                auto node = helper.Child(memory, days, names[i]);
                if (!node)
                    return false;
                if (i != *day && !helper.Hide(memory, node, w))
                    return false;
            }
        }
        return true;
    }

    template <class Memory>
    float ShadeAlpha(Memory& memory) {
        float progress = 1.f;
        auto players = memory.Read(panel + 0x14c), count = memory.Read(panel + 0x150);
        if (players && count && *count <= 64 && Pointer(*players, *count * 4)) {
            for (unsigned i = 0; i < *count; ++i) {
                auto player = memory.Read(*players + 4 * i);
                if (!player)
                    continue;
                auto animation = memory.Read(*player + 0xc), frame_at = memory.Read(*player + 0x10);
                if (!animation || !frame_at)
                    continue;
                auto name = memory.Read(*animation + 8);
                if (!name)
                    continue;
                const bool opening =
                    DialogueScale::Name(memory, *name, "in_menu_lap_time_song_anim");
                const bool closing =
                    DialogueScale::Name(memory, *name, "out_menu_lap_time_song_anim");
                if (!opening && !closing)
                    continue;
                const float f = std::bit_cast<float>(*frame_at);
                if (!std::isfinite(f) || f < 0)
                    return 0;
                // Four native animation frames (~0.13 s at 30 Hz).
                progress = std::clamp(f / 4.f, 0.f, 1.f);
                if (closing)
                    progress = 1.f - progress;
                break;
            }
        }
        return .30f * progress;
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen) {
        pass = screen;
        if (screen != 4)
            return;
        panel = background = 0;
        shade_alpha = 0;
        if (!enabled)
            return;
        NativeInventory::Hook::Buckets from, to, bf, bt;
        auto bottom = memory.Read(manager + 28), top = memory.Read(manager + 20),
             bgfrom = memory.Read(manager + 24), bgto = memory.Read(manager + 12);
        if (!bottom || !top || !bgfrom || !bgto || *bottom == *top || *bgfrom == *bgto ||
            !helper.helper.ReadQueue(memory, *bottom, from) ||
            !helper.helper.ReadQueue(memory, *top, to) ||
            !helper.helper.ReadQueue(memory, *bgfrom, bf) ||
            !helper.helper.ReadQueue(memory, *bgto, bt))
            return;
        for (auto& bucket : from)
            for (U32 p : bucket)
                if (LayoutNamed(memory, p, "LapTimeSong")) {
                    if (panel) {
                        panel = 0;
                        return;
                    }
                    panel = p;
                }
        if (!panel)
            return;
        for (auto& bucket : bf)
            for (U32 p : bucket)
                if (LayoutNamed(memory, p, "CommonBottomBg")) {
                    if (background) {
                        panel = 0;
                        return;
                    }
                    background = p;
                }
        for (unsigned i = 0; i < Count; ++i) {
            frame[i] = {poses[i].x.load(), poses[i].y.load(), poses[i].scale.load()};
            auto p = frame[i];
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale) ||
                p.scale <= 0) {
                panel = 0;
                return;
            }
        }
        std::vector<Write> preview;
        if (!Prepare(memory, preview) || to[DrawQueue::LastPriority].size() >= 32 ||
            (background && bt[0].size() >= 32)) {
            panel = 0;
            return;
        }
        for (auto& bucket : to)
            if (std::find(bucket.begin(), bucket.end(), panel) != bucket.end()) {
                panel = 0;
                return;
            }
        to[DrawQueue::LastPriority].push_back(panel);
        for (auto& bucket : from)
            std::erase(bucket, panel);
        if (background) {
            for (auto& bucket : bf)
                std::erase(bucket, background);
            bt[0].insert(bt[0].begin(), background);
        }
        const std::array queues{std::pair{*bottom, &from}, std::pair{*top, &to},
                                std::pair{*bgfrom, &bf}, std::pair{*bgto, &bt}};
        for (auto [q, buckets] : queues)
            for (unsigned p = 0; p < 16; ++p)
                for (unsigned i = 0; i < (*buckets)[p].size(); ++i)
                    if (!memory.Read(DrawQueue::Entry(q, p, i))) {
                        panel = 0;
                        return;
                    }
        shade_alpha = ShadeAlpha(memory);
        for (auto [q, buckets] : queues) {
            unsigned total = 0;
            for (unsigned p = 0; p < 16; ++p) {
                auto& bucket = (*buckets)[p];
                for (unsigned i = 0; i < bucket.size(); ++i)
                    memory.Write(DrawQueue::Entry(q, p, i), bucket[i]);
                memory.Write(DrawQueue::Count(q, p), bucket.size());
                total += bucket.size();
            }
            memory.Write(q + DrawQueue::Total, total);
        }
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout) {
        frames.emplace_back();
        if (!panel)
            return;
        std::vector<Write> w;
        if (layout == panel && pass == 3) {
            if (!Prepare(memory, w))
                return;
        } else if (layout == background && pass == 1) {
            auto p = frame[Background];
            std::vector<U32> seen;
            if (!helper.helper.Transform(memory, layout + 8, w, seen,
                                         {p.scale, 0, 0, p.scale, p.x, p.y}))
                return;
        } else
            return;
        for (auto write : w)
            memory.Write(write.address, write.after);
        frames.back() = std::move(w);
    }

    // Emit one untextured black pane in background pass 1, before all top UI.
    // Clone draw data in temporary guest stack space; restore it after emission.
    template <class Memory>
    U32 ShadeRoot(Memory& memory, U32 layout, U32 root, U32 sp) {
        shade_scratch.frames.emplace_back();
        auto& frame = shade_scratch.frames.back();
        const float alpha = shade_alpha;
        if (!enabled || !panel || !background || layout != background || pass != 1 || alpha <= 0)
            return root;
        std::vector<Write> unused;
        std::vector<U32> nodes;
        if (!helper.helper.Transform(memory, layout + 8, unused, nodes, {1, 0, 0, 1, 0, 0}))
            return root;
        U32 plate = 0;
        for (U32 node : nodes) {
            auto geometry = memory.Read(node + PaneField::Geometry);
            if (!geometry)
                continue;
            auto type = memory.Read(*geometry + 4);
            if (type && (*type & 65535) == 6) {
                plate = node;
                break;
            }
        }
        if (!plate)
            return root;
        return NotebookPrompt::Hook::BlackPane(memory, frame, root, plate, sp, alpha, -2048, -2048,
                                               4096, 4096, false);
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
