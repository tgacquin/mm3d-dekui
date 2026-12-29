// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstdint>

namespace MM3D::DekuPlayground {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};
constexpr U32 Target = 45 * 100; // Native timer units are centiseconds.
constexpr U32 FirstSVC = 0xfff930;

enum Hook : U32 { Rules, Warning, TimerColor, Finish, ResultText, Reward, SaveRecord, Platform };

struct Site {
    U32 pc, word, next;
};

constexpr std::array Sites{
    Site{0x613130, 0xe59001b0, 0xe0800100}, // Day-specific record in the rules
    Site{0x1b7ee0, 0xe5911000, 0xe1c920d0}, Site{0x1b80ac, 0xe5900000, 0xe052c000},
    Site{0x39ddf8, 0xe5911000, 0xe0500001}, // All six rupees collected
    Site{0x45ab58, 0xe5900000, 0xe891000a}, Site{0x49f4b0, 0xe5922000, 0xe0512002},
    Site{0x2ed1c8, 0xe5803000, 0xe5910014}, // Store record before copying the player's name
    Site{0x4dc964, 0xed140a6c, 0xe2444e22}, // Platform step toward the next waypoint
};

constexpr U32 RecordReturn = 0x2ed214;

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < Sites.size(); ++i)
        if (pc == Sites[i].pc && word == Sites[i].word)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (const auto [pc, word, next] : Sites) {
        const auto actual = memory.Read(pc);
        if ((actual != word && actual != Instruction(pc, word)) || memory.Read(pc + 4) != next)
            return false;
    }
    return memory.Read(RecordReturn) == 0xe49d4004 && memory.Read(RecordReturn + 4) == 0xe12fff1e;
}

template <class Memory, class Registers, class ExtRegisters>
void Handle(Memory& memory, Registers& regs, ExtRegisters& s, U32 hook) {
    const bool hard = enabled.load();
    // Substitute the target only where the playground compares or displays its
    // daily records. Leave the separate round timeout and the save data alone.
    const auto load = [&](U32 reg, U32 offset = 0, U32 target = Target) {
        regs[reg] = hard ? target : memory.Read(regs[reg] + offset).value_or(0);
    };
    switch (hook) {
    case Rules:
        load(0, 0x1b0);
        break;
    case Warning:
    case Finish:
        load(1);
        break;
    case TimerColor:
        load(0);
        break;
    case ResultText:
        // This branch tests elapsed <= record. Finish and reward use strict <.
        load(0, 0, Target - 1);
        break;
    case Reward:
        load(2);
        break;
    case SaveRecord:
        // A normal win always beats the saved record. A 45s win might not.
        // Protect both time and name even if the option was switched off
        // between finishing and collecting the reward.
        if (regs[3] >= memory.Read(regs[0]).value_or(~0u))
            regs[15] = RecordReturn;
        else
            memory.Write(regs[0], regs[3]);
        break;
    case Platform: {
        // VLDR s0,[r4,#-432]. Scale only the movement argument so acceleration,
        // braking and waypoint handling never compound the multiplier.
        const U32 speed = memory.Read(regs[4] - 432).value_or(0);
        s[0] = hard ? std::bit_cast<U32>(std::bit_cast<float>(speed) * 1.25f) : speed;
        break;
    }
    }
}
} // namespace MM3D::DekuPlayground
