// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <chrono>
#include <mutex>
#include "mm3d/guest_addresses.h"
#include "mm3d/native_inventory.h"
#include "mm3d/notebook_prompt.h"
#include "mm3d/song_header.h"
#include "mm3d/song_panel.h"
#include "mm3d/ocarina_input.h"
#include "mm3d/ui_layout.h"

namespace MM3D::SongList {

using namespace NativeInventory;

struct Layout {
    float background_x = -230, spacing = 16, column_spacing = 62, stone_darkness = 0;
    GearMenu::Pose songs{24, 12, .35f}, staff{90, 0, .8f}, banner{24, 0, 1};
    float banner_width = 62.3f, banner_height = 10.f, panel_left = 20.f, panel_right = 90.3f,
          panel_darkness = 0.f;
    std::array<float, 3> panel_color{1.f, 1.f, 1.f};
    float panel_color_opacity = 0.f;
};

struct Options : Layout {
    bool enabled = true;
    Layout without_scarecrow;

    Layout& For(bool learned) {
        return learned ? static_cast<Layout&>(*this) : without_scarecrow;
    }

    const Layout& For(bool learned) const {
        return learned ? static_cast<const Layout&>(*this) : without_scarecrow;
    }
};

inline std::atomic<bool> enabled{true};
inline std::atomic<bool> current_has_scarecrow{false};
inline std::mutex layout_mutex;
inline Options configured;

struct Preview {
    bool learned;
    Layout layout;
};

inline std::optional<Preview> preview;

inline void Apply(const Options& o) {
    std::scoped_lock lock(layout_mutex);
    configured = o;
    enabled = o.enabled;
}

constexpr std::array<const char*, 14> Names{
    "btn_song_of_time",  "btn_song_of_heal", "btn_song_of_epona", "btn_song_of_wing",
    "btn_song_of_strom", "btn_sonata",       "btn_lullaby",       "btn_lullaby_half",
    "btn_bossanova",     "btn_elegy",        "btn_cry",           "btn_sakasa_uta",
    "btn_kasane_uta",    "btn_kakashi"};

inline unsigned Slot(unsigned i) {
    return i > 6 ? i - 1 : i;
}

// Keep the grid centered on the original sidebar column at x = 1.
constexpr float Column(unsigned slot) {
    return slot == 12 ? 1.f : .5f + float(slot % 2);
}

constexpr unsigned Row(unsigned slot) {
    return slot / 2;
}

inline std::array<float, 2> Anchor(unsigned i) {
    return {float(i < 10 ? 22 + 62 * (i % 5) : 84 + 62 * (i - 10)), float(i < 5    ? 107
                                                                          : i < 10 ? 153
                                                                                   : 199)};
}

constexpr U32 NavPC = 0x5a745c, NavWord = 0xe1510002, NavSVC = 0xffffb6;

template <class Memory>
bool CodeMatches(Memory& memory) {
    return memory.Read(NavPC) == std::optional<U32>(NavWord) &&
           memory.Read(NavPC + 4) == std::optional<U32>(0x0a000002) &&
           memory.Read(NavPC + 8) == std::optional<U32>(0xe1a01007) &&
           memory.Read(NavPC + 12) == std::optional<U32>(0xe1a00004);
}

inline U32 Selection(U32 current, U32 buttons, bool full, unsigned& return_column,
                     bool scarecrow = true) {
    if (current > 13)
        return current;
    int slot = int(Slot(current));
    if (!scarecrow && slot == 12)
        return 11 + return_column;
    if (buttons & 0x40000040) {
        if (slot == 12)
            slot = 10 + return_column;
        else if (slot >= 2)
            slot -= 2;
    } else if (buttons & 0x80000080) {
        if (slot < 10)
            slot += 2;
        else if (slot < 12 && scarecrow) {
            return_column = slot % 2;
            slot = 12;
        }
    } else if ((buttons & 0x20000020) && slot < 12 && slot % 2 == 1) {
        --slot;
    } else if ((buttons & 0x10000010) && slot < 12 && slot % 2 == 0) {
        ++slot;
    }
    return slot < 6 ? slot : slot == 6 ? (full ? 6 : 7) : slot + 1;
}

struct Hook {
    NativeInventory::Hook helper;
    NotebookPrompt::Hook shadow_scratch;
    SongHeader::Hook header;
    SongPanel::Hook backdrop;
    using Write = NativeInventory::Hook::Write;
    U32 panel = 0, background = 0, pass = ~0u;
    unsigned bg_draw = 0, return_column = 0;
    std::vector<U32> cursors;
    std::vector<std::vector<Write>> frames;
    Layout layout_pose;
    bool learned_scarecrow = true, show_scarecrow = true;

    template <class Memory>
    void SelectLayout(Memory& memory) {
        // MenuMusicList's own availability check (0x5f7d14) reads local
        // button alpha. This is set from quest progress before the list opens,
        // independently of the panel fade and the locked-slot artwork.
        const auto button = memory.Read(panel + 0x1b0 + 13 * 4).value_or(0);
        learned_scarecrow = Pointer(button, 0x84) &&
                            std::bit_cast<float>(memory.Read(button + 0x80).value_or(0)) > 0;
        // The staff also checks the recorded-melody byte before showing
        // Scarecrow notes (0x5a805c), including after a cycle reset.
        const U32 save_bank = memory.Read(0x5a80fc).value_or(0);
        learned_scarecrow = learned_scarecrow && Pointer(save_bank, 0x2fc) &&
                            ((memory.Read(save_bank + 0x2f8).value_or(0) >> 8) & 255) != 0;
        current_has_scarecrow = learned_scarecrow;
        std::scoped_lock lock(layout_mutex);
        show_scarecrow = preview ? preview->learned : learned_scarecrow;
        layout_pose = preview ? preview->layout : configured.For(learned_scarecrow);
    }

    GearMenu::Pose column{}, caption{};
    float gap = 16, column_gap = 62, slide = 0, bar_height = 0, bar_alpha = 0;

    template <class Memory>
    void ReadTransition(Memory& memory) {
        slide = 0;
        auto players = memory.Read(panel + 0x14c), count = memory.Read(panel + 0x150);
        if (!players || !count || *count > 64 || !Pointer(*players, *count * 4))
            return;
        for (unsigned i = 0; i < *count; ++i) {
            auto player = memory.Read(*players + 4 * i);
            if (!player || !Pointer(*player, 0x18))
                continue;
            auto name = memory.Read(*player + 4), anim = memory.Read(*player + 0xc),
                 frame = memory.Read(*player + 0x10);
            if (!name || !DialogueScale::Name(memory, *name, "main") || !anim ||
                !Pointer(*anim, 0x18) || !frame)
                continue;
            auto animation = memory.Read(*anim + 8);
            if (!animation)
                return;
            const bool entering =
                DialogueScale::Name(memory, *animation, "in_menu_music_list_anim");
            if (!entering && !DialogueScale::Name(memory, *animation, "out_menu_music_list_anim"))
                return;
            const float f = std::bit_cast<float>(*frame);
            if (!std::isfinite(f) || f < 0 || f > 8)
                return;
            const float progress = std::clamp(f / 4.f, 0.f, 1.f);
            const float edge =
                std::max(column.x + (2 * column_gap + 54) * column.scale,
                         layout_pose.background_x + 320 * background_pose.scale.load());
            if (!std::isfinite(edge))
                return;
            slide = -(64 + std::max(0.f, edge)) * (entering ? 1 - progress : progress);
            return;
        }
    }

    template <class Memory>
    U32 Child(Memory& memory, U32 node, const char* name) {
        auto list = memory.Read(node + PaneField::Children),
             n = memory.Read(node + PaneField::ChildCount);
        if (!list || !n || *n > 256 || !Pointer(*list, *n * 4))
            return 0;
        for (unsigned i = 0; i < *n; ++i) {
            auto p = memory.Read(*list + 4 * i);
            if (p && Named(memory, *p, name))
                return *p;
        }
        return 0;
    }

    template <class Memory>
    bool Hide(Memory& memory, U32 node, std::vector<Write>& w) {
        auto f = memory.Read(node + PaneField::Flags);
        return f && helper.Stage(memory, w, node + PaneField::Flags, *f & ~1u);
    }

    template <class Memory>
    bool Move(Memory& memory, U32 node, unsigned slot, std::vector<Write>& w,
              bool geometry = false) {
        auto a = Anchor(slot);
        std::vector<U32> seen;
        auto wx = memory.Read(node + PaneField::TranslateX),
             wy = memory.Read(node + PaneField::TranslateY);
        if (!wx || !wy)
            return false;
        // Button geometry uses absolute coordinates; anchor widgets use local
        // positions. Cancel the source's current world translation in both cases.
        float ox = std::bit_cast<float>(*wx) + (geometry ? a[0] - 13 : 0),
              oy = std::bit_cast<float>(*wy) + (geometry ? a[1] - 13 : 0);
        if (!std::isfinite(ox) || !std::isfinite(oy))
            return false;
        if (!helper.Transform(memory, node, w, seen,
                              {column.scale, 0, 0, column.scale,
                               column.x + slide + Column(slot) * column_gap * column.scale +
                                   (geometry ? 0 : 13 * column.scale) - column.scale * ox,
                               column.y + gap * Row(slot) + (geometry ? 0 : 13 * column.scale) -
                                   column.scale * oy}))
            return false;
        const float tint = 1.f - std::clamp(layout_pose.stone_darkness, 0.f, 1.f);
        if (geometry && tint < 1)
            for (U32 n : seen) {
                const auto geo = memory.Read(n + PaneField::Geometry);
                if (!geo || !*geo)
                    continue;
                for (unsigned c = 0; c < 3; ++c) {
                    const auto value = memory.Read(n + PaneField::Red + c * 4);
                    if (!value)
                        return false;
                    const float color = std::bit_cast<float>(*value);
                    if (!std::isfinite(color))
                        return false;
                    if (!helper.Stage(memory, w, n + PaneField::Red + c * 4,
                                      std::bit_cast<U32>(color * tint)))
                        return false;
                }
            }
        return true;
    }

    template <class Memory>
    bool Prepare(Memory& memory, U32 layout, bool top, std::vector<Write>& w) {
        if (layout != panel)
            return false;
        U32 all = Child(memory, panel + 8, "all");
        if (!all)
            return false;
        U32 music = Child(memory, all, "btn_music_g"),
            anchors = Child(memory, all, "frame_set_pos_g");
        U32 notes = Child(memory, all, "notes"), bar = Child(memory, all, "four_line_staff_g");
        U32 back = Child(memory, all, "btn_quit_g"), instrument = Child(memory, all, "btn_inst_g");
        if (!music || !anchors || !notes || !bar || !back || !instrument)
            return false;
        if (!top) {
            for (U32 n : {music, anchors, notes, bar})
                if (!Hide(memory, n, w))
                    return false;
            return true;
        }
        if (!Hide(memory, back, w) || !Hide(memory, instrument, w))
            return false;
        for (U32 n : {notes, bar}) {
            std::vector<U32> seen;
            if (!helper.Transform(memory, n, w, seen,
                                  {caption.scale, 0, 0, caption.scale, caption.x, caption.y}))
                return false;
        }
        auto list = memory.Read(music + 0x14), count = memory.Read(music + 0x18);
        if (!list || !count || *count > 64)
            return false;
        unsigned found = 0;
        for (unsigned i = 0; i < *count; ++i) {
            auto node = memory.Read(*list + i * 4);
            if (!node)
                return false;
            int slot = -1;
            for (unsigned j = 0; j < Names.size(); ++j)
                if (Named(memory, *node, Names[j])) {
                    slot = Slot(j);
                    found |= 1u << j;
                    break;
                }
            bool backing = false;
            for (const char* name :
                 {"bb_music_base_pane00", "bb_music_base_pane01", "bb_music_base_pane02",
                  "bb_music_base_pane03", "bb_music_base_pane04", "bb_music_base_pane05",
                  "bb_music_base_pane06", "bb_music_base_pane07"})
                backing |= Named(memory, *node, name);
            if (backing) {
                if (!Hide(memory, *node, w))
                    return false;
                continue;
            }
            if (slot < 0) { // Locked-song artwork is a direct sibling of the buttons.
                auto geo = memory.Read(*node + PaneField::Geometry);
                if (!geo || !Pointer(*geo, 0x28))
                    return false;
                auto px = memory.Read(*geo + RectField::X), py = memory.Read(*geo + RectField::Y);
                if (!px || !py)
                    return false;
                float gx = std::bit_cast<float>(*px), gy = std::bit_cast<float>(*py);
                if (!std::isfinite(gx) || !std::isfinite(gy))
                    return false;
                float distance = 1e30f;
                for (unsigned j = 0; j < 13; ++j) {
                    auto a = Anchor(j);
                    float d = std::abs(gx - (a[0] - 13)) + std::abs(gy - (a[1] - 13));
                    if (d < distance) {
                        distance = d;
                        slot = j;
                    }
                }
            }
            if (slot == 12 && !show_scarecrow) {
                if (!Hide(memory, *node, w))
                    return false;
                continue;
            }
            if (!Move(memory, *node, slot, w, true))
                return false;
        }
        if (found != 0x3fff)
            return false;
        list = memory.Read(anchors + 0x14);
        count = memory.Read(anchors + 0x18);
        if (!list || count != std::optional<U32>(13))
            return false;
        for (unsigned i = 0; i < 13; ++i) {
            auto n = memory.Read(*list + 4 * i);
            if (!n || !Move(memory, *n, i, w))
                return false;
        }
        return true;
    }

    template <class Memory>
    void ReadBars(Memory& memory) {
        bar_height = bar_alpha = 0;
        // Native173AD0: signed animated height at *(6A0148+C)+1,
        // opacity at6A0148. Scope to the game's own letterbox enable flag.
        if (memory.Read(0x173c18) != std::optional<U32>(0x6a0148) ||
            memory.Read(0x173af4) != std::optional<U32>(0xe1d040d1))
            return;
        auto context = memory.Read(GuestAddress::UiContextPointer);
        if (!context || !Pointer(*context, 0x170))
            return;
        auto game = memory.Read(*context + UiField::Game);
        if (!game || !Pointer(*game, 0xccb0))
            return;
        auto active = memory.Read(*game + 0xccac);
        if (!active || !(*active & 255))
            return;
        auto state = memory.Read(0x6a0154), alpha = memory.Read(0x6a0148);
        if (!state || !alpha || !Pointer(*state))
            return;
        auto height = memory.Read(*state);
        if (!height)
            return;
        const unsigned h = (*height >> 8) & 255;
        const float a = std::bit_cast<float>(*alpha);
        if (h > 120 || !std::isfinite(a) || a < 0 || a > 1)
            return;
        bar_height = float(h);
        bar_alpha = a;
    }

    template <class Memory>
    bool Bar(Memory& memory, bool bottom, std::vector<Write>& writes) {
        if (bar_height <= 0 || bar_alpha <= 0)
            return Hide(memory, background + 8, writes);
        auto all = Child(memory, background + 8, "all");
        auto left = Child(memory, all, "common_bottom_bg_pane0"),
             right = Child(memory, all, "common_bottom_bg_pane1");
        if (!left || !right || !Hide(memory, left, writes))
            return false;
        const auto b = helper.frame_background;
        const float edge = helper.brown_shadow_steps ? 16 * b.scale * helper.frame_shadow_width : 0;
        const float width = 320 * b.scale + edge;
        std::vector<U32> seen;
        if (!helper.Transform(
                memory, right, writes, seen,
                {width / 160, 0, 0, bar_height / 240, b.x - width, bottom ? 240 - bar_height : 0}))
            return false;
        // Match the native bar color (1/255,0,1/255) and animated opacity.
        for (U32 offset : {PaneField::Red, PaneField::Green, PaneField::Blue, PaneField::Alpha}) {
            float v = offset == PaneField::Alpha   ? bar_alpha
                      : offset == PaneField::Green ? 0.f
                                                   : 1.f / 255;
            if (!helper.Stage(memory, writes, right + offset, std::bit_cast<U32>(v)))
                return false;
        }
        return true;
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen) {
        pass = screen;
        if (screen != 4)
            return;
        panel = background = 0;
        bg_draw = 0;
        cursors.clear();
        OcarinaInput::Observe(false);
        if (!enabled)
            return;
        auto bottom = memory.Read(manager + 28), top = memory.Read(manager + 20),
             bgfrom = memory.Read(manager + 24), bgto = memory.Read(manager + 12);
        NativeInventory::Hook::Buckets from, to, bf, bt;
        if (!bottom || !top || !bgfrom || !bgto || !helper.ReadQueue(memory, *bottom, from) ||
            !helper.ReadQueue(memory, *top, to) || !helper.ReadQueue(memory, *bgfrom, bf) ||
            !helper.ReadQueue(memory, *bgto, bt))
            return;
        // The native ocarina panel is retained by the music-list controller.
        // Capture its banner while it is queued, then validate its identity on draw.
        for (auto& bucket : from)
            for (U32 p : bucket)
                if (LayoutNamed(memory, p, "MenuOcarina"))
                    header.source_layout = p;
        for (auto& bucket : from)
            for (U32 p : bucket)
                if (LayoutNamed(memory, p, "MenuMusicList")) {
                    if (panel) {
                        panel = 0;
                        return;
                    }
                    panel = p;
                }
        if (!panel)
            return;
        OcarinaInput::Observe(true);
        SelectLayout(memory);
        ReadBars(memory);
        for (auto& bucket : bf)
            for (U32 p : bucket)
                if (LayoutNamed(memory, p, "CommonBottomBg")) {
                    if (background) {
                        panel = 0;
                        return;
                    }
                    background = p;
                }
        for (auto& bucket : from)
            for (U32 p : bucket)
                if (LayoutNamed(memory, p, "CursorItemCollect"))
                    cursors.push_back(p);
        column = layout_pose.songs;
        caption = layout_pose.staff;
        gap = layout_pose.spacing;
        column_gap = layout_pose.column_spacing;
        for (float v : {column.x, column.y, column.scale, caption.x, caption.y, caption.scale, gap,
                        column_gap})
            if (!std::isfinite(v)) {
                panel = 0;
                return;
            }
        if (column.scale <= 0 || caption.scale <= 0) {
            panel = 0;
            return;
        }
        ReadTransition(memory);
        helper.frame_background = {layout_pose.background_x + slide, background_pose.y.load(),
                                   background_pose.scale.load()};
        auto b = helper.frame_background;
        if (!std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.scale) || b.scale <= 0) {
            panel = 0;
            return;
        }
        std::vector<Write> preview;
        if (!Prepare(memory, panel, true, preview) || !Prepare(memory, panel, false, preview)) {
            panel = 0;
            return;
        }
        if (to[DrawQueue::LastPriority].size() + 1 + cursors.size() > 32 || bt[0].size() + 4 > 32) {
            panel = 0;
            return;
        }
        for (auto& bucket : to)
            if (std::find(bucket.begin(), bucket.end(), panel) != bucket.end()) {
                panel = 0;
                return;
            }
        helper.ConfigureBrownShadow(memory, background, 32 - bt[0].size() - 4, shadow_width.load(),
                                    shadow_opacity.load());
        to[DrawQueue::LastPriority].push_back(panel);
        for (U32 c : cursors) {
            to[DrawQueue::LastPriority].push_back(c);
            for (auto& bucket : from)
                std::erase(bucket, c);
        }
        if (background) {
            for (auto& bucket : bf)
                std::erase(bucket, background);
            bt[0].insert(bt[0].begin(), 4 + helper.brown_shadow_steps, background);
        }
        for (auto [q, buckets] : {std::pair{*bottom, &from}, std::pair{*top, &to},
                                  std::pair{*bgfrom, &bf}, std::pair{*bgto, &bt}}) {
            for (unsigned p = 0; p < 16; ++p)
                for (unsigned i = 0; i < (*buckets)[p].size(); ++i)
                    if (!memory.Read(DrawQueue::Entry(q, p, i))) {
                        panel = 0;
                        return;
                    }
        }
        for (auto [q, buckets] : {std::pair{*bottom, &from}, std::pair{*top, &to},
                                  std::pair{*bgfrom, &bf}, std::pair{*bgto, &bt}}) {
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
        std::vector<Write> writes;
        if (layout == panel && (pass == 3 || pass == 5)) {
            if (!Prepare(memory, layout, pass == 3, writes))
                return;
        } else if (layout == background && pass == 1) {
            if (bg_draw >= helper.brown_shadow_steps + 2) {
                if (!Bar(memory, (bg_draw++ - helper.brown_shadow_steps - 2) % 2, writes))
                    return;
            } else if (backdrop.Source(memory, panel)) {
                ++bg_draw;
                if (!Hide(memory, layout + 8, writes))
                    return;
            } else if (bg_draw < helper.brown_shadow_steps) {
                if (!helper.PrepareBrownShadow(memory, layout, bg_draw++, writes))
                    return;
            } else {
                auto b = helper.frame_background;
                bool upper = (bg_draw++ - helper.brown_shadow_steps) % 2;
                std::vector<U32> seen;
                if (!helper.Transform(
                        memory, layout + 8, writes, seen,
                        {b.scale, 0, 0, b.scale, b.x, b.y - (upper ? 240 * b.scale : 0)}))
                    return;
            }
        } else if (pass == 3 &&
                   std::find(cursors.begin(), cursors.end(), layout) != cursors.end()) {
            auto px = memory.Read(layout + PaneField::RootOffset + PaneField::TranslateX),
                 py = memory.Read(layout + PaneField::RootOffset + PaneField::TranslateY);
            if (!px || !py)
                return;
            float cx = std::bit_cast<float>(*px), cy = std::bit_cast<float>(*py), distance = 1e30f;
            unsigned slot = 0;
            if (!std::isfinite(cx) || !std::isfinite(cy))
                return;
            for (unsigned i = 0; i < 13; ++i) {
                auto a = Anchor(i);
                float d = std::abs(cx - a[0]) + std::abs(cy - a[1]);
                if (d < distance) {
                    distance = d;
                    slot = i;
                }
            }
            auto a = Anchor(slot);
            std::vector<U32> seen;
            if (!helper.Transform(memory, layout + 8, writes, seen,
                                  {column.scale, 0, 0, column.scale,
                                   column.x + slide + Column(slot) * column_gap * column.scale -
                                       column.scale * (a[0] - 13),
                                   column.y + gap * Row(slot) - column.scale * (a[1] - 13)}))
                return;
        } else
            return;
        for (auto w : writes)
            memory.Write(w.address, w.after);
        frames.back() = std::move(writes);
    }

    template <class Memory>
    U32 ShadowRoot(Memory& memory, U32 layout, U32 sp) {
        shadow_scratch.frames.emplace_back();
        auto& frame = shadow_scratch.frames.back();
        const U32 root = layout + PaneField::RootOffset;
        if (pass != 3 || !panel || layout != panel)
            return root;
        const U32 all = Child(memory, root, "all"), music = Child(memory, all, "btn_music_g");
        if (!music)
            return root;
        std::vector<Write> unused;
        std::vector<U32> nodes;
        if (!helper.Transform(memory, music, unused, nodes, {1, 0, 0, 1, 0, 0}))
            return root;
        U32 source = 0;
        for (auto n : nodes)
            if (Named(memory, n, "btn_song_of_time_pane")) {
                source = n;
                break;
            }
        auto geometry = memory.Read(source + PaneField::Geometry),
             alpha = memory.Read(music + PaneField::Alpha),
             flags = memory.Read(music + PaneField::Flags);
        if (!source || !geometry || !alpha || !flags || !(*flags & 1))
            return root;
        auto type = memory.Read(*geometry + 4), px = memory.Read(*geometry + RectField::X),
             py = memory.Read(*geometry + RectField::Y);
        if (!type || (*type & 65535) != 6 || !px || !py)
            return root;
        const float opacity = std::bit_cast<float>(*alpha);
        const float gx = std::bit_cast<float>(*px), gy = std::bit_cast<float>(*py);
        if (!std::isfinite(opacity) || opacity <= 0 || opacity > 1 || !std::isfinite(gx) ||
            !std::isfinite(gy))
            return root;
        // Learned songs have visible button/stone subtrees; locked notes are
        // separate siblings. Follow native visibility instead of shadowing every slot.
        std::array<float, 13> stone_alpha{};
        for (unsigned i = 0; i < Names.size(); ++i) {
            const U32 button = Child(memory, music, Names[i]);
            auto visible = memory.Read(button + PaneField::Flags),
                 a = memory.Read(button + PaneField::Alpha);
            if (!button || !visible || !(*visible & 1) || !a)
                continue;
            const float value = std::bit_cast<float>(*a);
            if (!std::isfinite(value) || value <= 0 || value > 1)
                continue;
            stone_alpha[Slot(i)] = std::max(stone_alpha[Slot(i)], std::min(opacity, value));
        }
        if (std::none_of(stone_alpha.begin(), stone_alpha.end(), [](float a) { return a > 0; }))
            return root;
        constexpr U32 Size = 0x5200;
        if (sp < 0x10b000 || (sp & 7))
            return root;
        const U32 base = sp - Size;
        for (U32 at = base - Size; at < sp; at += 4)
            if (!memory.Read(at))
                return root;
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
        if (!copy(0, root, PaneField::Size))
            return root;
        put(PaneField::Children, base + PaneField::Size);
        put(PaneField::ChildCount, 1);
        put(PaneField::ChildLayout, 0);
        put(PaneField::ChildGroup, 0xffff);
        put(PaneField::Geometry, 0);
        put(PaneField::Size, root);
        unsigned children = 1;
        for (unsigned layer = 0; layer < 3; ++layer)
            for (unsigned slot = 0; slot < 13; ++slot) {
                if (stone_alpha[slot] <= 0 || (slot == 12 && !show_scarecrow))
                    continue;
                const unsigned index = layer * 13 + slot;
                const U32 node = 0x200 + index * 0x200, geo = node + PaneField::Size;
                if (!copy(node, source, PaneField::Size) || !copy(geo, *geometry, RectField::Size))
                    return root;
                put(PaneField::Size + children++ * 4, base + node);
                put(node + PaneField::Geometry, base + geo);
                put(node + PaneField::Children, 0);
                put(node + PaneField::ChildCount, 0);
                put(node + PaneField::ChildLayout, 0);
                put(node + PaneField::ChildGroup, 0xffff);
                put(node + PaneField::Flags, 15);
                for (unsigned c = 0; c < 3; ++c)
                    f(node + PaneField::Red + c * 4, 0);
                f(node + PaneField::Alpha, stone_alpha[slot] * (.32f - .09f * layer));
                f(node + PaneField::XX, column.scale);
                f(node + PaneField::XY, 0);
                f(node + PaneField::YX, 0);
                f(node + PaneField::YY, column.scale);
                f(node + PaneField::TranslateX,
                  column.x + slide + (Column(slot) * column_gap + 2 - gx) * column.scale);
                f(node + PaneField::TranslateY,
                  column.y + gap * Row(slot) + (4 + 2 * layer - gy) * column.scale);
            }
        put(PaneField::ChildCount, children);
        for (U32 i = 0; i < words.size(); ++i)
            frame.writes.push_back({base + 4 * i, *memory.Read(base + 4 * i), words[i]});
        for (auto w : frame.writes)
            memory.Write(w.address, w.after);
        frame.sp = sp;
        return base;
    }

    template <class Memory>
    U32 PanelRoot(Memory& memory, U32 layout, U32 content, U32 sp) {
        if (!enabled || pass != 3 || !panel || layout != panel) {
            backdrop.scratch.frames.emplace_back();
            return content;
        }
        const auto all = Child(memory, panel + 8, "all"), music = Child(memory, all, "btn_music_g");
        const auto alpha = memory.Read(music + PaneField::Alpha),
                   flags = memory.Read(music + PaneField::Flags);
        const float left = layout_pose.panel_left, right = layout_pose.panel_right;
        return backdrop.Root(memory, layout, content, sp, left + slide, bar_height, right - left,
                             240.f - 2 * bar_height,
                             alpha && flags && (*flags & 1) ? std::bit_cast<float>(*alpha) : 0.f,
                             layout_pose.panel_darkness, layout_pose.panel_color,
                             layout_pose.panel_color_opacity);
    }

    template <class Memory>
    U32 HeaderRoot(Memory& memory, U32 layout, U32 content, U32 sp) {
        if (!enabled || pass != 3 || !panel || layout != panel) {
            header.scratch.frames.emplace_back();
            return content;
        }
        const U32 all = Child(memory, panel + 8, "all"), music = Child(memory, all, "btn_music_g");
        const auto alpha = memory.Read(music + PaneField::Alpha),
                   flags = memory.Read(music + PaneField::Flags);
        const float scale = layout_pose.banner.scale;
        return header.Root(memory, layout, content, sp, layout_pose.banner.x + slide,
                           layout_pose.banner.y, layout_pose.banner_width * scale,
                           layout_pose.banner_height * scale,
                           alpha && flags && (*flags & 1) ? std::bit_cast<float>(*alpha) : 0.f);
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
