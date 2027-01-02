// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>

namespace MM3D::ClassicTatl {

using U32 = std::uint32_t;
inline std::atomic_bool requested{false}, enabled{false};

constexpr bool ExtraHint(U32 id) {
    // The original hint block ends at 0x265. MM3D appended the exam results,
    // tutorials, Mystery Milk warnings and other unsolicited guidance here.
    return id >= 0x266 && id <= 0x285;
}

// Filter at selection time, before En_Elf starts a conversation. The actors
// requesting the hints still run their normal quest and player cleanup.
constexpr U32 PromptPC = 0x47b068, QueuePC = 0x47b0b8, FairyPC = 0x47b108;
constexpr U32 AlarmVariant = 0x47b2bc;
constexpr U32 PromptSVC = 0xfff949, QueueSVC = 0xfff94a;
// The Moon's Tear gear lesson is a cutscene. Its text track never goes
// through En_Elf. The player prepares the transition for item 0x5a, and
// Obj_Moon_Stone checks the same "seen" bit both on pickup and while waiting.
constexpr U32 GearTransition = 0x21cc90, GearPickup = 0x4e5dcc, GearWait = 0x4e5de8;
constexpr U32 SecretShrineLoss = 0x1639, RomaniTaken = 0x354d;
constexpr U32 ButlerReminder = 0x414780;
constexpr U32 SetHintCue = 0xe5c02dce, SetHintMessage = 0xe1c10cbc;
constexpr U32 Guards[][2]{
    // After a failed race, skip the same block as a previously seen reminder.
    {ButlerReminder, 0x1a00000a}, {0x41479c, 0xe1c01cbc}, {0x4147b0, 0xe59500dc},
    {0x414854, 0xfffff5c5}, {0x41485c, 0x0a3b},
    // Wrong instrument after the Song of Healing. Each actor writes the cue,
    // requests -0x1BB1 and clears its own pending flag. Preserve that last step.
    {0x358460, SetHintCue}, {0x358468, SetHintMessage}, {0x35846c, 0xe5c47d58}, // Darmani
    {0x35cad8, SetHintCue}, {0x35cae0, SetHintMessage}, {0x35cae4, 0xe5c49a80}, // Pamela's father
    {0x36b2f0, SetHintCue}, {0x36b2fc, SetHintMessage}, {0x36b300, 0xe5c42a50}, // Kamaro
    {0x3ad1dc, SetHintCue}, {0x3ad1e8, SetHintMessage}, {0x3ad1ec, 0xe5c42ce8}, // Mikau
    {0x358684, 0xe44f}, {0x35cd44, 0xe44f}, {0x36b3b4, 0xe44f}, {0x3ad314, 0xe44f},
    {0x47b014, 0xe92d4ff0}, {PromptPC, 0xe1d61cbc},       {0x47b07c, 0xe3510000},
    {QueuePC, 0xe59004f4},  {0x47b0c4, 0x11c60cbc},       {FairyPC, 0x059f0468},
    {0x47b280, 0xe59f0308}, {AlarmVariant, 0x359f02dc}, {0x47b2c0, 0x3a000032},
    {0x47b390, 0xe1c60cbc}, {0x47b590, 0x5205},        {0x47b5a0, 0x276},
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
    if (pc == ButlerReminder && word == 0x1a00000a)
        return 0xea00000a; // b 0x4147b0, before the normal race update
    if (word == SetHintCue && (pc == 0x358460 || pc == 0x35cad8 || pc == 0x36b2f0 || pc == 0x3ad1dc))
        return 0xe320f000; // nop
    if (word == SetHintMessage && (pc == 0x358468 || pc == 0x35cae0 || pc == 0x36b2fc || pc == 0x3ad1e8))
        return 0xe320f000;
    if (pc == PromptPC && word == 0xe1d61cbc)
        return 0xef000000 | PromptSVC;
    if (pc == QueuePC && word == 0xe59004f4)
        return 0xef000000 | QueueSVC;
    // Player-set alarms choose an alternate speech after both hooks. Use
    // the ordinary schedule alert so the alarm still rings and is acknowledged.
    if (pc == AlarmVariant && word == 0x359f02dc)
        return 0x359f02cc; // ldrlo r0, [pc, #0x2cc] -> 0x47b590 (0x5205)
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
        // Both loss events update their flags when queuing, before Tatl reads the ID.
        if (ExtraHint(regs[0]) || regs[0] == SecretShrineLoss || regs[0] == RomaniTaken) {
            memory.Write32(address, 0);
            regs[0] = 0;
        }
    }
}
} // namespace MM3D::ClassicTatl
