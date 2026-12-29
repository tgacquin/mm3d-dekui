// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>

namespace MM3D::ClassicTatl {

using U32 = std::uint32_t;
inline std::atomic_bool requested{false}, enabled{false};

constexpr bool ExtraHint(U32 id) {
    switch (id) {
    case 0x268: // Snowhead blizzard
    case 0x269: // Great Fairy reward
    case 0x26b: // Assigning and using items
    case 0x26c:
    case 0x26d:
    case 0x281: // Jim's balloon, by quest progress
    case 0x26e:
    case 0x26f: // Deku hops
    case 0x270: // Gear screen
    case 0x273: // Take a break
    case 0x274:
    case 0x275: // Fortress egg count and completion
    case 0x27a: // Deku flight camera
    case 0x280: // Larger explosion
    case 0x282: // Clock Town owl statue (also generated locally via OwlIntro)
    case 0x283:
    case 0x284: // Garo and graveyard directions
    case 0x285: // Alarm setup lesson only. Scheduled alerts use 0x5205 and 0x276.
        return true;
    default:
        return false;
    }
}

// Filter at selection time, before En_Elf starts a conversation. The actors
// requesting the hints still run their normal quest and player cleanup.
constexpr U32 PromptPC = 0x47b068, QueuePC = 0x47b0b8, FairyPC = 0x47b108;
constexpr U32 PromptSVC = 0xfff949, QueueSVC = 0xfff94a;
// The Moon's Tear gear lesson is a cutscene. Its text track never goes
// through En_Elf. The player prepares the transition for item 0x5a, and
// Obj_Moon_Stone checks the same "seen" bit both on pickup and while waiting.
constexpr U32 GearTransition = 0x21cc90, GearPickup = 0x4e5dcc, GearWait = 0x4e5de8;
constexpr U32 Guards[][2]{
    {0x47b014, 0xe92d4ff0}, {PromptPC, 0xe1d61cbc},       {0x47b07c, 0xe3510000},
    {QueuePC, 0xe59004f4},  {0x47b0c4, 0x11c60cbc},       {FairyPC, 0x059f0468},
    {0x47b114, 0xe1c60cbc}, {0x47b1c0, 0xe1d60cfc},       {0x47b4a0, 0x058014f4},
    {0x47b578, 0x269},      {0x21cc84, 0xe350005a},       {0x21cc88, 0x1a00000b},
    {0x21cc8c, 0xe59f01ac}, {GearTransition, 0xe5d002d3}, {0x21cc94, 0xe3100020},
    {0x21cc98, 0x1a000007}, {0x21ce40, 0x007761d8},       {0x4e5dac, 0xe59f5080},
    {0x4e5dc8, 0xe5d5029a}, {GearPickup, 0xe5d512d3},     {0x4e5dd0, 0xe3800040},
    {0x4e5dd4, 0xe3110020}, {0x4e5dd8, 0xe5c5029a},       {0x4e5ddc, 0x0a000008},
    {0x4e5de4, 0xebf5123b}, {GearWait, 0xe5d502d3},       {0x4e5dec, 0xe3100020},
    {0x4e5df0, 0x1a00000e}, {0x4e5e34, 0x007761d8},       {0x4e5e38, 0x004e76a4},
};

template <class Memory>
bool CodeMatches(Memory& code) {
    for (const auto& guard : Guards)
        if (code.Read(guard[0]) != guard[1])
            return false;
    return true;
}

constexpr U32 Instruction(U32 pc, U32 word) {
    if (pc == PromptPC && word == 0xe1d61cbc)
        return 0xef000000 | PromptSVC;
    if (pc == QueuePC && word == 0xe59004f4)
        return 0xef000000 | QueueSVC;
    // The reward reminder is generated locally after both reads. Keep the
    // native cooldown and write zero instead of loading message 0x269.
    if (pc == FairyPC && word == 0x059f0468)
        return 0x03a00000; // moveq r0, #0
    // Only these tests consume the loaded byte. Take the vanilla repeat
    // pickup path without touching the save or the Tear's collection flag.
    if ((pc == GearTransition && word == 0xe5d002d3) || (pc == GearWait && word == 0xe5d502d3))
        return 0xe3a00020; // mov r0, #0x20
    if (pc == GearPickup && word == 0xe5d512d3)
        return 0xe3a01020; // mov r1, #0x20
    return word;
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs, U32 svc) {
    if (svc == PromptSVC) {
        const U32 address = regs[6] + 0xcc;
        // A negative halfword requests automatic dialogue. Replay LDRH
        // (zero-extended) for everything the game should still handle.
        const int id = static_cast<std::int16_t>(memory.Read16(address));
        if (ExtraHint(id < 0 ? -id : id)) {
            memory.Write16(address, 0);
            regs[1] = 0;
        } else {
            regs[1] = static_cast<std::uint16_t>(id);
        }
    } else if (svc == QueueSVC) {
        const U32 address = regs[0] + 0x4f4;
        regs[0] = memory.Read32(address);
        if (ExtraHint(regs[0])) {
            memory.Write32(address, 0);
            regs[0] = 0;
        }
    }
}
} // namespace MM3D::ClassicTatl
