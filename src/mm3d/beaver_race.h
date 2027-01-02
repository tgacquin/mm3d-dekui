// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include "mm3d/guest_addresses.h"

namespace MM3D::BeaverRace {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 RingCount = GuestAddress::ActiveSave + 0x3698;
constexpr U32 BonusSeconds = 3;

constexpr U32 StartSeconds(U32 rings, bool rematch) {
    if (rings == 20)
        return rematch ? 29u : 31u;
    return rematch ? 21u : 25u;
}

constexpr U32 TimerSVC = 0xfff95a, RingSVC = 0xfff95b;
constexpr U32 TimerWord = 0xe3a00004; // MOV r0, #4 (timer slot)
constexpr U32 RingWord = 0xe1a00005;  // MOV r0, r5 (play state)

struct Layout {
    U32 first_start, ring, start_timer;
};
constexpr Layout Layouts[]{{0x2da6f0, 0x309d20, 0x3b7eb0}, {0x2da638, 0x309c6c, 0x3b8008}};

// Each brother has separate start calls for the initial race and both rematches.
struct Start {
    U32 offset, seconds;
};
constexpr Start Starts[]{{0, 100}, {0x54, 120}, {0x6c, 110},
                         {0x104, 100}, {0x11c, 120}, {0x134, 110}};

constexpr U32 Instruction(U32 pc, U32 word) {
    if (word == RingWord && (pc == Layouts[0].ring || pc == Layouts[1].ring))
        return 0xef000000 | RingSVC;
    if (word == TimerWord)
        for (const auto& layout : Layouts)
            for (auto start : Starts)
                if (pc == layout.first_start + start.offset)
                    return 0xef000000 | TimerSVC;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& code, U32 pc) {
    for (const auto& [first, ring, timer] : Layouts) {
        // The two layouts overlap, so match the exact instruction first.
        bool recognized = pc == ring;
        for (auto start : Starts)
            recognized |= pc == first + start.offset;
        if (!recognized)
            continue;
        for (auto start : Starts) {
            const U32 slot = first + start.offset;
            const U32 call = 0xeb000000 | ((timer - slot - 12) >> 2);
            if (code.Read(slot - 4) != (0xe3a01000 | start.seconds) ||
                code.Read(slot) != TimerWord || code.Read(slot + 4) != call)
                return false;
        }
        // Both brothers write the ring count to [r8, #152] before starting the clock.
        if (code.Read(first + 0x30) != RingCount - 152 || code.Read(first - 0x2c) != 0xe1c809b8 ||
            code.Read(first + 0xd8) != 0xe1c809b8)
            return false;
        // Check the timer storage and the successful crossing branch together.
        return code.Read(timer) == 0xe59fc07c &&
               code.Read(timer + 0x40) == 0xe28cce55 && code.Read(timer + 0x50) == 0xe88c0006 &&
               code.Read(timer + 0x58) == 0xe28ccf62 && code.Read(timer + 0x64) == 0xe88c0006 &&
               code.Read(timer + 0x84) == GuestAddress::ActiveSave &&
               code.Read(ring - 0x78) == 0xe1510ca0 && code.Read(ring - 0x74) == 0x1a00002b &&
               code.Read(ring - 0x1c) == 0x8a000032 && code.Read(ring - 8) == 0xe3811001 &&
               code.Read(ring - 4) == 0xec820a02 && code.Read(ring) == RingWord &&
               code.Read(ring + 4) == 0xe584121c && code.Read(ring + 0x18) == 0xe584020c;
    }
    return false;
}

constexpr U32 Entrance = GuestAddress::ActiveSave + 0x3518;
constexpr U32 RaceStart = 0x8e10;
constexpr U32 State = GuestAddress::ActiveSave + 0x3544;
constexpr U32 Remaining = GuestAddress::ActiveSave + 0x3570;
constexpr U32 Limit = GuestAddress::ActiveSave + 0x35a8;

struct Hook {
    // Remember the mode at the start so mid-race settings changes apply next time.
    U32 initial{}, rings{};

    template <class Registers>
    void StartRace(Registers& regs, U32 count) {
        initial = 0;
        rings = count;
        regs[0] = 4;
        if (!enabled.load() || (count != 20 && count != 25))
            return;
        // Both the Heart Piece rematch (110s) and later repeats (100s) use the shorter start.
        regs[1] = StartSeconds(count, regs[1] != 120);
        initial = regs[1] * 100;
    }

    // The rotating ring changes to its collected action immediately after this
    // instruction. Waiting for the score counter would delay the bonus until the
    // ring finished shrinking, which can cost the player a close finish.
    template <class Memory, class Registers>
    void PassRing(Memory& memory, Registers& regs) {
        regs[0] = regs[5];
        if (!initial || memory.Read(Entrance) != RaceStart ||
            (memory.Read(State).value_or(0) & 0xff) != 4)
            return;

        // The game recalculates remaining time from the limit and elapsed time
        // every frame. Both are 64-bit centiseconds. Only their low words change.
        constexpr U32 bonus = BonusSeconds * 100;
        const auto limit = memory.Read(Limit), left = memory.Read(Remaining);
        if (!limit || !left || !*left || *left > *limit || memory.Read(Limit + 4) != 0 ||
            memory.Read(Remaining + 4) != 0)
            return;
        if (*limit < initial || *limit >= initial + rings * bonus || (*limit - initial) % bonus)
            return;
        memory.Write(Limit, *limit + bonus);
        memory.Write(Remaining, *left + bonus);
    }
};

} // namespace MM3D::BeaverRace
