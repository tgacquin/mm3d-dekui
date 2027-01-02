// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <bit>
#include <mutex>
#include "mm3d/message_interpolation.h"
#include "mm3d/message_layout.h"
#include "mm3d/notebook_popup_paper.h"
#include "mm3d/notebook_popups.h"
#include "mm3d/ui_layout.h"

namespace MM3D::NotebookPopups {

namespace MI = MM3D::MessageInterpolation;

struct Plate {
    MI::Panel pane{};
    std::uint64_t frame{};
    std::uint32_t epoch{};
};

inline std::mutex lock;
inline Plate active;

inline bool Fits(const Plate& p, const MI::Values& u, std::uint64_t frame, unsigned epoch) {
    if (p.epoch != epoch || p.frame > frame || frame - p.frame > 1 || !p.pane.source[0])
        return false;
    for (unsigned r = 0; r < 3; r++)
        for (unsigned c = 0; c < 4; c++)
            if (!MI::Near(p.pane.transform[r][c], u[11 + r][c], .02f))
                return false;
    for (unsigned r = 0; r < 2; r++)
        for (unsigned c = 0; c < 4; c++)
            if (!MI::Near(p.pane.uv[r][c], u[94 + r][c], .00001f))
                return false;
    return true;
}

// MessageWindow's plate material has a separate 224/255 alpha multiplier.
// Neutralize that constant for this draw only. Leave animated pane alpha alone.
template <class Memory, class Edits>
void NeutralizePlateAlpha(Memory& guest, Edits& edits, std::uint32_t geo) {
    const auto flags = guest.Read(geo + 0xc);
    if (!flags)
        return;
    const unsigned corners = (*flags & 0x00ffff00u) ? 1 : 4;
    for (unsigned i = 0; i < corners; i++) {
        const auto addr = geo + 0x48 + i * 16;
        const auto bits = guest.Read(addr);
        if (!bits || !MI::Near(std::bit_cast<float>(*bits), 224.f / 255.f, .0001f))
            continue;
        edits.push_back({addr, *bits, 0x3f800000});
        guest.Write(addr, 0x3f800000);
    }
}

// Set the solid paper to 94% while preserving edge coverage. The native
// pane still multiplies this mask by its animated fade each frame.
inline constexpr unsigned char PaperAlpha(unsigned alpha, unsigned center) {
    constexpr unsigned target = (255 * 94 + 50) / 100;
    return center ? static_cast<unsigned char>((std::min(alpha, center) * target + center / 2) /
                                               center)
                  : 0;
}

inline std::array<unsigned char, 4> Ink(float v, unsigned char alpha) {
    // One period of the dark stripe behind the notebook's Event Notes.
    constexpr int red[] = {45, 45, 45, 45, 44, 42, 40, 39, 39, 39, 39, 40, 41, 44};
    const auto r = static_cast<unsigned char>(red[int(v * 16 * 14) % 14]);
    return {r, static_cast<unsigned char>(r - 12), static_cast<unsigned char>(r - 20), alpha};
}

template <class Memory, class Edits>
void CapturePlate(Memory& guest, Edits& edits, U window, T now, std::uint64_t frame,
                  unsigned epoch) {
    if (!displayed.id || displayed.box != window ||
        !displayed.Matches(window, guest.Read(window + MessageField::Game).value_or(0),
                           guest.Read(window + MessageField::Id).value_or(0),
                           guest.Read(window + MessageField::Phase).value_or(0)))
        return;
    if (q.current == displayed.id)
        ObserveWindow(now);
    const auto bg = MM3D::MessageLayout::Read(guest, window, false);
    if (bg.empty())
        return;
    const auto& pane = bg.front();
    NeutralizePlateAlpha(guest, edits, pane.source[2]);
    const U node = pane.source[1];
    for (U addr = node + PaneField::Red; addr < node + PaneField::Alpha; addr += 4) {
        if (auto was = guest.Read(addr)) {
            edits.push_back({addr, *was, 0x3f800000});
            guest.Write(addr, 0x3f800000);
        }
    }
    std::scoped_lock guard(lock);
    active = {pane, frame, epoch};
}
} // namespace MM3D::NotebookPopups
