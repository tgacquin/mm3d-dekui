// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/song_list.h"
#include "mm3d/ui_layout.h"

namespace MM3D::OptionsMenu {

using namespace NativeInventory;
// USA v110: Options draw and the presentation-only page switch. Selection is
// already a native 0..7 list; omit calibration (3), retaining native edits/help/B.
constexpr U32 DrawPC = 0x5a31c0, DrawWord = 0xe1a04000, DrawSVC = 0xffff99;
constexpr U32 PagePC = 0x5a1c14;
constexpr U32 SelectPC = 0x5a1e30, SelectSVC = 0xffff9a;
constexpr U32 CalibrationPC = 0x5a2cec, CalibrationWord = 0x1a000014;

// File detail has three rows: Start, Copy/Erase, Options. Keep the native
// left/right handler and cursor sound, and wrap vertically between the first two.
struct Edit {
    U32 pc, original, replacement;
};

constexpr std::array<Edit, 8> DetailEdits{{
    {0x5b857c, 0xe2800002, 0xe2200001}, // up: toggle Start/Copy
    {0x5b8580, 0xe0c12091, 0xe2000001}, // keep the result within rows 0..1
    {0x5b8584, 0xe0411fc1, 0xea000001}, // branch to the native selection store
    {0x5b85d8, 0x01a00002, 0x01a00005}, // down from Erase wraps to Start
    {0x5b85dc, 0x058425c8, 0x058455c8},
    {0x5b85e8, 0xe0c12091, 0xe2000001}, // down: (row + 1) modulo two
    {0x5b85ec, 0xe0411fc1, 0xea000001},
    {0x5b82b8, 0xe5940008, 0xea00000c}, // stale Options focus: return before confirmation
}};

inline U32 Instruction(U32 pc, U32 word) {
    for (auto edit : DetailEdits)
        if (pc == edit.pc && word == edit.original)
            return edit.replacement;
    if (pc == DrawPC && word == DrawWord)
        return 0xef000000 | DrawSVC;
    if (pc == SelectPC && word == 0xe1a04000)
        return 0xef000000 | SelectSVC;
    // Always skip the entire activation block, including its sound, service
    // initialization and modal state change. Also protects old save states.
    if (pc == CalibrationPC && word == CalibrationWord)
        return 0xea000014;
    if (pc == PagePC && word == 0xe92d4010)
        return 0xe3a00000; // return false: no page transition
    if (pc == PagePC + 4 && word == 0xe1a04000)
        return 0xe12fff1e;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    constexpr std::array<std::pair<U32, U32>, 17> guards{{{DrawPC - 4, 0xe92d4030},
                                                          {DrawPC, DrawWord},
                                                          {DrawPC + 4, 0xe5910004},
                                                          {DrawPC + 8, 0xe24dd014},
                                                          {DrawPC + 12, 0xe590016c},
                                                          {SelectPC - 4, 0xe92d47f0},
                                                          {SelectPC, 0xe1a04000},
                                                          {SelectPC + 4, 0xe1a05002},
                                                          {SelectPC + 8, 0xe1a07003},
                                                          {CalibrationPC, CalibrationWord},
                                                          {CalibrationPC - 4, 0x03500001},
                                                          {CalibrationPC + 4, 0xe3160001},
                                                          {0x5a2d44, 0xe5942144},
                                                          {PagePC, 0xe92d4010},
                                                          {PagePC + 4, 0xe1a04000},
                                                          {PagePC + 8, 0xed2d8b02},
                                                          {PagePC + 12, 0xe24dd008}}};
    for (auto edit : DetailEdits)
        if (memory.Read(edit.pc) != edit.original)
            return false;
    for (auto [at, word] : guards)
        if (memory.Read(at) != word)
            return false;
    return true;
}

inline constexpr std::array<const char*, 8> Rows{
    "b_plate_attention_l",      "b_plate_ex_slidepad_l", "b_plate_freecam_l", "extra_btn_g",
    "b_plate_subjective_cam_l", "b_plate_motion_l",      "b_plate_swim_l",    "b_plate_volume_l"};

struct Options {
    float x = 154.f, y = 30.f, scale = .3f, spacing = 48.f;
    GearMenu::Pose description;
};

inline std::atomic<float> x{154.f}, y{30.f}, scale{.3f}, spacing{48.f};
inline AtomicButtonPose description;

inline void Apply(const Options& o) {
    x = o.x;
    y = o.y;
    scale = o.scale;
    spacing = o.spacing;
    description.x = o.description.x;
    description.y = o.description.y;
    description.scale = o.description.scale;
}

inline std::array<float, 2> Position(unsigned i, const Options& o) {
    return {o.x, o.y + (i > 3 ? i - 1 : i) * o.spacing * o.scale};
}

template <class Memory>
U32 Selection(Memory& memory, U32 screen, U32 requested) {
    if (requested != 3 || !Pointer(screen, 0x1b8))
        return requested;
    auto layout = memory.Read(screen + 0x10), state = memory.Read(screen + 8);
    if (!layout || !state || !LayoutNamed(memory, *layout, "MenuOption"))
        return requested;
    const unsigned current = (*state >> 16) & 255;
    return current > 3 && current < 8 ? 2 : 4;
}

struct Hook {
    SongList::Hook helper;
    Options frame;
    U32 owner = 0, panel = 0, cursor = 0, background = 0, pass = ~0u;
    using Write = NativeInventory::Hook::Write;
    std::vector<std::vector<Write>> frames;

    template <class Memory>
    void Capture(Memory& memory, U32 screen) {
        owner = 0;
        auto layout = memory.Read(screen + 0x10);
        if (Pointer(screen, 0x1b8) && layout && LayoutNamed(memory, *layout, "MenuOption"))
            owner = screen;
    }

    template <class Memory>
    bool Place(Memory& memory, U32 node, unsigned slot, std::vector<Write>& writes) {
        auto x = memory.Read(node + PaneField::TranslateX),
             y = memory.Read(node + PaneField::TranslateY);
        if (!x || !y)
            return false;
        const float px = std::bit_cast<float>(*x), py = std::bit_cast<float>(*y);
        if (!std::isfinite(px) || !std::isfinite(py))
            return false;
        const auto target = Position(slot, frame);
        std::vector<U32> seen;
        return helper.helper.Transform(memory, node, writes, seen,
                                       {frame.scale, 0, 0, frame.scale,
                                        target[0] - px * frame.scale,
                                        target[1] - py * frame.scale});
    }

    template <class Memory>
    bool Prepare(Memory& memory, std::vector<Write>& writes) {
        const auto all = helper.Child(memory, panel + 8, "all");
        if (!all)
            return false;
        for (const char* name : {"btn_return_l", "btn_page1_g", "btn_page2_g"}) {
            const auto node = helper.Child(memory, all, name);
            if (!node || !helper.Hide(memory, node, writes))
                return false;
        }
        for (unsigned page = 0; page < 2; ++page) {
            const auto group = helper.Child(memory, all, page ? "page2_g" : "page1_g");
            if (!group)
                return false;
            for (unsigned i = page * 4; i < page * 4 + 4; ++i) {
                auto node = helper.Child(memory, group, Rows[i]);
                if (i == 2)
                    node = helper.Child(memory, helper.Child(memory, group, "grayout_freecam_g"),
                                        Rows[i]);
                if (!node)
                    return false;
                if (i == 3) {
                    if (!helper.Hide(memory, node, writes))
                        return false;
                } else if (!Place(memory, node, i, writes))
                    return false;
            }
        }
        return true;
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen) {
        pass = screen;
        if (screen != 4)
            return;
        panel = cursor = background = 0;
        if (!owner)
            return;
        frame = {x.load(),
                 y.load(),
                 scale.load(),
                 spacing.load(),
                 {description.x.load(), description.y.load(), description.scale.load()}};
        for (float v : {frame.x, frame.y, frame.scale, frame.spacing})
            if (!std::isfinite(v))
                return;
        if (frame.scale < .1f || frame.scale > 2.f || frame.spacing < 0 || frame.spacing > 120)
            return;
        auto p = memory.Read(owner + 0x10), c = memory.Read(owner + 0x18),
             b = memory.Read(owner + 0x14);
        if (!p || !c || !b || !LayoutNamed(memory, *p, "MenuOption") ||
            !LayoutNamed(memory, *c, "CursorOption") || !LayoutNamed(memory, *b, "CommonBottomBg"))
            return;
        auto bottom = memory.Read(manager + 28), top = memory.Read(manager + 20),
             bg = memory.Read(manager + 24);
        NativeInventory::Hook::Buckets from, to, back;
        if (!bottom || !top || !bg || !helper.helper.ReadQueue(memory, *bottom, from) ||
            !helper.helper.ReadQueue(memory, *top, to) ||
            !helper.helper.ReadQueue(memory, *bg, back))
            return;
        unsigned count = 0;
        bool draw_cursor = false;
        for (auto& bucket : from)
            for (auto layout : bucket) {
                count += layout == *p;
                draw_cursor |= layout == *c;
            }
        if (count != 1 || to[DrawQueue::LastPriority].size() + 1 + unsigned(draw_cursor) > 32)
            return;
        for (auto& bucket : to)
            for (auto layout : bucket)
                if (layout == *p || layout == *c)
                    return;
        panel = *p;
        cursor = *c;
        background = *b;
        std::vector<Write> probe;
        if (!Prepare(memory, probe)) {
            panel = cursor = background = 0;
            return;
        }
        for (auto& bucket : from) {
            std::erase(bucket, panel);
            std::erase(bucket, cursor);
        }
        for (auto& bucket : back)
            std::erase(bucket, background);
        to[DrawQueue::LastPriority].push_back(panel);
        if (draw_cursor)
            to[DrawQueue::LastPriority].push_back(cursor);
        for (auto [queue, buckets] :
             {std::pair{*bottom, &from}, std::pair{*top, &to}, std::pair{*bg, &back}})
            for (unsigned priority = 0; priority < 16; ++priority)
                for (unsigned i = 0; i < (*buckets)[priority].size(); ++i)
                    if (!memory.Read(DrawQueue::Entry(queue, priority, i))) {
                        panel = cursor = background = 0;
                        return;
                    }
        for (auto [queue, buckets] :
             {std::pair{*bottom, &from}, std::pair{*top, &to}, std::pair{*bg, &back}}) {
            unsigned total = 0;
            for (unsigned priority = 0; priority < 16; ++priority) {
                const auto& bucket = (*buckets)[priority];
                for (unsigned i = 0; i < bucket.size(); ++i)
                    memory.Write(DrawQueue::Entry(queue, priority, i), bucket[i]);
                memory.Write(DrawQueue::Count(queue, priority), bucket.size());
                total += bucket.size();
            }
            memory.Write(queue + DrawQueue::Total, total);
        }
    }

    template <class Memory>
    bool IsDescription(Memory& memory, U32 layout) const {
        if (!panel || !owner || memory.Read(owner + 0x10) != panel ||
            !LayoutNamed(memory, panel, "MenuOption") ||
            !LayoutNamed(memory, layout, "MessageWindow"))
            return false;
        auto state = memory.Read(owner + 8), id = memory.Read(layout + MessageField::Id);
        // Options help-message tables (native 620db8..620e08). Exclude modal
        // calibration/controller dialogs and every other screen's messages.
        return state && ((*state >> 8) & 255) == 0 && id && *id >= 0x5745 && *id <= 0x5758;
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout) {
        frames.emplace_back();
        if (!panel || pass != 3)
            return;
        std::vector<Write> writes;
        if (layout == panel) {
            if (!Prepare(memory, writes))
                return;
        } else if (layout == cursor) {
            auto state = memory.Read(owner + 8);
            if (!state)
                return;
            const unsigned selected = (*state >> 16) & 255;
            if (selected >= Rows.size())
                return;
            if (selected == 3) {
                if (!helper.Hide(memory, cursor + 8, writes))
                    return;
            } else if (!Place(memory, cursor + 8, selected, writes))
                return;
        } else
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
