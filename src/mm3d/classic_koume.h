// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <iterator>
#include "mm3d/reward_history.h"

namespace MM3D::ClassicKoume {
using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 Save = 0x7751d8, Slot = 0x7887f0, Week = Save + 0x1250, Events = Save + 0x18ac;
constexpr U32 Cruise = Events + 2 * 72, Grave = Events + 2 * 103;
constexpr U32 CruiseText = 0x5189, GraveText = 0x51a8;
constexpr U32 Heart = 12, Bottle = 90, FirstWin = 0x673938;
// Keep the existing sites at 0xfff970..75. The next two IDs belong to the test cheats.
constexpr U32 FirstSVC = 0xfff96e;
enum Site {
    ScheduleReward, ScheduleFlaggedReward,
    CruiseOffer, CruiseAccepted, ChestOffer, ChestStart, ChestComplete, RewardIcon
};
struct InstructionSite {
    U32 pc, word;
};
constexpr InstructionSite Sites[]{
    {0x5af898, 0xeb01485a}, {0x5af6b0, 0xeb0148d4},
    {0x4920a0, 0xe1a02006}, {0x492080, 0xe5940000}, {0x588484, 0xe2602000},
    {0x5881fc, 0xe3a0200c}, {0x58820c, 0xe3a0200c}, {0x5ac7a8, 0xe5d01032},
};
constexpr InstructionSite Guards[]{
    {0x4920ac, 0xeb007c7b}, {FirstWin, 0x005a0006}, {FirstWin + 4, 0x5a001300},
    {FirstWin + 12, 0x2d7e080e}, {FirstWin + 16, 0x110ca000}, {FirstWin + 20, 0x0019401a},
    {0x689b20, 0x492028}, {0x588480, 0xe1a01006}, {0x588200, 0xe3a010e2},
    {0x588210, 0xe3a010e3}, {0x588208, 0xebf260b7}, {0x588218, 0xebf260b3},
    {0x5af624, 0xebf012c7}, {0x5af628, 0xe1a05000}, {0x5af63c, 0xebf04723},
    {0x5af640, 0xe1a07000}, {0x5af6a4, 0x15d52032}, {0x5af6ac, 0x03a020ff},
    {0x5af88c, 0xe5d52032}, {0x5af894, 0xe3a01000},
    {0x5ac7a4, 0xe0850008}, {0x5ac7ac, 0xe35100ff}, {0x5ac7c0, 0xeb015495},
};

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < std::size(Sites); ++i)
        if (pc == Sites[i].pc && word == Sites[i].word)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class M>
bool CodeMatches(M& code) {
    for (auto s : Sites)
        if (code.Read(s.pc) != s.word) return false;
    for (auto s : Guards)
        if (code.Read(s.pc) != s.word) return false;
    return true;
}

inline bool Swapped(const RewardHistory& history, U32 slot) {
    return slot < 3 && history.slot == slot && history.koume_swapped;
}

// Event Notes and Schedule use the same notebook icon IDs, distinct from get-item IDs.
template <class M>
U32 NotebookIcon(M& m, const RewardHistory& history, U32 event, U32 row, U32 icon) {
    constexpr U32 bottle = 0x0f, heart = 0x60;
    if ((event != Cruise && event != Grave) || !Swapped(history, m.Read16(Slot))) return icon;
    if (event == Cruise && icon == bottle && m.Read32(row + 40) == CruiseText) return heart;
    if (event == Grave && icon == heart && m.Read32(row + 40) == GraveText) return bottle;
    return icon;
}

template <class M>
bool SwapOffer(M& m, const RewardHistory& history, U32 slot) {
    if (Swapped(history, slot)) return true;
    if (slot >= 3 || !enabled) return false;
    // Existing saves can predate the Notebook. Check the first win and the
    // Big Poe collectible (scene 48, flag 31) as well as completed events.
    // Entering the cruise or losing a round does not claim the prize.
    return !(m.Read8(Week + 0x1a) & 0x40) && !(m.Read32(Save + 0x13b34) & 0x80000000u) &&
           !(m.Read8(Week + 0x71) & 1) && !(m.Read8(Week + 0x79) & 1) &&
           !(m.Read16(Cruise) & 0x44) && !(m.Read16(Grave) & 0x44);
}

template <class M>
bool BigPoeChest(M& m, U32 actor, U32 play) {
    return m.Read16(play + 0x148) == 0x30 && m.Read8(play + 0xc260) == 0 &&
           m.Read16(actor + 0x1c) == 0xb190;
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

    template <class M, class Registers>
    void Handle(M& m, Registers& r, U32 site, RewardHistory& history) {
        switch (site) {
        case CruiseOffer:
            r[2] = r[6];
            if (r[6] == Bottle && m.Read32(r[4]) == FirstWin) {
                const U32 slot = m.Read16(Slot);
                cruise = {};
                if (SwapOffer(m, history, slot)) {
                    r[2] = Heart;
                    cruise = {r[5], slot};
                }
            }
            break;
        case CruiseAccepted:
            r[0] = m.Read32(r[4]);
            if (r[0] == FirstWin && r[6] == Bottle)
                cruise.Accept(history, r[5], m.Read16(Slot));
            break;
        case ChestOffer:
            // Keep GI_HEART_PIECE in En_Box for its native collectible and
            // quest logic. Only the negative item sent to Link changes.
            r[2] = 0u - r[0];
            if (r[0] == Heart && BigPoeChest(m, r[4], r[6])) {
                const U32 slot = m.Read16(Slot);
                chest = {};
                if (SwapOffer(m, history, slot)) {
                    r[2] = 0u - Bottle;
                    chest = {r[4], slot};
                }
            }
            break;
        case ChestStart:
        case ChestComplete:
            // Both queued notices wait for the actual get-item message.
            r[2] = Heart;
            if (BigPoeChest(m, r[4], r[6])) {
                const U32 slot = m.Read16(Slot);
                if (site == ChestStart) chest.Accept(history, r[4], slot);
                if (Swapped(history, slot)) r[2] = Bottle;
            }
            break;
        case RewardIcon:
            r[1] = m.Read8(r[0] + 0x32);
            if (!r[8]) r[1] = NotebookIcon(m, history, r[7], r[5], r[1]);
            break;
        case ScheduleReward:
        case ScheduleFlaggedReward:
            // Both calls set icon zero after the game selects an item or hides it (0xff).
            // Here r8 is the icon count, whereas Event Notes uses it as an index.
            r[2] = NotebookIcon(m, history, r[7], r[5], r[2]);
            r[14] = Sites[site].pc + 4;
            r[15] = 0x601a08;
            break;
        }
    }
};
} // namespace MM3D::ClassicKoume
