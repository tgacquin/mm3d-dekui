// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <iterator>
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/reward_history.h"

namespace MM3D::ClassicKoume {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 Save = GuestAddress::ActiveSave, Slot = 0x7887f0, Week = GuestAddress::WeekEventFlags,
              Events = GuestAddress::NotebookEvents;
constexpr U32 Cruise = Events + 2 * 72, Grave = Events + 2 * 103;
constexpr U32 CruiseText = 0x5189, GraveText = 0x51a8;
constexpr U32 Heart = 12, Bottle = 90, FirstWin = 0x673938;
// Keep the existing sites at 0xfff970..75. The next two IDs belong to the test cheats.
constexpr U32 FirstSVC = 0xfff96e;

enum Site {
    ScheduleReward,
    ScheduleFlaggedReward,
    CruiseOffer,
    CruiseAccepted,
    ChestOffer,
    ChestStart,
    ChestComplete,
    RewardIcon
};

struct InstructionSite {
    U32 pc, word;
};

constexpr InstructionSite Sites[]{
    {0x5af898, 0xeb01485a}, {0x5af6b0, 0xeb0148d4}, {0x4920a0, 0xe1a02006}, {0x492080, 0xe5940000},
    {0x588484, 0xe2602000}, {0x5881fc, 0xe3a0200c}, {0x58820c, 0xe3a0200c}, {0x5ac7a8, 0xe5d01032},
};

constexpr InstructionSite Guards[]{
    {0x4920ac, 0xeb007c7b},      {FirstWin, 0x005a0006},      {FirstWin + 4, 0x5a001300},
    {FirstWin + 12, 0x2d7e080e}, {FirstWin + 16, 0x110ca000}, {FirstWin + 20, 0x0019401a},
    {0x689b20, 0x492028},        {0x588480, 0xe1a01006},      {0x588200, 0xe3a010e2},
    {0x588210, 0xe3a010e3},      {0x588208, 0xebf260b7},      {0x588218, 0xebf260b3},
    {0x5af624, 0xebf012c7},      {0x5af628, 0xe1a05000},      {0x5af63c, 0xebf04723},
    {0x5af640, 0xe1a07000},      {0x5af6a4, 0x15d52032},      {0x5af6ac, 0x03a020ff},
    {0x5af88c, 0xe5d52032},      {0x5af894, 0xe3a01000},      {0x5ac7a4, 0xe0850008},
    {0x5ac7ac, 0xe35100ff},      {0x5ac7c0, 0xeb015495},
};

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < std::size(Sites); ++i)
        if (pc == Sites[i].pc && word == Sites[i].word)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& code) {
    for (auto s : Sites)
        if (code.Read(s.pc) != s.word)
            return false;
    for (auto s : Guards)
        if (code.Read(s.pc) != s.word)
            return false;
    return true;
}

inline bool Swapped(const RewardHistory& history, U32 slot) {
    return slot < 3 && history.slot == slot && history.koume_swapped;
}

// Event Notes and Schedule use the same notebook icon IDs, distinct from get-item IDs.
template <class Memory>
U32 NotebookIcon(Memory& memory, const RewardHistory& history, U32 event, U32 row, U32 icon) {
    constexpr U32 bottle = 0x0f, heart = 0x60;
    if ((event != Cruise && event != Grave) || !Swapped(history, memory.Read16(Slot)))
        return icon;
    if (event == Cruise && icon == bottle && memory.Read32(row + 40) == CruiseText)
        return heart;
    if (event == Grave && icon == heart && memory.Read32(row + 40) == GraveText)
        return bottle;
    return icon;
}

template <class Memory>
bool SwapOffer(Memory& memory, const RewardHistory& history, U32 slot) {
    if (Swapped(history, slot))
        return true;
    if (slot >= 3 || !enabled)
        return false;
    // Existing saves can predate the Notebook. Check the first win and the
    // Big Poe collectible (scene 48, flag 31) as well as completed events.
    // Entering the cruise or losing a round does not claim the prize.
    return !(memory.Read8(Week + 0x1a) & 0x40) && !(memory.Read32(Save + 0x13b34) & 0x80000000u) &&
           !(memory.Read8(Week + 0x71) & 1) && !(memory.Read8(Week + 0x79) & 1) &&
           !(memory.Read16(Cruise) & 0x44) && !(memory.Read16(Grave) & 0x44);
}

template <class Memory>
bool BigPoeChest(Memory& memory, U32 actor, U32 play) {
    return memory.Read16(play + PlayField::SceneWord) == 0x30 && memory.Read8(play + 0xc260) == 0 &&
           memory.Read16(actor + 0x1c) == 0xb190;
}

// Offers can repeat for many frames or be abandoned. Commit only when the
// game accepts the offer, using the last choice made for that actor and slot.
struct Offer {
    U32 actor = 0, slot = 3;

    void Accept(RewardHistory& history, U32 who, U32 current) {
        if (current == slot && current < 3 && actor == who) {
            history.SelectSlot(current);
            history.koume_swapped = true;
        }
        *this = {};
    }
};

struct Hook {
    Offer cruise, chest;

    template <class Memory, class Registers>
    void Handle(Memory& memory, Registers& regs, U32 site, RewardHistory& history) {
        switch (site) {
        case CruiseOffer:
            regs[2] = regs[6];
            if (regs[6] == Bottle && memory.Read32(regs[4]) == FirstWin) {
                const U32 slot = memory.Read16(Slot);
                cruise = {};
                if (SwapOffer(memory, history, slot)) {
                    regs[2] = Heart;
                    cruise = {regs[5], slot};
                }
            }
            break;
        case CruiseAccepted:
            regs[0] = memory.Read32(regs[4]);
            if (regs[0] == FirstWin && regs[6] == Bottle)
                cruise.Accept(history, regs[5], memory.Read16(Slot));
            break;
        case ChestOffer:
            // Keep GI_HEART_PIECE in En_Box for its native collectible and
            // quest logic. Only the negative item sent to Link changes.
            regs[2] = 0u - regs[0];
            if (regs[0] == Heart && BigPoeChest(memory, regs[4], regs[6])) {
                const U32 slot = memory.Read16(Slot);
                chest = {};
                if (SwapOffer(memory, history, slot)) {
                    regs[2] = 0u - Bottle;
                    chest = {regs[4], slot};
                }
            }
            break;
        case ChestStart:
        case ChestComplete:
            // Both queued notices wait for the actual get-item message.
            regs[2] = Heart;
            if (BigPoeChest(memory, regs[4], regs[6])) {
                const U32 slot = memory.Read16(Slot);
                if (site == ChestStart)
                    chest.Accept(history, regs[4], slot);
                if (Swapped(history, slot))
                    regs[2] = Bottle;
            }
            break;
        case RewardIcon:
            regs[1] = memory.Read8(regs[0] + 0x32);
            if (!regs[8])
                regs[1] = NotebookIcon(memory, history, regs[7], regs[5], regs[1]);
            break;
        case ScheduleReward:
        case ScheduleFlaggedReward:
            // Both calls set icon zero after the game selects an item or hides it (0xff).
            // Here r8 is the icon count, whereas Event Notes uses it as an index.
            regs[2] = NotebookIcon(memory, history, regs[7], regs[5], regs[2]);
            regs[14] = Sites[site].pc + 4;
            regs[15] = 0x601a08;
            break;
        }
    }
};
} // namespace MM3D::ClassicKoume
