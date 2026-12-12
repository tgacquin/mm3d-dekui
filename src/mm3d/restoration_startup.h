// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstring>
#include <span>
#include "common/swap.h"
#include "mm3d/region.h"

namespace MM3D {
inline void SilenceRestorationStartupChime(u64 title, std::span<u8> code) {
    // Bundled Restoration v110, rst::Init: load NA_SE_SY_QUEST_CLEAR,
    // call PlayEffect, then set context.has_initialised.
    constexpr size_t load = 0x6d062c;
    constexpr size_t literal = 0x6d0654;
    if (!Region::Supported(title) || code.size() < literal + sizeof(u32)) return;
    const std::array<u32_le, 3> init{0xe59f0020, 0xeb000569, 0xe5c46004};
    const u32_le quest_clear = 0x010007dd;
    if (std::memcmp(code.data() + load, init.data(), sizeof(init)) != 0 ||
        std::memcmp(code.data() + literal, &quest_clear, sizeof(quest_clear)) != 0) return;

    const u32_le nop = 0xe1a00000;
    std::memcpy(code.data() + load + sizeof(u32), &nop, sizeof(nop));
}
}
