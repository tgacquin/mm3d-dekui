// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <cstdint>

namespace MM3D::ControlSwap {
inline std::atomic_bool game_active{}, start_select{}, shoulders{};
using Word = std::uint32_t;
constexpr Word Start = 1u << 3, Select = 1u << 2, L = 1u << 9, R = 1u << 8,
               ZL = 1u << 14, ZR = 1u << 15;

constexpr Word Exchange(Word bits, Word a, Word b) {
    return (bits & ~(a | b)) | ((bits & a) ? b : 0) | ((bits & b) ? a : 0);
}

// HID, IRRST and Circle Pad Pro sample independently. Each reader consumes
// buttons held across a live mapping change until their physical release.
struct Reader {
    Word previous{}, blocked{};
    Word Map(Word buttons, bool swap_start, bool swap_shoulders) {
        const Word mode = (swap_start ? Start | Select : 0) |
                          (swap_shoulders ? L | R | ZL | ZR : 0);
        blocked = (blocked | (previous ^ mode)) & buttons;
        previous = mode;
        buttons &= ~blocked;
        if (swap_start) buttons = Exchange(buttons, Start, Select);
        if (swap_shoulders) buttons = Exchange(Exchange(buttons, L, ZL), R, ZR);
        return buttons;
    }
};
}
