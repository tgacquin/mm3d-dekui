// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_inventory.h"
#include "mm3d/native_item_present.h"
#include <cstdio>

namespace MM3D::InventoryNavigation {

using namespace NativeInventory;
constexpr U32 VerticalPC = 0x5a0e88, HorizontalPC = 0x5a1498, FirstSVC = 0xffffc0;

inline U32 Instruction(U32 pc, U32 word) {
    if (pc == VerticalPC && word == 0xe5d41019)
        return 0xef000000 | FirstSVC;
    if (pc == HorizontalPC && word == 0xe5d41018)
        return 0xef000000 | (FirstSVC + 1);
    if (pc == 0x5a56c0 && word == 0xe182200c)
        return 0xefffffc2;
    return word;
}

constexpr std::array<std::pair<U32, U32>, 12> Guards{{{VerticalPC, 0xe5d41019},
                                                      {HorizontalPC, 0xe5d41018},
                                                      {0x5a0e84, 0xe12fff3c},
                                                      {0x5a1494, 0xe12fff3c},
                                                      {0x5a0eb0, 0xe5940000},
                                                      {0x5a14c0, 0xe5940000},
                                                      {0x5a0e58, 0xe92d41f0},
                                                      {0x5a1468, 0xe92d41f0},
                                                      {0x5a56c0, 0xe182200c},
                                                      {0x5a574c, 0xe5c02195},
                                                      {0x5a5764, 0x620364},
                                                      {0x5a56e0, 0xe8bd8010}}};

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (auto [at, word] : Guards)
        if (memory.Read(at) != std::optional<U32>(word))
            return false;
    return true;
}

template <class Memory>
bool PresentMove(Memory& memory, U32 owner, U32 sp, bool vertical, U32 delta) {
    namespace P = NativeItemPresent;
    if (!P::enabled || !P::horizontal || !Pointer(owner, 0xac) || !Pointer(sp, 24) ||
        (delta != 1 && delta != 0xffffffff))
        return false;
    auto caller = memory.Read(sp + 20), layout = memory.Read(owner + 0x28),
         state = memory.Read(owner + 0x18);
    if (!caller || !layout || !state || !LayoutNamed(memory, *layout, "MenuItemPresen"))
        return false;
    if (vertical ? (*caller != 0x5bc898 && *caller != 0x5bc8c8)
                 : (*caller != 0x5bc8fc && *caller != 0x5bc92c))
        return false;
    unsigned c = *state & 255, r = (*state >> 8) & 255, nc = c, nr = r;
    if (c > 5 || r > 3)
        return false;
    const int step = delta == 1 ? 1 : -1;
    if (c < 5) {
        if (vertical && !(r == 3 && step > 0))
            return false;
        if (!vertical)
            nc = std::clamp(int(c) + step, 0, 4);
    } else if (!vertical)
        nr = std::clamp(int(r) + step, 0, 3);
    if (vertical && ((c < 5 && step > 0) || (c == 5 && step < 0))) {
        const float gx = P::poses[P::Panel].x.load(), gs = P::poses[P::Panel].scale.load(),
                    bx = P::poses[P::Right].x.load(), bs = P::poses[P::Right].scale.load();
        if (!std::isfinite(gx) || !std::isfinite(gs) || !std::isfinite(bx) || !std::isfinite(bs) ||
            gs < .1f || gs > 2 || bs < .1f || bs > 2)
            return false;
        std::array<float, 5> grid{};
        std::array<float, 4> bar{};
        for (unsigned i = 0; i < 5; ++i) {
            auto icon = memory.Read(owner + 0x5c + (15 + i) * 4);
            if (!icon || !LayoutNamed(memory, *icon, "ItemIconButton"))
                return false;
            auto px = memory.Read(*icon + 0x44);
            if (!px)
                return false;
            grid[i] = gx + gs * std::bit_cast<float>(*px);
            if (!std::isfinite(grid[i]))
                return false;
        }
        for (unsigned i = 0; i < 4; ++i)
            bar[i] = bx + bs * (29 + 47 * i);
        const auto nearest = [](const auto& a, float x) {
            unsigned best = 0;
            for (unsigned i = 1; i < a.size(); ++i)
                if (std::abs(a[i] - x) < std::abs(a[best] - x))
                    best = i;
            return best;
        };
        if (c < 5) {
            nc = 5;
            nr = nearest(bar, grid[c]);
        } else {
            nc = nearest(grid, bar[r]);
            nr = 3;
        }
    }
    memory.Write(owner + 0x18, (*state & 0xffff0000u) | nc | (nr << 8));
    return true;
}

inline unsigned WrapColumn(unsigned at, unsigned count, int step) {
    return (int(at) + int(count) + step) % int(count);
}

// Return a native Gear slot, or no override for unchanged navigation.
template <class Memory>
std::optional<U32> GearMove(Memory& memory, U32 owner, U32 buttons) {
    if (!GearMenu::enabled || !GearMenu::horizontal || !Pointer(owner, 0x198))
        return {};
    auto layout = memory.Read(owner + 0x14), state = memory.Read(owner + 0x194);
    if (!layout || !state || !LayoutNamed(memory, *layout, "MenuCollect"))
        return {};
    unsigned slot = (*state >> 8) & 255;
    if (slot > 20)
        return {};
    const unsigned dir = buttons & 0x40000040   ? 0
                         : buttons & 0x80000080 ? 1
                         : buttons & 0x20000020 ? 2
                         : buttons & 0x10000010 ? 3
                                                : 4;
    if (dir == 4)
        return {};
    const auto panel = GearMenu::Get(GearMenu::Panel), bar = GearMenu::Get(GearMenu::Right);
    if (!std::isfinite(panel.x) || !std::isfinite(panel.y) || !std::isfinite(panel.scale) ||
        !std::isfinite(bar.x) || !std::isfinite(bar.y) || !std::isfinite(bar.scale) ||
        panel.scale <= 0 || bar.scale <= 0)
        return {};
    std::array<float, 21> xs{}, ys{};
    float bottom = -10000, top = 10000;
    for (unsigned i = 4; i <= 20; ++i) {
        auto x = memory.Read(owner + 0x34 + i * 12), y = memory.Read(owner + 0x38 + i * 12);
        if (!x || !y)
            return {};
        xs[i] = panel.x + panel.scale * std::bit_cast<float>(*x);
        ys[i] = std::bit_cast<float>(*y);
        if (!std::isfinite(xs[i]) || !std::isfinite(ys[i]))
            return {};
        bottom = std::max(bottom, ys[i]);
        top = std::min(top, ys[i]);
    }
    // Match the editor's rendered strip center (Y + 28 * scale).
    const bool above = bar.y + 28 * bar.scale < panel.y + (top + bottom) * .5f * panel.scale;
    const unsigned enter = above ? 0u : 1u;
    const float edge = above ? top : bottom;
    if (slot < 4 && dir >= 2)
        return WrapColumn(slot, 4, dir == 2 ? -1 : 1);
    if (slot < 4) {
        float origin = 260 + bar.x + bar.scale * (29 + 47 * slot), distance = 1e30f;
        unsigned best = 4;
        for (unsigned i = 4; i <= 20; ++i)
            if (std::abs(ys[i] - (dir == 0 ? bottom : top)) < 1.f &&
                std::abs(xs[i] - origin) < distance) {
                distance = std::abs(xs[i] - origin);
                best = i;
            }
        return best;
    }
    const auto neighbor = [&](unsigned from, unsigned direction) -> std::optional<unsigned> {
        const auto word = memory.Read(0x620364 + from * 4);
        if (!word)
            return {};
        return (*word >> (direction * 8)) & 255;
    };
    const auto next = neighbor(slot, dir);
    if (!next)
        return {};
    const bool boundary = *next < 4 || *next == 255;
    if (dir < 2 && (boundary || (dir == enter && std::abs(ys[slot] - edge) < 1.f))) {
        unsigned best = 0;
        float distance = 1e30f;
        for (unsigned i = 0; i < 4; ++i) {
            const float dx = std::abs(260 + bar.x + bar.scale * (29 + 47 * i) - xs[slot]);
            if (dx < distance) {
                best = i;
                distance = dx;
            }
        }
        return best;
    }
    if (dir >= 2 && boundary) {
        // Gear has staggered rows. Follow its own links to the far end of this row.
        unsigned last = slot;
        for (unsigned n = 4; n <= 20; ++n) {
            const auto other = neighbor(last, dir ^ 1u);
            if (!other)
                return {};
            if (*other < 4 || *other == 255)
                return last;
            if (*other > 20)
                return {};
            last = *other;
        }
    }
    return {};
}

// Run between the native deselect and select callbacks. Only replace the
// coordinate update; native highlights, description, equip logic and repeat stay intact.
template <class Memory>
bool Move(Memory& memory, U32 owner, U32 sp, bool vertical, U32 delta) {
    if (!enabled.load() || !bar_enabled.load() || !Pointer(owner, 0x120) || !Pointer(sp, 24) ||
        (delta != 1 && delta != 0xffffffff))
        return false;
    auto caller = memory.Read(sp + 20), layout = memory.Read(owner + 0xc0),
         state = memory.Read(owner + 0x18), limit = memory.Read(owner + 0xa0);
    if (!caller || !layout || !state || !limit)
        return false;
    const bool masks = LayoutNamed(memory, *layout, "MenuMask");
    if (!masks && !LayoutNamed(memory, *layout, "MenuItem"))
        return false;
    const unsigned columns = masks ? 6u : 5u;
    if (vertical ? (*caller != 0x5c1434 && *caller != 0x5c1464)
                 : (*caller != 0x5c149c && *caller != 0x5c14d4))
        return false;
    const unsigned column = *state & 255, row = (*state >> 8) & 255, max_column = *limit >> 24;
    if (max_column != columns || column > columns || row >= 4)
        return false;
    unsigned next_column = column, next_row = row;
    const int step = delta == 1 ? 1 : -1;
    if (!vertical) {
        if (column < columns)
            next_column = WrapColumn(column, columns, step);
        else
            next_row = WrapColumn(row, 4, step);
    } else {
        if (column < columns && row != (step > 0 ? 3u : 0u))
            return false;
        float gx = x.load(), gs = scale.load();
        const float bx = bar_x.load(), bs = bar_scale.load(), gap = bar_spacing.load();
        if (!std::isfinite(gx) || !std::isfinite(gs) || !std::isfinite(bx) || !std::isfinite(bs) ||
            !std::isfinite(gap) || gs < .5f || gs > 1.5f || bs < .35f || bs > 1.5f || gap < 40 ||
            gap > 120)
            return false;
        if (masks) {
            const float mx = masks_x.load(), ms = masks_scale.load();
            if (!std::isfinite(mx) || !std::isfinite(ms))
                return false;
            gx += std::clamp(mx, -320.f, 320.f);
            gs *= std::clamp(ms, .5f, 1.5f);
        }
        std::vector<float> grid(columns);
        std::array<float, 4> bar{};
        for (unsigned i = 0; i < columns; ++i) {
            auto icon = memory.Read(owner + 0xd0 + i * 4);
            if (!icon || !LayoutNamed(memory, *icon, "ItemIconButton"))
                return false;
            auto pos = memory.Read(*icon + 0x44);
            if (!pos)
                return false;
            const float px = std::bit_cast<float>(*pos);
            if (!std::isfinite(px))
                return false;
            grid[i] = gx + gs * px;
        }
        for (unsigned i = 0; i < 4; ++i)
            bar[i] = bx + bs * (32 + i * gap);
        const auto nearest = [](const auto& targets, float origin) {
            unsigned best = 0;
            for (unsigned i = 1; i < targets.size(); ++i)
                if (std::abs(targets[i] - origin) < std::abs(targets[best] - origin))
                    best = i;
            return best;
        };
        if (column < columns) {
            next_column = columns;
            next_row = nearest(bar, grid[column]);
        } else {
            next_column = nearest(grid, bar[row]);
            next_row = step > 0 ? 0 : 3;
        }
    }

    // Retain the native alternate-selection bytes +1A/+1B.
    memory.Write(owner + 0x18, (*state & 0xffff0000u) | next_column | (next_row << 8));
    return true;
}
}
