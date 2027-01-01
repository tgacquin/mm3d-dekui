// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include "mm3d/classic_tatl.h"

namespace MM3D::ClassicStoneMask {

using U32 = std::uint32_t;
inline std::atomic_bool requested{}, enabled{};

struct Patch {
    U32 pc, original, replacement;
};

constexpr U32 HintPC = 0x571f58;

// Both of the fortress placements use this same initialization function.
// Select the road for both states, then let Shiro choose his usual animation
// and dialogue from the healed flag. The reward code sets that flag itself.
constexpr Patch Patches[]{
    {0x4bb980, 0xe3500014, 0xe3500053}, // CMP r0, #SCENE_IKANAMAE
    {0x4bb984, 0xe5d80279, 0xea000007}, // B existing BEQ keep / else Actor_Kill
    // After his farewell, reset to his healed idle instead of following
    // the fortress escape path, which does not exist on the road.
    {0x569e88, 0xe3a0100b, 0xea000023}, // B 0x569f1c
    // B to the ordinary no-hint return. Never queue Shiro's 0x027c or
    // set Tatl's target. The Lens, talk and healed paths precede this.
    {HintPC, 0xe5950024, 0xea000015},
};

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (const auto& patch : Patches)
        if (memory.Read32OrNullopt(patch.pc) != patch.original)
            return false;
    return memory.Read32OrNullopt(0x4bb97c) == 0xe19000b5 && // scene load
           memory.Read32OrNullopt(0x4bb9a8) == 0x0a000001 && // BEQ 0x4bb9b4
           memory.Read32OrNullopt(0x4bb9ac) == 0xe1a00004 &&
           memory.Read32OrNullopt(0x2c4784) == 0xe3811040 && // healed this cycle
           memory.Read32OrNullopt(0x569f1c) == 0xecbd8b02 &&
           memory.Read32OrNullopt(0x569f28) == 0xeaf68967 && // idle reset
           memory.Read32OrNullopt(0x571f54) == 0x1a000016 &&
           memory.Read32OrNullopt(0x571fb4) == 0xe5c489a6;
}

template <class Memory>
U32 Instruction(Memory& memory, U32 pc, U32 word) {
    for (const auto& patch : Patches)
        if (pc == patch.pc && word == patch.original) {
            // Classic Tatl alone leaves Shiro in the fortress. Classic Stone Mask
            // also skips the hint because its trigger uses fortress coordinates.
            if (!enabled && !(pc == HintPC && ClassicTatl::enabled))
                return word;
            return CodeMatches(memory) ? patch.replacement : word;
        }
    return word;
}
} // namespace MM3D::ClassicStoneMask
