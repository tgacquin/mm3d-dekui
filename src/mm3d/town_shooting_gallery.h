// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <random>

namespace MM3D::TownShootingGallery {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 StartPC = 0x46c284, StartWord = 0xe59f0010, StartSVC = 0xfff940;
constexpr U32 WavePC = 0x3ba4ec, WaveWord = 0xe1a04000, WaveSVC = 0xfff941;
constexpr U32 LayoutPC = 0x3ba620, LayoutWord = 0xe2800001, LayoutSVC = 0xfff948;
constexpr U32 RunGame = 0x3ba4d0, Current = 0x778730, Limit = 0x778768;

// Timer slot 1 uses centiseconds. Each wave ends with a one-second gap.
constexpr U32 Waves = 15, Shorten = 100, Wave = 500 - Shorten, Gap = 100;
constexpr U32 Round = Waves * Wave, NormalRound = Waves * 500;
constexpr U32 LayoutTablePC = 0x3ba6c4;

constexpr U32 Instruction(U32 pc, U32 word) {
    if (pc == StartPC && word == StartWord)
        return 0xef000000 | StartSVC;
    if (pc == WavePC && word == WaveWord)
        return 0xef000000 | WaveSVC;
    if (pc == LayoutPC && word == LayoutWord)
        return 0xef000000 | LayoutSVC;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    return memory.Read(StartPC - 4) == 0xebfd2f0a && memory.Read(StartPC) == StartWord &&
           memory.Read(StartPC + 4) == 0xe5860284 && memory.Read(0x46c29c) == RunGame &&
           memory.Read(LayoutPC - 8) == 0xe59f10a4 && memory.Read(LayoutPC - 4) == 0xe7911100 &&
           memory.Read(LayoutPC) == LayoutWord && memory.Read(LayoutPC + 4) == 0xe588128c &&
           memory.Read(WavePC - 4) == 0xe1c900d0 && memory.Read(WavePC) == WaveWord &&
           memory.Read(WavePC + 4) == 0xe1a05001 && memory.Read(0x3ba6a8) == Current &&
           memory.Read(0x3ba6c0) == Limit && memory.Read(0x3ba540) == 0xe3520064 &&
           memory.Read(0x3ba594) == 0xe25110fa && memory.Read(0x3ba610) == 0xe350000f;
}

// The host checks waves on a five-second timeline. Skip the last second
// of exposure, keeping the one-second gap and blue-hit penalties intact.
constexpr U32 WaveTime(U32 remaining, U32 limit) {
    if (limit > Round || remaining > limit)
        return remaining;
    const U32 elapsed = limit - remaining;
    const U32 dives = elapsed / Wave + (elapsed % Wave > Wave - Gap);
    return remaining + (Waves - dives) * Shorten;
}

// Only the red hit path at 4e409c increments both scores and sets hit
// type 1. The host consumes and clears that type once per update.
constexpr U32 HitGuards[][2]{
    {0x4e3de0, 0xe3500001}, {0x4e3de4, 0x0a0000ac}, // red target branch
    {0x4e40bc, 0xe1c136b8}, {0x4e40c8, 0xe1c01cb8}, {0x4e40cc, 0xe1c02bb6},
    {0x413280, 0xe1d40cb8}, {0x413284, 0xe3500032}, // perfect score check
};

template <class Memory, class Registers>
void FinishOnRed(Memory& memory, Registers& regs) {
    const U32 host = regs[8], play = regs[7];
    if (!host || !play || !regs[0] || memory.Read(host + 0x284) != RunGame ||
        (memory.Read(host + 0xab4).value_or(0) >> 16) != 1)
        return;
    const U32 score = memory.Read(host + 0xac8).value_or(0) & 0xffff;
    if (!score || score > 50)
        return;
    for (const auto& [pc, word] : HitGuards)
        if (memory.Read(pc) != word)
            return;
    memory.Write16(host + 0xac8, 50);
    memory.Write16(play + 0x8668, 50);
    // Trigger the normal time-up branch, including its cleanup and prize logic.
    memory.Write(Current, 0);
    regs[0] = 0;
}

struct Hook {
    // Six blue hits can also bring the normal limit to 60 seconds. Latch
    // the mode at StartTimer instead of deriving it from the current limit.
    bool hard = false;
    std::array<U32, Waves> layouts{};
    std::minstd_rand generator{
        static_cast<U32>(std::chrono::steady_clock::now().time_since_epoch().count())};

    template <class Memory>
    bool Start(Memory& memory) {
        if (!enabled.load() || memory.Read(Current) != NormalRound ||
            memory.Read(Limit) != NormalRound)
            return false;

        // Shuffle a private copy of the host's packed layouts once per game.
        const auto table = memory.Read(LayoutTablePC);
        if (!table || !*table)
            return false;
        for (U32 i = 0; i < Waves; ++i) {
            const auto layout = memory.Read(*table + 4 * i);
            if (!layout || !*layout || *layout >> 18)
                return false;
            layouts[i] = *layout;
        }
        std::shuffle(layouts.begin(), layouts.end(), generator);
        memory.Write(Current, Round);
        memory.Write(Limit, Round);
        return true;
    }

    template <class Memory, class Registers>
    void Handle(Memory& memory, Registers& regs, U32 svc, bool one_hit = false) {
        if (svc == StartSVC) {
            regs[0] = RunGame; // LDR r0, [pc, #16] after StartTimer(1, 75)
            hard = Start(memory);
        } else if (svc == LayoutSVC) {
            if (hard && regs[0] < Waves)
                regs[1] = layouts[regs[0]];
            ++regs[0]; // ADD r0, r0, #1
        } else {
            // The host reloads the real countdown from memory to check time-up.
            if (!regs[1]) {
                if (hard)
                    regs[0] = WaveTime(regs[0], memory.Read(Limit).value_or(NormalRound));
                if (one_hit)
                    FinishOnRed(memory, regs);
            }
            regs[4] = regs[0]; // MOV r4, r0
        }
    }
};
} // namespace MM3D::TownShootingGallery
