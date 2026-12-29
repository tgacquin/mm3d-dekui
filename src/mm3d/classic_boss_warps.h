// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include "mm3d/guest_addresses.h"

namespace MM3D::ClassicBossWarps {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 SVC = 0xfff946;
constexpr U32 QuestItems = GuestAddress::QuestFlags;
constexpr U32 EncounterBase = 0x7761d8;

// Door_Warp1 entrance platforms 2..5 load the same encounter byte before
// testing bits 4..7 (Odolwa, Goht, Gyorg, Twinmold). Leave the boss-room
// exit and the portal child spawned by the platform alone.
constexpr bool IsLoad(U32 pc, U32 word) {
    return ((pc == 0x3f262c || pc == 0x3f2640 || pc == 0x3f2654) && word == 0xe5d132d2) ||
           (pc == 0x3f2668 && word == 0xe5d112d2);
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    constexpr U32 guards[][2]{
        {0x3f261c, 0xe59f1410}, {0x3f2a34, EncounterBase}, {0x3f2620, 0xe20020ff},
        {0x3f262c, 0xe5d132d2}, {0x3f2630, 0xe3130010},    {0x3f2640, 0xe5d132d2},
        {0x3f2644, 0xe3130020}, {0x3f2654, 0xe5d132d2},    {0x3f2658, 0xe3130040},
        {0x3f2668, 0xe5d112d2}, {0x3f266c, 0xe3110080},    {0x3f26b0, 0xebf8e8fd},
    };
    for (const auto& [pc, word] : guards)
        if (memory.Read32OrNullopt(pc) != word)
            return false;
    return true;
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs) {
    // Only Twinmold loads into r1. Supply the remains in the positions the
    // original tests expect, without touching either set of saved flags.
    const U32 dest = regs[2] == 5 ? 1 : 3;
    regs[dest] = enabled ? (memory.Read8(QuestItems) & 0x0fu) << 4 : memory.Read8(regs[1] + 0x2d2);
}
} // namespace MM3D::ClassicBossWarps
