// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include "mm3d/guest_addresses.h"

namespace MM3D::ClassicSoaring {

using U32 = std::uint32_t;
inline std::atomic_bool requested{}, enabled{};

// En_Time_Tag's engraving already handles Check, the learning cutscene,
// Item_Give and repeat readings. The remake always initializes the repeat
// message and waits for the owl. Select the first reading (text ID zero)
// from the live quest bit instead, after the distance and facing checks.
constexpr U32 Offer = 0x2877f4;
constexpr std::array<U32, 7> Original{0xe5d4001c, 0xe200107f, 0xe1a00005, 0xebfbbcef,
                                      0xe3500000, 0xe320f000, 0x1a000005};
constexpr std::array<U32, 7> ReadStone{
    0xe59f005c, // ldr r0, [pc, #0x5c] (save context)
    0xe59001f8, // ldr r0, [r0, #0x1f8]
    0xe3100902, // tst r0, #0x8000 (Song of Soaring)
    0xe2840c01, // add r0, r4, #0x100
    0x03a01000, // moveq r1, #0
    0x01c011ba, // strheq r1, [r0, #0x1a]
    0xea000005, // b 0x287828 (ordinary talk offer)
};

// Type 3 is the swamp owl. His native initializer already checks the learned
// song. Replace the entrance Z threshold with Link's floor contact bit and
// keep the native talk offer's height test, using the nearby 200.f literal.
struct Patch {
    U32 pc, original, replacement;
};

constexpr std::array<Patch, 5> OwlPatches{{
    {0x2aec88, 0xe590002c, 0xe5d00094}, // ldrb r0, [player, #0x94]
    {0x2aec8c, 0xe1500001, 0xe3100001}, // tst r0, #1
    {0x2aec90, 0x2afffff6, 0x0afffff6}, // beq return
    {0x2aecb4, 0xed9f0a07, 0xed1f0a5c}, // vldr s0, [pc, #-0x170]
    // Continue from 0xBFD to 0xBFE and the normal fly-away action.
    // The original branch at 0xBFD starts the song lesson immediately.
    {0x289bac, 0x0a000009, 0xe320f000}, // nop
}};

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (unsigned i = 0; i < Original.size(); ++i)
        if (memory.Read32OrNullopt(Offer + 4 * i) != Original[i])
            return false;
    for (const auto& patch : OwlPatches)
        if (memory.Read32OrNullopt(patch.pc) != patch.original)
            return false;
    return memory.Read32OrNullopt(0x2aec84) == 0xe59600dc &&
           memory.Read32OrNullopt(0x2aeb4c) == 0x43480000 &&
           memory.Read32OrNullopt(0x2aecb8) == 0xea094503 &&
           memory.Read32OrNullopt(0x289ba8) == 0xe25000fd &&
           memory.Read32OrNullopt(0x289bb4) == 0x0a00002a &&
           memory.Read32OrNullopt(0x289cb0) == 0x544f2c &&
           memory.Read32OrNullopt(0x287858) == GuestAddress::ActiveSave &&
           memory.Read32OrNullopt(0x626c78) == 0x8000 &&
           memory.Read32OrNullopt(0x287848) == 0x11a &&
           memory.Read32OrNullopt(0x28784c) == 0x3c0b88 &&
           memory.Read32OrNullopt(0x287828) == 0xe5940004 &&
           memory.Read32OrNullopt(0x343e2c) == 0xe3a0106a;
}

template <class Memory>
U32 Instruction(Memory& memory, U32 pc, U32 word) {
    const auto index = (pc - Offer) / 4;
    if (index < Original.size() && word == Original[index] && CodeMatches(memory))
        return ReadStone[index];
    if (pc == 0x289bac || (pc >= 0x2aec88 && pc <= 0x2aecb4)) {
        for (const auto& patch : OwlPatches)
            if (pc == patch.pc && word == patch.original && CodeMatches(memory))
                return patch.replacement;
    }
    return word;
}
} // namespace MM3D::ClassicSoaring
