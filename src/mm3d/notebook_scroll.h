// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/notebook_row_art.h"
#include "mm3d/ui_layout.h"

namespace MM3D::NotebookRows {

inline std::atomic<bool> smooth_scroll{true};
inline std::atomic<float> scroll_seconds{.1f};

struct ScrollWindow {
    U32 owner{}, layout{}, entries{};
    int first{}, count{}, selection{}, total{};
    bool expanded{};
    std::array<U32, 10> rows{};
};

struct EventScroll {
    ScrollWindow window;
    std::uint64_t pass{};
    std::int64_t start{}, last{};
    float from{}, offset{};

    struct LeavingRow {
        int index;
        RowArt art;
        std::array<float, 4> basis; // Captured root X, Y, scale X and scale Y.
    };

    std::vector<LeavingRow> leaving;

    float OffsetAt(std::int64_t now, float seconds) const {
        if (seconds <= 0 || from == 0)
            return 0;
        const float t = std::clamp(float(now - start) / (seconds * 1e6f), 0.f, 1.f);
        return from * (1.f - t * t * (3.f - 2.f * t));
    }

    void Track(const ScrollWindow& next, std::uint64_t frame, std::int64_t now, float seconds,
               bool require_selection_change = true) {
        const bool same = window.layout == next.layout && window.owner == next.owner &&
                          window.entries == next.entries && window.count == next.count &&
                          window.total == next.total && window.expanded == next.expanded &&
                          pass + 1 == frame && now >= last && seconds > 0;
        if (!same)
            from = 0;
        else if (next.first != window.first) {
            from = (!require_selection_change || next.selection != window.selection)
                       ? OffsetAt(now, seconds) + float(next.first - window.first)
                       : 0.f;
            start = now;
        }
        offset = OffsetAt(now, seconds);
        if (!offset) {
            from = 0;
            leaving.clear();
        } else
            std::erase_if(leaving, [&](const auto& r) {
                return r.index >= next.first && r.index < next.first + next.count;
            });
        window = next;
        pass = frame;
        last = now;
    }

    // Save only the edge rows this input can recycle, before the guest binder
    // overwrites their localized glyphs. The tenth row is already a snapshot.
    template <class Memory>
    void BeforeBind(Memory& memory, U32 owner, const RowArt& extra,
                    const std::array<float, 4>& extra_basis) {
        if (!smooth_scroll || scroll_seconds <= 0 || owner != window.owner || !window.count)
            return;
        const auto state = memory.Read(owner + 0x254);
        if (!state || memory.Read(owner + 0x68) != window.entries ||
            memory.Read(owner + 0x34) != window.layout)
            return;
        const int selection = (*state >> 8) & 255, step = selection - window.selection;
        const int raw = static_cast<std::int8_t>(*state & 255);
        if (!step || (window.expanded ? std::clamp(raw, 0, std::max(0, window.total - window.count))
                                      : raw) == window.first)
            return;
        for (int i = 0; i < std::min(std::abs(step), window.count); ++i) {
            const int rank = step > 0 ? i : window.count - i - 1, index = window.first + rank;
            if (std::any_of(leaving.begin(), leaving.end(),
                            [&](const auto& r) { return r.index == index; }))
                continue;
            LeavingRow row{index, {}, {}};
            if (const U32 layout = window.rows[rank]) {
                row.art.Capture(memory, layout);
                unsigned j = 0;
                for (U32 off :
                     {PaneField::TranslateX, PaneField::TranslateY, PaneField::XX, PaneField::YY})
                    row.basis[j++] =
                        std::bit_cast<float>(memory.Read(layout + 8 + off).value_or(0));
            } else if (window.expanded && !extra.words.empty()) {
                row.art = extra;
                row.basis = extra_basis;
            }
            if (!row.art.words.empty() && row.basis[2] > 0 && row.basis[3] > 0)
                leaving.push_back(std::move(row));
        }
    }

    bool HasLeavingBelow(int index) const {
        return smooth_scroll && offset &&
               std::ranges::any_of(leaving, [&](const auto& row) { return row.index > index; });
    }

    float Visibility(int rank) const {
        const float position = float(rank) + offset;
        return std::clamp(std::min(position + 1.f, float(window.count) - position), 0.f, 1.f);
    }

    template <class Memory>
    U32 DrawLeaving(Memory& memory, NotebookPrompt::Hook::Frame& frame, U32 root, U32 sp) const {
        if (!offset || leaving.empty())
            return root;
        const auto read = [&](U32 off) {
            return std::bit_cast<float>(memory.Read(window.layout + 8 + off).value_or(0));
        };
        const float sx = read(PaneField::XX), sy = read(PaneField::YY),
                    x = read(PaneField::TranslateX) + 212.f * sx;
        const float y = read(PaneField::TranslateY) + (window.expanded ? 51.f : -25.f) * sy;
        for (const auto& row : leaving) {
            const float rank = float(row.index - window.first) + offset;
            const float visibility = Visibility(row.index - window.first);
            const float pitch = 38.f * sy, center = y + rank * pitch;
            if (center + pitch * .5f <= 0 || center - pitch * .5f >= 240.f ||
                (visibility <= 0 && (!row.art.color_pane || hide_event_colors)))
                continue;
            const float scale_x = sx / row.basis[2], scale_y = sy / row.basis[3];
            root = row.art.Draw(
                memory, frame, root, frame.sp ? root : sp, x - scale_x * row.basis[0],
                center - scale_y * row.basis[1], scale_x, scale_y, 1.f, false, nullptr,
                EventCell{center, pitch}, visibility,
                row.index >= window.first + window.count && !HasLeavingBelow(row.index));
        }
        return root;
    }
};
}
