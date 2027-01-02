// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace MM3D::SwordDamage {

using U32 = std::uint32_t;
inline std::atomic_bool weaker_gilded{false};
inline std::atomic_bool weaker_great_fairy{false};

// Change the damage lookup only. The equipped weapon still determines the
// animation, reach, spin effect and durability. Never downgrade twice.
constexpr U32 Gilded = 3, GreatFairy = 4;
inline U32 DamageTier(U32 sword) {
    if ((sword == Gilded && weaker_gilded.load()) ||
        (sword == GreatFairy && weaker_great_fairy.load()))
        return sword - 1;
    return sword;
}

constexpr U32 FirstSVC = 0xfff928;
enum SiteIndex : U32 { Melee, FollowUp, QuickGreat, QuickRegular, ChargedRegular, ChargedGreat };
struct Site {
    U32 original_pc, restoration_pc, before, instruction, after;
};
constexpr std::array Sites{
    Site{0x1f2790, 0x1f29a0, 0xe3510005, 0xe0877180, 0x8a000045}, // ADD r7, r7, r0, LSL #3
    Site{0x21c09c, 0x21c2ac, 0x1bfffe52, 0xe0888180, 0xe5d701ff}, // ADD r8, r8, r0, LSL #3
    Site{0x45b44c, 0x45b2f4, 0xe3520003, 0xe7d23003, 0x03a02006}, // LDRB r3, [r2, r3]
    Site{0x45b4b0, 0x45b358, 0xe3520003, 0xe7d33002, 0xe5c43215}, // LDRB r3, [r3, r2]
    Site{0x58d484, 0x58d314, 0xe3500003, 0xe7d33000, 0xe5c4a286}, // LDRB r3, [r3, r0]
    Site{0x58d4b0, 0x58d340, 0xe3500003, 0xe7d03003, 0xe5c47286}, // LDRB r3, [r0, r3]
};

constexpr U32 MeleeTable = 0x690944, SpinTable = 0x67f0a0;
constexpr U32 MeleeStride = 8;
constexpr U32 Guards[][2]{
    // Razor, Gilded and Great Fairy share the same hit flags and transformed
    // damage. Only the last two bytes (human normal/strong) differ.
    {MeleeTable + 16, 0x200}, {MeleeTable + 20, 0x04020804},
    {MeleeTable + 24, 0x200}, {MeleeTable + 28, 0x06030804},
    {MeleeTable + 32, 0x200}, {MeleeTable + 36, 0x08040804},
    {SpinTable, 0x04030201}, {SpinTable + 4, 0x04030201},
};

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < Sites.size(); ++i) {
        const auto& site = Sites[i];
        if (word == site.instruction && (pc == site.original_pc || pc == site.restoration_pc))
            return 0xef000000 | (FirstSVC + i);
    }
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory, U32 pc) {
    for (const auto& site : Sites) {
        if (pc != site.original_pc && pc != site.restoration_pc)
            continue;
        for (const auto& [address, expected] : Guards)
            if (memory.Read(address) != expected)
                return false;
        return memory.Read(pc - 4) == site.before && memory.Read(pc) == site.instruction &&
               memory.Read(pc + 4) == site.after;
    }
    return false;
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs, U32 site) {
    if (site == Melee || site == FollowUp) {
        auto& table = regs[site == Melee ? 7 : 8];
        const U32 index = table == MeleeTable ? DamageTier(regs[0]) : regs[0];
        table += index * MeleeStride;
        return;
    }

    // Spin tables start at Kokiri (index 0). Keep the real index in r0/r2
    // for the game's effect selection immediately after this byte load.
    const U32 table = regs[3];
    const U32 index = regs[site == QuickGreat || site == QuickRegular ? 2 : 0];
    const bool known = table == SpinTable || table == SpinTable + 4;
    regs[3] = memory.Read8(table + (known ? DamageTier(index + 1) - 1 : index));
}

} // namespace MM3D::SwordDamage
