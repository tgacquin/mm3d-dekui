// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/song_list.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/native_startup.h"
#include "mm3d/ui_layout.h"

namespace MM3D::Banners {

using namespace NativeInventory;

inline constexpr float DefaultBrightness = .64f;

struct Banner {
    float height = 1, y = 0, text_scale = 1, text_x = 40, text_y = 0;
    float brightness = DefaultBrightness;
};

struct Options {
    bool settled_location_text = false;
    std::array<Banner, 2> parts;

    Options() {
        parts[1].text_x = 200;
    }
};

struct AtomicBanner {
    std::atomic<float> height{1}, y{0}, text_scale{1}, text_x{40}, text_y{0}, brightness{1};
};

inline std::array<AtomicBanner, 2> parts;
inline std::atomic<bool> settled_location_text{false};

inline void Apply(const Options& o) {
    settled_location_text = o.settled_location_text;
    for (unsigned i = 0; i < 2; ++i) {
        const auto& p = o.parts[i];
        auto& a = parts[i];
        a.height = p.height;
        a.y = p.y;
        a.text_scale = p.text_scale;
        a.text_x = p.text_x;
        a.text_y = p.text_y;
        a.brightness = p.brightness;
    }
}

struct Hook {
    SongList::Hook helper;
    U32 owner = 0;
    using Write = NativeInventory::Hook::Write;
    std::vector<std::vector<Write>> frames;

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen) {
        // Queue 0 runs before notebook/Items foreground (queues 2/3).
        // Wait until here so the inventory background has already been routed.
        if (screen != 0)
            return;
        owner = 0;
        if (!Pointer(manager, 0x24))
            return;
        using Buckets = NativeInventory::Hook::Buckets;
        std::array<U32, 4> addresses{};
        std::array<Buckets, 4> queues;
        bool menu = false, duplicate = false;
        U32 telop = 0;
        for (unsigned i = 0; i < 4; ++i) {
            auto address = memory.Read(manager + 8 + 4 * i);
            if (!address || !Pointer(*address, DrawQueue::Size) ||
                !helper.helper.ReadQueue(memory, *address, queues[i]))
                return;
            addresses[i] = *address;
            for (unsigned j = 0; j < i; ++j)
                if (addresses[j] == *address)
                    return;
            for (const auto& bucket : queues[i])
                for (auto entry : bucket) {
                    if (LayoutNamed(memory, entry, "Telop")) {
                        duplicate |= telop && telop != entry;
                        telop = entry;
                    }
                    for (const char* name : {"MenuItem", "MenuMask", "MenuCollect", "MenuQuestlist",
                                             "MenuSchedule", "UpQuestlist", "UpSchedule",
                                             "MenuMapDungeon", "UpWorldMapBG", "UpWorldMapHud"})
                        if (LayoutNamed(memory, entry, name))
                            menu = true;
                }
        }
        if (!menu) {
            owner = duplicate ? 0 : telop;
            return;
        }
        bool removed = false;
        for (unsigned i = 0; i < 4; ++i)
            for (auto& bucket : queues[i]) {
                std::vector<U32> kept;
                for (auto entry : bucket) {
                    if (LayoutNamed(memory, entry, "Telop"))
                        removed = true;
                    else
                        kept.push_back(entry);
                }
                bucket = std::move(kept);
            }
        if (!removed)
            return;
        // Telop is a live area/time announcement, not part of the captured
        // world. Drawing it behind opaque panels still exposes it over the
        // transparent preview backdrop. Omit this frame's queue entries;
        // leave the layout, animation, and next gameplay frame untouched.
        for (unsigned i = 0; i < 4; ++i)
            for (unsigned p = 0; p < 16; ++p)
                for (unsigned n = 0; n < queues[i][p].size(); ++n)
                    if (!memory.Read(DrawQueue::Entry(addresses[i], p, n)))
                        return;
        for (unsigned i = 0; i < 4; ++i) {
            U32 total = 0;
            for (unsigned p = 0; p < 16; ++p) {
                for (unsigned n = 0; n < queues[i][p].size(); ++n)
                    memory.Write(DrawQueue::Entry(addresses[i], p, n), queues[i][p][n]);
                memory.Write(DrawQueue::Count(addresses[i], p), U32(queues[i][p].size()));
                total += queues[i][p].size();
            }
            memory.Write(addresses[i] + DrawQueue::Total, total);
        }
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout, bool wide) {
        frames.emplace_back();
        if (!LayoutNamed(memory, layout, "Telop"))
            return;
        auto all = helper.Child(memory, layout + 8, "all");
        auto text = helper.Child(memory, all, "text"), plate = helper.Child(memory, all, "plate");
        if (!text || !plate)
            return;
        const float visibility =
            NativeStartup::TopVisibility(memory, NativeStartup::CoverColors::BlackOrWhite);
        std::vector<Write> writes;
        const float darkness = HudAdjustments::banner_darkness.load();
        constexpr const char* text_names[]{"e_map_telop_text_anim", "e_time_telop_text_anim"};
        constexpr const char* pane_names[]{"mapTelop_pane00", "timeTelop_pane00"};
        constexpr const char* anim_names[]{"mapTelop_anim", "timeTelop_anim"};
        for (unsigned i = 0; i < 2; ++i) {
            const auto& a = parts[i];
            Banner p{a.height.load(), a.y.load(),      a.text_scale.load(),
                     a.text_x.load(), a.text_y.load(), a.brightness.load()};
            if (i == 1) {
                p.height *= HudAdjustments::time_banner_height.load();
                p.text_scale *= HudAdjustments::time_banner_text_scale.load();
            }
            for (float v : {p.height, p.y, p.text_scale, p.text_x, p.text_y, p.brightness})
                if (!std::isfinite(v))
                    return;
            if (p.height <= 0 || p.text_scale <= 0 || p.brightness < 0 || p.brightness > 1)
                return;
            const auto anim = helper.Child(memory, plate, anim_names[i]),
                       pane = helper.Child(memory, anim, pane_names[i]);
            const auto letters = helper.Child(memory, text, text_names[i]);
            if (!pane || !letters)
                return;
            // Both time panes use the center of the 400 x 240 HUD. Apply
            // placement offsets after scaling so neither edge anchors the resize.
            const float sx = wide ? 16.f / 15.f : 1.f, anchor_y = i ? 120.f : 66.f;
            const float y = p.y + (i == 0 ? HudAdjustments::BannerY() : 0);
            std::vector<U32> seen;
            if (!helper.helper.Transform(
                    memory, pane, writes, seen,
                    {sx, 0, 0, p.height, 200 * (1 - sx), anchor_y * (1 - p.height) + y}))
                return;
            const float brightness = HudAdjustments::BannerBrightness(darkness, p.brightness);
            // Multiply RGB only. Keep the native gradient and animated opacity.
            for (U32 offset : {PaneField::Red, PaneField::Green, PaneField::Blue}) {
                auto bits = memory.Read(pane + offset);
                if (!bits)
                    return;
                const float c = std::bit_cast<float>(*bits);
                if (!std::isfinite(c))
                    return;
                if (!helper.helper.Stage(
                        memory, writes, pane + offset,
                        std::bit_cast<U32>(c * brightness)))
                    return;
            }
            seen.clear();
            const float text_anchor_x = i ? 200.f : 40.f;
            float tx = p.text_x - text_anchor_x * p.text_scale,
                  ty = anchor_y * (1 - p.text_scale) + y + p.text_y;
            if (i == 0 && settled_location_text) {
                // mapTelop_display moves the text group from (5,5) to (0,0).
                // Remove that displacement in world space, keeping glyph layout
                // and the editor's position and scale on the child text pane.
                const auto position = [&](U32 at) {
                    return std::bit_cast<float>(memory.Read(at).value_or(~0u));
                };
                tx += p.text_scale * (position(text + PaneField::TranslateX) -
                                      position(letters + PaneField::TranslateX));
                ty += p.text_scale * (position(text + PaneField::TranslateY) -
                                      position(letters + PaneField::TranslateY));
            }
            if (!helper.helper.Transform(memory, letters, writes, seen,
                                         {p.text_scale, 0, 0, p.text_scale, tx, ty}))
                return;
            if (i == 0 && visibility < 1.f) {
                seen.push_back(pane);
                for (U32 node : seen) {
                    const auto alpha = memory.Read(node + PaneField::Alpha);
                    if (!alpha)
                        return;
                    const float faded = std::bit_cast<float>(*alpha) * visibility;
                    if (!std::isfinite(faded) ||
                        !helper.helper.Stage(memory, writes, node + PaneField::Alpha,
                                             std::bit_cast<U32>(faded)))
                        return;
                }
            }
        }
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
