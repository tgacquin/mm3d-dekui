// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/notebook_scroll.h"
#include "mm3d/pause_icon_focus.h"
#include "mm3d/ui_layout.h"

namespace MM3D::ScheduleRows {

using namespace NativeInventory;
inline std::atomic<bool> smooth_scroll{true};
inline std::atomic<bool> enlarge_selected{false};
inline std::atomic<float> scroll_seconds{.1f};
constexpr int Visible = 8;
constexpr float RowPitch = 40.f, FirstRowY = 59.f;
constexpr float SelectedGrowth = .125f;

// Accumulate the animated heights in character order. Rebinding a visible
// slot during scrolling must not transfer its enlargement to another character.
struct RowFocus {
    PauseIconFocus::Hook motion;
    std::array<float, 29> prefix{};
    std::uint64_t pass = 0;
    int count = 0;

    void Track(U32 layout, int total, int selected, std::uint64_t frame, std::int64_t now,
               float seconds) {
        if (!enlarge_selected || !layout || selected < 0 || selected >= total || total > 28) {
            motion.owner = 0;
            return;
        }
        motion.Track(layout, selected, now, seconds, pass + 1 != frame || count != total);
        pass = frame;
        count = total;
        for (unsigned i = 0; i < motion.Slots; ++i)
            prefix[i + 1] = prefix[i] + SelectedGrowth * motion.transitions[i].Amount(now, seconds);
    }

    float Before(int index, int selection) const {
        if (!enlarge_selected)
            return 0;
        if (!motion.owner)
            return selection >= 0 && selection < 28 && index > selection ? SelectedGrowth : 0.f;
        return prefix[std::clamp(index, 0, 28)];
    }

    float Height(int index, int selection) const {
        return Before(index + 1, selection) - Before(index, selection);
    }
};

inline float VisibleFraction(float start, float height, const std::array<float, 2>& bounds) {
    return std::clamp((std::min(start + height, bounds[1]) - std::max(start, bounds[0])) / height,
                      0.f, 1.f);
}

// Measure each visible sprite before cropping. A stamp at the bottom of a
// row may only have a pixel on screen while much of the row is still visible.
template <class Memory>
float PaneVisibility(Memory& memory, U32 pane, const std::array<float, 2>& bounds) {
    const U32 rect = memory.Read(pane + PaneField::Geometry).value_or(0);
    const auto read = [&](U32 at) { return std::bit_cast<float>(memory.Read(at).value_or(0)); };
    const float sy = read(pane + PaneField::YY), height = sy * read(rect + RectField::Height);
    const float start = read(pane + PaneField::TranslateY) + sy * read(rect + RectField::Y);
    return height && std::isfinite(start + height)
               ? VisibleFraction(std::min(start, start + height), std::abs(height), bounds)
               : 1.f;
}

// Schedule art consists of flat sprite panes. Crop the moving quad and its
// vertical texture coordinates together. Keep shared atlas geometry intact.
template <class Memory>
void ClipScrollPane(Memory& memory, U32 pane, float top, float bottom,
                    std::vector<Hook::Write>& writes) {
    const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
    if (!geo)
        return;
    const auto read = [&](U32 at) {
        return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000));
    };
    const float sy = read(pane + PaneField::YY), y = read(geo + RectField::Y),
                h = read(geo + RectField::Height);
    const float start = read(pane + PaneField::TranslateY) + sy * y, end = start + sy * h;
    if (!std::isfinite(start) || !std::isfinite(end) || end == start)
        return;
    const float lo = std::max(top, std::min(start, end)),
                hi = std::min(bottom, std::max(start, end));
    NativeInventory::Hook helper;
    if (hi <= lo) {
        if (auto flags = memory.Read(pane + PaneField::Flags))
            helper.Stage(memory, writes, pane + PaneField::Flags, *flags & ~PaneField::Visible);
        return;
    }
    if (hi - lo >= std::abs(end - start))
        return;
    const float first = end > start ? lo : hi, ratio = (hi - lo) / std::abs(end - start);
    helper.Stage(memory, writes, pane + PaneField::YY, std::bit_cast<U32>(sy * ratio));
    helper.Stage(memory, writes, pane + PaneField::TranslateY,
                 std::bit_cast<U32>(first - sy * ratio * y));
    const auto type = memory.Read(geo + 4).value_or(0) & 65535;
    if (type != 6 && type != 7)
        return;
    const float v = read(geo + 0x2c), dv = read(geo + 0x34),
                fraction = (first - start) / (end - start);
    for (U32 row : {PaneField::UvTransform, PaneField::UvSecondRow}) {
        const float basis = read(pane + row + 4), translation = read(pane + row + 8);
        if (!std::isfinite(v + dv + basis + translation))
            continue;
        helper.Stage(memory, writes, pane + row + 4, std::bit_cast<U32>(basis * ratio));
        helper.Stage(memory, writes, pane + row + 8,
                     std::bit_cast<U32>(translation + basis * (v * (1 - ratio) + dv * fraction)));
    }
}

struct ScheduleScroll : NotebookRows::EventScroll {
    // The binder can recycle every physical slot on one input. Track the
    // short fade by character-list index so repeated inputs keep its progress.
    std::array<std::optional<std::int64_t>, 28> portrait_starts{};

    void TrackSchedule(const NotebookRows::ScrollWindow& next, std::uint64_t frame,
                       std::int64_t now, float seconds) {
        const int old_first = window.first;
        const bool moved = old_first != next.first;
        Track(next, frame, now, seconds, false);
        if (!offset) {
            portrait_starts = {};
            return;
        }
        if (!moved)
            return;
        for (int i = 0; i < int(portrait_starts.size()); ++i) {
            if (i < next.first || i >= next.first + Visible)
                portrait_starts[i].reset();
            else if (i < old_first || i >= old_first + Visible)
                portrait_starts[i] = now;
        }
    }

    float PortraitOpacity(int index) const {
        if (index < 0 || index >= int(portrait_starts.size()) || !portrait_starts[index])
            return 1.f;
        const float duration = std::min(66667.f, scroll_seconds.load() * 1e6f);
        return duration > 0 ? std::clamp(float(last - *portrait_starts[index]) / duration, 0.f, 1.f)
                            : 1.f;
    }

    float SelectedOffset() const {
        const int rank = window.selection - window.first;
        if (rank < 0 || rank >= Visible)
            return offset;
        return std::clamp(offset, float(-rank), float(Visible - 1 - rank));
    }

    // As the selected row enters, keep its whole slot available inside the
    // grid. The adjacent moving rows slide behind it, including recycled rows.
    std::array<float, 2> DrawBounds(float top, float pitch, int first, int selection,
                                    const RowFocus& focus, bool exclude_pinned) const {
        const float pinned = exclude_pinned ? SelectedOffset() : offset;
        const int begin = first + (offset < pinned), end = first + Visible - (offset > pinned);
        const auto edge = [&](int index) {
            return top + pitch * (index - first + focus.Before(index, selection) -
                                  focus.Before(first, selection));
        };
        return {edge(begin), edge(end)};
    }

    template <class Memory>
    void BeforeBind(Memory& memory, U32 owner, U32 layout, int old_first, int next, int total) {
        if (!smooth_scroll || scroll_seconds <= 0 || next == old_first || owner != window.owner ||
            layout != window.layout || total != window.total ||
            std::abs(next - old_first) >= Visible)
            return;
        const auto read = [&](U32 at) { return std::bit_cast<float>(memory.Read(at).value_or(0)); };
        for (int rank = 0; rank < Visible; ++rank) {
            const int index = old_first + rank;
            if (index >= total || (index >= next && index < next + Visible) ||
                std::ranges::any_of(leaving, [&](const auto& row) { return row.index == index; }))
                continue;
            const U32 slot = memory.Read(owner + 0x4d8 + 4 * rank).value_or(0);
            if (!slot)
                continue;
            LeavingRow row{index,
                           {},
                           {read(layout + PaneField::RootOffset + PaneField::TranslateX),
                            read(slot + PaneField::TranslateY),
                            read(layout + PaneField::RootOffset + PaneField::XX),
                            read(layout + PaneField::RootOffset + PaneField::YY)}};
            // Reverse native submission draws the seal and New badge above the timeline.
            const U32 badge = memory.Read(owner + 0x550 + 4 * rank).value_or(0),
                      seal = memory.Read(owner + 0x570 + 4 * rank).value_or(0);
            if (badge && !row.art.CaptureNode(memory, badge + 8))
                continue;
            if (seal && !row.art.CaptureNode(memory, seal))
                continue;
            if (row.basis[2] > 0 && row.basis[3] > 0 && row.art.CaptureNode(memory, slot) &&
                !row.art.panes.empty())
                leaving.push_back(std::move(row));
        }
    }

    template <class Memory>
    U32 DrawEdge(Memory& memory, NotebookPrompt::Hook::Frame& frame, U32 root, U32 sp,
                 const RowFocus& focus) const {
        if (!offset || !smooth_scroll || scroll_seconds <= 0)
            return root;
        const auto read = [&](U32 off) {
            return std::bit_cast<float>(memory.Read(window.layout + 8 + off).value_or(0));
        };
        const float sx = read(PaneField::XX), sy = read(PaneField::YY), pitch = RowPitch * sy,
                    top = read(PaneField::TranslateY) + FirstRowY * sy;
        const auto bounds = DrawBounds(top, pitch, window.first, window.selection, focus, true);
        for (const auto& row : leaving) {
            const float grow = focus.Height(row.index, window.selection);
            const float extra = focus.Before(row.index, window.selection) -
                                focus.Before(window.first, window.selection);
            const float y = top + (row.index - window.first + offset + extra) * pitch;
            const float visibility = VisibleFraction(y, pitch * (1 + grow), bounds);
            if (visibility <= 0)
                continue;
            const float xscale = sx / row.basis[2], yscale = sy * (1 + grow) / row.basis[3];
            const U32 ghost = row.art.Draw(memory, frame, root, frame.sp ? root : sp,
                                           read(PaneField::TranslateX) - row.basis[0] * xscale,
                                           y - row.basis[1] * yscale, xscale, yscale, 1.f);
            if (ghost == root)
                continue;
            const U32 list = memory.Read(ghost + 0x14).value_or(0);
            std::vector<NativeInventory::Hook::Write> clip;
            // The snapshot has flattened the native groups. Its character art
            // occupies the portrait column to the left of day one's X=43.
            const float portrait_x = read(PaneField::TranslateX) + 21.f * sx,
                        day_x = read(PaneField::TranslateX) + 43.f * sx;
            NativeInventory::Hook helper;
            for (unsigned i = 0; i < row.art.panes.size(); ++i) {
                const U32 pane = memory.Read(list + 4 + i * 4).value_or(0);
                const U32 rect = memory.Read(pane + PaneField::Geometry).value_or(0);
                const auto value = [&](U32 at) {
                    return std::bit_cast<float>(memory.Read(at).value_or(0));
                };
                const float x = value(pane + PaneField::TranslateX), xx = value(pane + PaneField::XX),
                            xy = value(pane + PaneField::XY);
                const float cx =
                    x + xx * (value(rect + RectField::X) + .5f * value(rect + RectField::Width)) +
                    xy * (value(rect + RectField::Y) + .5f * value(rect + RectField::Height));
                if (cx < day_x) {
                    helper.Stage(
                        memory, clip, pane + PaneField::Alpha,
                        std::bit_cast<U32>(value(pane + PaneField::Alpha) *
                                           std::min(visibility, PaneVisibility(memory, pane, bounds))));
                    if (grow) {
                        for (U32 j = 0; j < 3; ++j)
                            helper.Stage(
                                memory, clip, pane + PaneField::XX + 4 * j,
                                std::bit_cast<U32>(value(pane + PaneField::XX + 4 * j) * (1 + grow)));
                        helper.Stage(memory, clip, pane + PaneField::TranslateX,
                                     std::bit_cast<U32>(x + grow * (x - portrait_x)));
                    }
                }
                ClipScrollPane(memory, pane, bounds[0], bounds[1], clip);
            }
            for (const auto& w : clip) {
                frame.writes.push_back(w);
                memory.Write(w.address, w.after);
            }
            root = ghost;
        }
        return root;
    }
};
}
