// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include "mm3d/fast_time.h"
#include "mm3d/guest_layout.h"

namespace MM3D::BottleHealing {

using U32 = std::uint32_t;
inline std::atomic<int> red_hearts{20}, blue_hearts{20}, fairy_hearts{10};
inline std::atomic<int> temple_fairy_hearts{3};
constexpr U32 TempleSVC = 0xfff890;
constexpr U32 FloatingPC = 0x25a690, ChestPC = 0x3cde8c;
constexpr U32 TempleWord = 0xe3a01030; // mov r1, #48 (three hearts)
// Indices into the matching PC and instruction tables below.
constexpr unsigned PotionHook = 0, FairyActorHook = 1, PlayerFairyHook = 2;
constexpr U32 FirstSVC = 0xfffc83;
constexpr std::array<U32, 3> PCs{0x1e6e80, 0x2ac978, 0x21f350};
constexpr std::array<U32, 3> Words{0xe3a00d05, 0xe3a000a0, 0xe3a000a0};
constexpr U32 HealingBase = 0x7787d8;
struct Signature {
    U32 start, size, hash;
};
// Includes potion branch selection, fairy roles and the bottle-release spawn.
constexpr std::array<Signature, 7> Signatures{{
    {0x1e6e60, 0x90, 0x7d419610},
    {0x2ac964, 0x38, 0xae904853},
    {0x21f348, 0x28, 0xb871e997},
    {0x1df03c, 0x80, 0x574e68e0},
    {0x31f430, 0x64, 0xa69d7990},
    {0x31f560, 0x28, 0xb6f25b9d},
    {0x31f5ac, 0x38, 0xaa4669d2},
}};

template <class Memory>
bool CodeMatches(Memory& memory, U32 pc) {
    // Check each Stray Fairy path independently of bottled fairy healing.
    if (pc == FloatingPC || pc == ChestPC) {
        const bool chest = pc == ChestPC;
        return memory.Read(pc - 16) == (chest ? 0xebf98cedu : 0xebff5aecu) &&
               memory.Read(pc - 12) == 0xe3500000u &&
               memory.Read(pc - 4) == (chest ? 0x0a000009u : 0x0a000002u) &&
               memory.Read(pc) == TempleWord && memory.Read(pc + 4) == 0xe1a00008u &&
               memory.Read(pc + 8) == (chest ? 0xebf941a2u : 0xebff0fa1u);
    }
    for (const auto& signature : Signatures) {
        U32 hash = 2166136261u;
        for (U32 offset = 0; offset < signature.size; offset += 4) {
            auto word = memory.Read(signature.start + offset);
            if (!word)
                return false;
            for (unsigned byte = 0; byte < 4; ++byte)
                hash = (hash ^ ((*word >> (byte * 8)) & 255)) * 16777619u;
        }
        if (hash != signature.hash)
            return false;
    }
    return memory.Read(0x1e71bc) == std::optional<U32>(HealingBase) &&
           memory.Read(0x2acae8) == std::optional<U32>(HealingBase) &&
           memory.Read(0x21f4fc) == std::optional<U32>(HealingBase);
}

inline U32 Instruction(U32 pc, U32 word) {
    if ((pc == FloatingPC || pc == ChestPC) && word == TempleWord)
        return 0xef000000 | TempleSVC;
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (pc == PCs[i] && word == Words[i])
            return 0xef000000 | FirstSVC + i;
    return word;
}

template <class Memory>
bool Play(Memory& memory, U32 play_context) {
    const auto context_type = memory.Read(play_context + 0x13c);
    return play_context >= 0x100000 && play_context < 0x40000000 && !(play_context & 3) &&
           context_type && (*context_type & 0xffff) == 0x0402;
}

template <class Memory>
bool Actor(Memory& memory, U32 actor, U32 expected_id) {
    if (actor < 0x100000 || actor >= 0x40000000 || (actor & 3))
        return false;
    auto actor_info = memory.Read(actor);
    return actor_info && (*actor_info & 0xffff) == expected_id;
}

// Both Stray Fairy paths call Health_ChangeBy directly. Leave the native
// collection flags, counter and health cap alone, even at zero healing.
template <class Memory, class Registers>
void ApplyTemple(Memory& memory, Registers& regs, int hearts) {
    regs[1] = 48;
    if (!Play(memory, regs[8]) || !Actor(memory, regs[4], 0x145))
        return;
    const auto scene = memory.Read(regs[8] + 0x148);
    if (scene && FastTime::TempleScene(*scene & 0xffff))
        regs[1] = U32(std::clamp(hearts, 0, 20)) * 16;
}

// Native healing uses sixteenths of a heart.
inline U32 Amount(int hearts) {
    return U32(std::clamp(hearts, 1, 20)) * 16;
}
template <class Memory, class Registers>
void Apply(Memory& memory, Registers& regs, unsigned hook, int red_potion_hearts,
           int blue_potion_hearts, int bottled_fairy_hearts) {
    // Replace only the MOV that supplies the pending healing amount. Native
    // consumption, animation, health-cap clamp, magic refill and flags continue.
    regs[0] = hook == PotionHook ? 0x140 : 0xa0;
    if (hook == PotionHook) {
        if (!Play(memory, regs[7]) || !Actor(memory, regs[4], 0) || regs[8] != regs[4] + 0x100 ||
            regs[6] != HealingBase)
            return;
        const auto action = memory.Read(regs[4] + 0x1fc);
        if (!action)
            return;
        const U32 potion_action = (*action >> 16) & 255;
        if (potion_action == 0x23)
            regs[0] = Amount(red_potion_hearts);
        if (potion_action == 0x24)
            regs[0] = Amount(blue_potion_hearts);
    } else if (hook == FairyActorHook) {
        if (!Play(memory, regs[7]) || !Actor(memory, regs[5], 0x10) || regs[1] != HealingBase)
            return;
        const auto params = memory.Read(regs[5] + 0x1c);
        // Only bottled fairies use these roles. Wild fairies, fountain
        // fairies and companions keep their original healing amounts.
        constexpr U32 released = 1, revival = 5;
        if (params && ((*params & 0xffff) == released || (*params & 0xffff) == revival))
            regs[0] = Amount(bottled_fairy_hearts);
    } else if (hook == PlayerFairyHook) {
        if (Play(memory, regs[5]) && Actor(memory, regs[4], 0) && regs[11] == HealingBase &&
            regs[7] == regs[4] + LinkField::ActionBlock)
            regs[0] = Amount(bottled_fairy_hearts);
    }
}
} // namespace MM3D::BottleHealing
