// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <numeric>
#include <random>
#include "mm3d/guest_addresses.h"

namespace MM3D::DoggyRacetrack {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 DogCount = 14, SpeedTable = 0x681c3c, DogTable = SpeedTable + 56;
constexpr U32 DogStride = 16, SpeedClass = 8, SwitchPoint = 12;
constexpr U32 PayoutOffset = 0xd58, ResultTextOffset = 0xf0, FirstPlaceText = 0x352a;
constexpr U32 FirstSVC = 0xfff900;

constexpr U32 InitialSpeedPC = 0x4006e8;
constexpr U32 EarlyPacePC = 0x2dbc70;
constexpr U32 StartingPacePC = 0x2dbcc8;
constexpr U32 EarlySpeedPC = 0x2dbce8;
constexpr U32 SwitchPointReadPC = 0x2dbd14;
constexpr U32 LateSpeedPC = 0x2dbd30;
constexpr U32 SprintSpeedPC = 0x2dbde4;
constexpr U32 PayoutPlacePC = 0x49b118;
constexpr U32 BonusPayoutPC = 0x3ca7a4;
constexpr U32 PayoutTable = 0x49b128;

enum SiteIndex : U32 {
    InitialSpeed, EarlyPace, StartingPace, EarlySpeed, SwitchPointRead, LateSpeed, SprintSpeed,
    PayoutPlace, BonusPayout
};
struct Site {
    U32 pc, word, next;
};
constexpr std::array Sites{
    Site{InitialSpeedPC, 0xe1d000f8, 0xe7910180},
    Site{EarlyPacePC, 0xe1d000b8, 0xe3500005}, // EarlyPace tests for the fast starter
    Site{StartingPacePC, 0xe1d000f8, 0xe7990180},
    Site{EarlySpeedPC, 0xe1d000f8, 0xe0890180},
    Site{SwitchPointReadPC, 0xe1d000fc, 0xe1510000},
    Site{LateSpeedPC, 0xe1d000f8, 0xe0890180},
    Site{SprintSpeedPC, 0xe1d010f8, 0xed900a00}, // SprintSpeed loads r1, keeping r0 for the multiplier
    Site{PayoutPlacePC, 0xe1a011a1, 0xe3510006}, // PayoutPlace unpacks the finish order
    Site{BonusPayoutPC, 0xe5940d58, 0xe3500096}, // BonusPayout precedes the native 150-rupee test
};
constexpr U32 Guards[][2]{
    {0x400890, DogTable}, {0x2dbe58, SpeedTable}, {0x2dbc44, 0xe2897038},
    {0x400754, 0xe1c020be}, // Native condition assignment
    {0x49b398, GuestAddress::ActiveSave},
    {PayoutPlacePC - 4, 0xe5d1102b}, {PayoutPlacePC + 8, 0x379ff101},
    {PayoutTable + 4, 0x49b140}, {PayoutTable + 8, 0x49b170}, {PayoutTable + 12, 0x49b1a0},
    {0x49b39c, FirstPlaceText}, {0x49b1e4, 0xe1d51fb0}, {0x49b3b0, 0x3ca62c},
    {BonusPayoutPC + 8, 0xba000029}, {0x3ca914, 0x352e},
};

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < Sites.size(); ++i)
        if (pc == Sites[i].pc && word == Sites[i].word)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (const auto& [pc, word, next] : Sites) {
        const auto actual = memory.Read(pc);
        if ((actual != word && actual != Instruction(pc, word)) || memory.Read(pc + 4) != next)
            return false;
    }
    for (const auto& [pc, word] : Guards)
        if (memory.Read(pc) != word)
            return false;
    return true;
}

struct Hook {
    std::minstd_rand generator{
        static_cast<U32>(std::chrono::steady_clock::now().time_since_epoch().count())};
    std::array<U32, DogCount> order{};
    U32 initialized{};
    bool hard{};

    // Each racer initializes once. A repeated index starts the next field,
    // even if the last race ended early. Keep the same rules through payout.
    void Initialize(U32 index) {
        const U32 bit = 1u << index;
        if (!initialized || (initialized & bit)) {
            initialized = 0;
            hard = enabled.load();
            std::iota(order.begin(), order.end(), 0u);
            if (hard)
                std::shuffle(order.begin(), order.end(), generator);
        }
        initialized |= bit;
    }

    template <class Memory, class Registers>
    void Handle(Memory& memory, Registers& regs, U32 site) {
        if (site == PayoutPlace) {
            const U32 place = regs[1] >> 3;
            // Six and up use the game's loss dialogue and pay nothing.
            regs[1] = hard && (place == 4 || place == 5) ? 6 : place;
            return;
        }
        if (site == BonusPayout) {
            // Winnings have already been paid. Only gate the bonus comparison.
            regs[0] = memory.Read(regs[4] + PayoutOffset).value_or(0);
            if (hard) {
                const auto result = memory.Read(regs[5] + ResultTextOffset).value_or(0);
                if ((result & 0xffff) != FirstPlaceText)
                    regs[0] = 0;
            }
            return;
        }

        // Redirect just the speed class and its matching switch point. The
        // actual dog's coat, Mask of Truth condition and sprint state stay put.
        U32 row = regs[0];
        const U32 delta = row - DogTable;
        if (delta < DogCount * DogStride && delta % DogStride == 0) {
            const U32 index = delta / DogStride;
            if (site == InitialSpeed)
                Initialize(index);
            if (hard)
                row = DogTable + order[index] * DogStride;
        }
        const U32 offset = site == SwitchPointRead ? SwitchPoint : SpeedClass;
        const U32 value = memory.Read(row + offset).value_or(0) & 0xffff;
        regs[site == SprintSpeed ? 1 : 0] =
            site == EarlyPace ? value : static_cast<U32>(static_cast<std::int16_t>(value));
    }
};
} // namespace MM3D::DoggyRacetrack
