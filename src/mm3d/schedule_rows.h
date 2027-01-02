// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_inventory.h"
#include "mm3d/notebook_scrollbar.h"
#include "mm3d/schedule_scroll.h"
#include "mm3d/ui_layout.h"

namespace MM3D::ScheduleRows {

using namespace NativeInventory;
constexpr U32 FirstSVC = 0xffffd4;

struct Patch {
    U32 pc, word, replacement;
};

// Verified against Restoration + HD HUD v110, not original-ROM addresses.
constexpr std::array<Patch, 14> Patches{{
    {0x5abbfc, 0xe1a04000, 0xef000000 | FirstSVC},
    {0x5ad37c, 0xe2408002, 0xe1a08000}, // initial population uses the same range
    {0x5ad380, 0xe280a006, 0xe280a008},
    {0x5abc18, 0xe2416002, 0xe1a06001}, // begin = first, using all eight allocated slots
    {0x5abc20, 0xe2817006, 0xe2817008}, // exclusive end = first + eight
    {0x5abc48, 0xe3580002, 0xe3580000}, // slot zero remains attached when stopped
    {0x5abc54, 0x0a00005f, 0xe320f000}, // also bind the former leading buffer
    {0x5b24c4, 0xe3a02000, 0xef000000 | (FirstSVC + 1)},
    {0x5b2618, 0xe3a02000, 0xef000000 | (FirstSVC + 1)},
    {0x5b25f8, 0xe3520003, 0xe3520007},                  // scroll at last visible row
    {0x5b2624, 0xe2400002, 0xe2400006},                  // pending first = selected - six
    {0x5ac0a8, 0xca00001d, 0xef000000 | (FirstSVC + 2)}, // alarm character found
    {0x5aabbc, 0xe2800004, 0xe2800008},                  // alarm-mode down arrow
    {0x5af230, 0xe2800004, 0xe2800008},                  // ordinary down arrow
}};

inline U32 Instruction(U32 pc, U32 word) {
    for (auto p : Patches)
        if (pc == p.pc && word == p.word)
            return p.replacement;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (auto p : Patches)
        if (memory.Read(p.pc) != std::optional<U32>(p.word))
            return false;
    return memory.Read(0x5ac0a4) == std::optional<U32>(0xe1500005) &&
           memory.Read(0x5ac124) == std::optional<U32>(0xecbd8b02) &&
           memory.Read(0x5abbf8) == std::optional<U32>(0xe92d5ff0) &&
           memory.Read(0x5abc00) == std::optional<U32>(0xe3a0b000) &&
           memory.Read(0x5b24c0) == std::optional<U32>(0xe8900003) &&
           memory.Read(0x5b24c8) == std::optional<U32>(0xebef7ece) &&
           memory.Read(0x5b2614) == std::optional<U32>(0xe5941500) &&
           memory.Read(0x5b261c) == std::optional<U32>(0xebef7e79);
}

inline int Window(int first, int selected, int total) {
    const int last = std::max(0, total - Visible);
    first = std::clamp(first, 0, last);
    return std::clamp(first, std::max(0, selected - Visible + 1), std::min(selected, last));
}

struct Hook {
    using Write = NativeInventory::Hook::Write;
    U32 owner = 0, layout = 0;
    int first = 0, total = 0, selected = 0;
    ScheduleScroll scroll;
    RowFocus focus;
    U32 alarm_owner = 0;
    int alarm_index = -1;

    // The native alarm lookup has already found the character and checked the
    // day/time. Keep its native position available just outside a moving window.
    bool PlaceAlarm(U32 object, int native_first, int index, bool smooth) {
        alarm_owner = object;
        alarm_index = index;
        const int buffer =
            smooth && smooth_scroll && scroll_seconds > 0 && owner == object ? Visible - 1 : 0;
        return index >= native_first - buffer;
    }

    template <class Memory>
    void DrawAlarm(Memory& memory, U32 current, bool animate, std::vector<Write>& writes) {
        if (!owner || alarm_owner != owner || layout != current ||
            memory.Read(owner + 0x38) != layout || alarm_index < 0 || alarm_index >= total)
            return;
        const U32 marker = memory.Read(owner + 0x5b0).value_or(0);
        const U32 flags = memory.Read(marker + PaneField::Flags).value_or(0);
        if (!(flags & 1) || !Named(memory, marker, "chat_seal"))
            return;

        const bool moving = animate && smooth_scroll && scroll_seconds > 0 &&
                            scroll.window.layout == layout && scroll.offset;
        const int row = alarm_index - first;
        if (!moving && (row < 0 || row >= Visible)) {
            writes.push_back({marker + PaneField::Flags, flags, flags & ~1u});
            memory.Write(marker + PaneField::Flags, flags & ~1u);
            return;
        }
        const int selected_row = int((memory.Read(owner + 0x10).value_or(~0u) >> 8) & 255) - first;
        const bool focused = row == selected_row;
        const int selection = first + selected_row;
        const float grow = focus.Height(alarm_index, selection);
        const float preceding =
            focus.Before(alarm_index, selection) - focus.Before(first, selection);
        if (!moving && !grow && !preceding)
            return;
        const auto read = [&](U32 at) { return std::bit_cast<float>(memory.Read(at).value_or(0)); };
        const float sy = read(layout + PaneField::RootOffset + PaneField::YY), pitch = RowPitch * sy;
        if (!(pitch > 0) || !std::isfinite(pitch))
            return;
        const float top = read(layout + PaneField::RootOffset + PaneField::TranslateY) + FirstRowY * sy;
        float dy = moving ? (focused ? scroll.SelectedOffset() : scroll.offset) * pitch : 0.f;
        dy += grow * (read(marker + PaneField::TranslateY) - (top + row * pitch));
        const float extra = preceding * pitch;
        NativeInventory::Hook helper;
        std::vector<U32> panes;
        std::vector<Write> shift, clip;
        if (!helper.Transform(memory, marker, shift, panes, {1, 0, 0, 1, 0, dy + extra}))
            return;
        for (const auto& w : shift)
            memory.Write(w.address, w.after);
        const auto bounds =
            scroll.DrawBounds(top, pitch, first, selection, focus, moving && !focused);
        for (U32 pane : panes)
            ClipScrollPane(memory, pane, bounds[0], bounds[1], clip);
        for (const auto& w : clip)
            memory.Write(w.address, w.after);
        writes.insert(writes.end(), shift.begin(), shift.end());
        writes.insert(writes.end(), clip.begin(), clip.end());
    }

    template <class Memory>
    void Enter(Memory& memory, U32 object) {
        const int previous_first = first;
        const U32 previous_owner = owner;
        owner = layout = 0;
        if (!Pointer(object, 0x628))
            return;
        auto up = memory.Read(object + 0x38), state = memory.Read(object + 0xc),
             selection = memory.Read(object + 0x10), pending = memory.Read(object + 0x14);
        if (!up || !state || !selection || !pending || !LayoutNamed(memory, *up, "UpSchedule"))
            return;
        total = int(*state >> 24);
        selected = int((*selection >> 8) & 255);
        if (total > 28 || (total && selected >= total))
            return;
        const int next = static_cast<std::int8_t>(*pending & 255);
        first = total ? Window(next >= 0 ? next : int((*state >> 16) & 255), selected, total) : 0;
        NativeInventory::Hook helper;
        std::vector<Write> writes;
        // Native local positions are established before world calculation. Keep
        // the first row at Y=59, in physical slot zero. The character
        // timeline, portrait, New label and seal consequently share one origin.
        for (unsigned i = 0; i < 8; ++i)
            for (U32 offset : {0x4d8u, 0x550u, 0x570u}) {
                auto p = memory.Read(object + offset + 4 * i);
                if (!p || !Pointer(*p, PaneField::Size))
                    return;
                const U32 node = *p + (offset == 0x550 ? 8 : 0); // TextNew is a layout
                auto flags = memory.Read(node + 0x84), dirty = memory.Read(node + 0x88);
                if (!flags || !dirty)
                    return;
                const float y = 59.f + 40.f * i - (offset == 0x550 ? 1.f : 0.f);
                if (!helper.Stage(memory, writes, node + 0x40, std::bit_cast<U32>(y)) ||
                    !helper.Stage(memory, writes, node + 0x84, *flags | 0x200u) ||
                    !helper.Stage(memory, writes, node + 0x88, *dirty & ~0x200u))
                    return;
            }

        // Commit the pending scroll before population; no deferred animation is
        // needed to finish this transition. Preserve unrelated packed bytes.
        helper.Stage(memory, writes, object + 0xc, (*state & 0xff00ffffu) | (U32(first) << 16));
        helper.Stage(memory, writes, object + 0x14, (*pending & 0xffffff00u) | 255u);
        if (object == previous_owner)
            scroll.BeforeBind(memory, object, *up, previous_first, first, total);
        for (auto w : writes)
            memory.Write(w.address, w.after);
        owner = object;
        layout = *up;
    }

    template <class Memory>
    void TrackScroll(Memory& memory, U32 panel, std::uint64_t frame, std::int64_t now) {
        if (!smooth_scroll || scroll_seconds <= 0 || !owner || !panel ||
            memory.Read(owner + 0x44) != panel || memory.Read(owner + 0x38) != layout ||
            total <= Visible) {
            scroll = {};
            return;
        }
        NotebookRows::ScrollWindow next;
        next.owner = owner;
        next.layout = layout;
        next.total = total;
        next.count = Visible;
        next.first = first;
        next.selection = int((memory.Read(owner + 0x10).value_or(0) >> 8) & 255);
        next.entries = memory.Read(owner + 0x3d8).value_or(0);
        if (std::abs(next.first - scroll.window.first) >= Visible)
            scroll = {};
        // Native selection can advance a frame before the pending window commits.
        scroll.TrackSchedule(next, frame, now, scroll_seconds);
    }

    // Apply after expanded-row placement and before the editor's grid pose.
    template <class Memory>
    void Slide(Memory& memory, U32 current, std::vector<Write>& writes) {
        if (!owner || !layout)
            return;
        bool moving =
            scroll.offset && smooth_scroll && scroll_seconds > 0 && scroll.window.layout == layout;
        const U32 state = memory.Read(owner + 0x10).value_or(~0u);
        const int rank = (moving ? scroll.window.selection : int((state >> 8) & 255)) - first;
        const int selection = first + rank;
        const float growth =
            focus.Before(first + Visible, selection) - focus.Before(first, selection);
        if (!moving && !growth)
            return;
        const bool cursor =
            current == memory.Read(owner + 0x508) || current == memory.Read(owner + 0x514);
        if (current != layout && !cursor)
            return;
        const U32 player = memory.Read(owner + 0x5c4).value_or(0);
        if (moving && player && (memory.Read(player + 8).value_or(0) & 255)) {
            const U32 animation = memory.Read(player + 0xc).value_or(0);
            if (animation && DialogueScale::Name(memory, memory.Read(animation + 8).value_or(0),
                                                 "out_up_schedule_anim")) {
                scroll = {};
                moving = false;
                if (!growth)
                    return;
            }
        }
        const auto read = [&](U32 at) { return std::bit_cast<float>(memory.Read(at).value_or(0)); };
        const float sy = read(layout + PaneField::RootOffset + PaneField::YY), pitch = RowPitch * sy;
        if (!(pitch > 0.f) || !std::isfinite(pitch))
            return;
        const float top = read(layout + PaneField::RootOffset + PaneField::TranslateY) + FirstRowY * sy;
        const auto bounds = scroll.DrawBounds(top, pitch, first, selection, focus, moving);
        const float dy = moving ? scroll.offset * pitch : 0.f;
        const float selected_dy = moving ? scroll.SelectedOffset() * pitch : 0.f;
        NativeInventory::Hook helper;
        std::vector<U32> seen;

        struct FadingPane {
            U32 pane;
            float opacity;
            bool focused;
        };

        std::vector<FadingPane> fading;
        std::vector<Write> moved, detail;
        std::array<std::size_t, Visible + 1> boundaries{};
        for (int i = 0; i < Visible; ++i) {
            boundaries[i] = seen.size();
            if (cursor && i != rank)
                continue;
            const bool focused = i == rank;
            const float grow = focus.Height(first + i, selection);
            const float extra = focus.Before(first + i, selection) - focus.Before(first, selection);
            if (!moving && !grow && !extra)
                continue;
            const U32 slot = memory.Read(owner + 0x4d8 + 4 * i).value_or(0);
            if (!slot)
                continue;
            const float shift = (focused ? selected_dy : dy) + extra * pitch;
            const float ty = shift - grow * read(slot + PaneField::TranslateY);
            // ScheChr's three_day_base_g starts at X=43, with char_seal centered at -22.
            const float portrait_x =
                read(slot + PaneField::TranslateX) + 21.f * read(slot + PaneField::XX);
            const auto map = [&](bool portrait) {
                const float gx = portrait ? grow : 0.f;
                return NativeInventory::Hook::Affine{1 + gx, 0, 0, 1 + grow, -gx * portrait_x, ty};
            };
            if (cursor) {
                if (!helper.Transform(memory, current + 8, moved, seen, map((state & 255) == 0)))
                    return;
                continue;
            }
            if (!helper.Transform(memory, slot, moved, seen, map(false)))
                return;
            const float visibility =
                moving && !focused
                                         ? VisibleFraction(read(slot + PaneField::TranslateY) + shift,
                                                           pitch * (1 + grow), bounds)
                                         : 1.f;
            const float opacity =
                moving ? std::min(visibility, scroll.PortraitOpacity(first + i)) : 1.f;
            if (moving || grow) {
                for (auto j = boundaries[i]; j < seen.size(); ++j) {
                    const U32 node = seen[j];
                    if (!Named(memory, node, "char_seal") &&
                        !Named(memory, node, "char_seal_effect_pane"))
                        continue;
                    // The portrait can be attached through a native group reference.
                    // Transform follows the same bindings as the renderer.
                    std::vector<U32> art;
                    std::vector<Write> horizontal;
                    if (!helper.Transform(memory, node, horizontal, art,
                                          {1 + grow, 0, 0, 1, -grow * portrait_x, 0}))
                        return;
                    for (auto& w : horizontal) {
                        // The vertical pose is already staged by the row transform.
                        if (w.before != w.after)
                            detail.push_back(w);
                    }
                    if (moving)
                        for (U32 pane : art)
                            if (memory.Read(pane + PaneField::Geometry).value_or(0))
                                fading.push_back({pane, opacity, focused});
                }
            }
            for (U32 off : {0x570u, 0x550u}) {
                const U32 node = memory.Read(owner + off + 4 * i).value_or(0);
                const auto start = seen.size();
                if (node && !helper.Transform(memory, node + (off == 0x550 ? 8 : 0), moved, seen,
                                              map(true)))
                    return;
                if (moving)
                    for (auto j = start; j < seen.size(); ++j)
                        if (memory.Read(seen[j] + 0x28).value_or(0))
                            fading.push_back({seen[j], opacity, focused});
            }
        }
        boundaries.back() = seen.size();
        for (const auto& w : moved)
            memory.Write(w.address, w.after);
        const auto full_bounds = scroll.DrawBounds(top, pitch, first, selection, focus, false);
        for (const auto& [pane, opacity, focused] : fading) {
            // The selected row can be pinned at an edge where the other rows
            // pass behind it. Measure its panes against the full window.
            const float alpha =
                std::min(opacity, PaneVisibility(memory, pane, focused ? full_bounds : bounds));
            if (alpha < 1.f)
                helper.Stage(memory, detail, pane + PaneField::Alpha,
                             std::bit_cast<U32>(read(pane + PaneField::Alpha) * alpha));
        }
        if (moving && !cursor)
            for (int i = 0; i < Visible; ++i) {
                if (i == rank)
                    continue;
                for (auto j = boundaries[i]; j < boundaries[i + 1]; ++j)
                    ClipScrollPane(memory, seen[j], bounds[0], bounds[1], detail);
            }
        for (const auto& w : detail)
            memory.Write(w.address, w.after);
        writes.insert(writes.end(), moved.begin(), moved.end());
        writes.insert(writes.end(), detail.begin(), detail.end());
    }

    template <class Memory>
    bool Expand(Memory& memory, U32 current, NativeInventory::Hook& helper,
                std::vector<Write>& writes) {
        if (!owner || !layout)
            return true;
        auto up = memory.Read(owner + 0x38);
        if (!up || *up != layout || !LayoutNamed(memory, layout, "UpSchedule"))
            return true;
        auto cursor = memory.Read(owner + 0x508);
        std::vector<U32> seen;
        if (cursor && current == *cursor) {
            auto node = memory.Read(owner + 0x54c), selection = memory.Read(owner + 0x10);
            if (!node || !selection || !Named(memory, *node, "all"))
                return false;
            const int row = int((*selection >> 8) & 255) - first;
            if (row < 0 || row >= Visible || first + row >= total)
                return false;
            auto anchor = memory.Read(owner + 0x4d8 + 4 * row);
            if (!anchor || !Pointer(*anchor, PaneField::Size))
                return false;
            auto row_y = memory.Read(*anchor + PaneField::TranslateY),
                 scale = memory.Read(*anchor + PaneField::YY),
                 y = memory.Read(*node + PaneField::TranslateY);
            if (!row_y || !scale || !y)
                return false;
            // Native scrolling bakes animation offsets into the cursor's base
            // transform (+90); local Y alone cannot recover its rendered origin.
            // Align world-to-world with the actual selected slot. CursorScheFrame
            // rootall supplies -6, and the character-column animation adds +3.
            const float inset = (*selection & 255) == 0 ? -3.f : -6.f;
            const float target =
                std::bit_cast<float>(*row_y) + inset * std::bit_cast<float>(*scale);
            const float dy = target - std::bit_cast<float>(*y);
            return helper.Transform(memory, *node, writes, seen, {1, 0, 0, 1, 0, dy});
        }
        if (current != layout)
            return true;
        auto by = memory.Read(layout + PaneField::RootOffset + PaneField::TranslateY),
             sy = memory.Read(layout + PaneField::RootOffset + PaneField::YY);
        if (!by || !sy)
            return false;
        const float base = std::bit_cast<float>(*by), scale = std::bit_cast<float>(*sy);
        if (!std::isfinite(base) || !std::isfinite(scale) || scale <= 0)
            return false;
        // UpSchedule out tracks move slots 0..6 from X=0 to +400, with
        // starts at frames 2..8 and two-frame travel. Slot 7 has no track.
        // Recover the native clock, then apply the same stagger to all eight
        // visible slots, directed left, within the native clip duration. Leave entrance/scroll clips alone.
        bool exiting = false;
        auto player = memory.Read(owner + 0x5c4);
        if (player && Pointer(*player, 0x18)) {
            auto animation = memory.Read(*player + 0xc);
            if (animation && Pointer(*animation, 0x18)) {
                auto name = memory.Read(*animation + 8);
                exiting = name && DialogueScale::Name(memory, *name, "out_up_schedule_anim");
            }
        }
        const int selection = int((memory.Read(owner + 0x10).value_or(~0u) >> 8) & 255);
        const float extra =
            RowPitch * (focus.Before(first + Visible, selection) - focus.Before(first, selection));
        std::array<float, 8> row_dx{};
        if (exiting) {
            auto root_x = memory.Read(layout + PaneField::RootOffset + PaneField::TranslateX),
                 root_sx = memory.Read(layout + PaneField::RootOffset + PaneField::XX);
            if (!root_x || !root_sx)
                return false;
            const float origin_x = std::bit_cast<float>(*root_x),
                        sx = std::bit_cast<float>(*root_sx);
            if (!std::isfinite(origin_x) || !std::isfinite(sx) || sx <= 0)
                return false;
            float frame = 2.f;
            std::array<float, 8> native_x{};
            for (unsigned i = 0; i < 8; ++i) {
                auto anchor = memory.Read(owner + 0x4d8 + 4 * i);
                if (!anchor)
                    return false;
                // Animation is baked into the world matrix, not local pos.x.
                // Local X can remain zero throughout the entire exit clip.
                auto x = memory.Read(*anchor + PaneField::TranslateX);
                if (!x)
                    return false;
                native_x[i] = (std::bit_cast<float>(*x) - origin_x) / sx;
                if (!std::isfinite(native_x[i]) || native_x[i] < -.01f || native_x[i] > 400.01f)
                    return false;
                if (i < 7 && native_x[i] > 0)
                    frame =
                        std::max(frame, float(i + 2) + 2.f * std::min(native_x[i] / 400.f, 1.f));
            }
            for (unsigned i = 0; i < 8; ++i) {
                const float start = 2.f + 6.f * float(i) / 7.f;
                const float target = -400.f * std::clamp((frame - start) / 2.f, 0.f, 1.f);
                row_dx[i] = (target - native_x[i]) * sx;
                for (U32 offset : {0x4d8u, 0x570u}) {
                    auto node = memory.Read(owner + offset + 4 * i);
                    if (!node)
                        return false;
                    if (!helper.Transform(memory, *node, writes, seen, {1, 0, 0, 1, row_dx[i], 0}))
                        return false;
                }
            }
        }

        // Native footer starts below four rows (Y=220); extend by four pitches.
        std::vector<U32> pending{layout + 8}, visited;
        while (!pending.empty()) {
            U32 node = pending.back();
            pending.pop_back();
            if (!Pointer(node, PaneField::Size) || visited.size() > 256 ||
                std::find(visited.begin(), visited.end(), node) != visited.end())
                return false;
            visited.push_back(node);
            // Initialization still uses the native four-row arrow condition;
            // normalize visibility here as well as in both update functions.
            const bool up_arrow = Named(memory, node, "direct_up"),
                       down_arrow = Named(memory, node, "direct_down");
            if (up_arrow || down_arrow) {
                auto flags = memory.Read(node + PaneField::Flags);
                if (!flags)
                    return false;
                const bool visible = up_arrow ? first > 0 : first + Visible < total;
                if (!helper.Stage(memory, writes, node + PaneField::Flags,
                                  visible ? *flags | 1u : *flags & ~1u))
                    return false;
            }
            bool footer =
                Named(memory, node, "display") || Named(memory, node, "line_decoration") ||
                Named(memory, node, "direct_down") || Named(memory, node, "bb_for_icon_pane");
            if (footer) {
                if (!helper.Transform(memory, node, writes, seen,
                                      {1, 0, 0, 1, 0, (160.f + extra) * scale}))
                    return false;
                continue;
            }
            if (Named(memory, node, "current_time_pane1")) {
                const float origin = base + 61.f * scale, stretch = (337.f + extra) / 177.f;
                if (!helper.Transform(memory, node, writes, seen,
                                      {1, 0, 0, stretch, 0, origin * (1 - stretch)}))
                    return false;
                continue;
            }
            auto children = memory.Read(node + PaneField::Children),
                 count = memory.Read(node + PaneField::ChildCount);
            if (!children || !count || *count > 64)
                return false;
            for (unsigned i = 0; i < *count; ++i) {
                auto child = memory.Read(*children + 4 * i);
                if (!child)
                    return false;
                pending.push_back(*child);
            }
        }

        // Same ScrollBar resource as Events, but a separate owner/member and a
        // eight-character range. Stage all modifications for exact draw restoration.
        auto bar = memory.Read(owner + 0x5c0);
        if (!bar || !LayoutNamed(memory, *bar, "ScrollBar"))
            return false;
        const float displayed_first =
            float(first) - (smooth_scroll && scroll_seconds > 0 ? scroll.offset : 0.f);
        const float fraction =
            total > Visible ? std::clamp(displayed_first / float(total - Visible), 0.f, 1.f) : 0.f;
        const float coverage = total > Visible ? float(Visible) / float(total) : 1.f;
        if (!NotebookScrollbar::Resize(memory, *bar, helper, writes, base + (396.f + extra) * scale,
                                       fraction, coverage))
            return false;

        // TextNew layouts are recycled independently from their row anchors.
        // A newly revealed badge can still have its previous world origin;
        // allow the full eight-slot span, including the final row.
        // Optional badges must not invalidate the footer, time line or scroll
        // track: that would put the footer back at the native four-row height.
        for (unsigned i = 0; i < 8; ++i) {
            auto icon = memory.Read(owner + 0x4d8u + 4 * i),
                 badge = memory.Read(owner + 0x550u + 4 * i);
            if (!icon || !badge || !Pointer(*icon, PaneField::Size) ||
                !LayoutNamed(memory, *badge, "TextNew"))
                continue;
            auto icon_y = memory.Read(*icon + PaneField::TranslateY),
                 badge_y = memory.Read(*badge + PaneField::RootOffset + PaneField::TranslateY);
            if (!icon_y || !badge_y)
                continue;
            const float dy = std::bit_cast<float>(*icon_y) - std::bit_cast<float>(*badge_y);
            if (!std::isfinite(dy) || std::abs(dy) > float(Visible + 1) * 40.f * scale)
                continue;
            // Transform can fail after staging writes. Commit a badge only
            // after its complete subtree validates, preserving all core work.
            std::vector<Write> badge_writes;
            auto badge_seen = seen;
            if (!helper.Transform(memory, *badge + 8, badge_writes, badge_seen,
                                  {1, 0, 0, 1, row_dx[i], dy}))
                continue;
            writes.insert(writes.end(), badge_writes.begin(), badge_writes.end());
            seen = std::move(badge_seen);
        }
        return true;
    }
};
}
