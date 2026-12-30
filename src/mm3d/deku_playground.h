// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstdint>

#include "mm3d/guest_addresses.h"

namespace MM3D::DekuPlayground {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};
constexpr U32 FirstRecord = GuestAddress::ActiveSave + 0x11b0;
constexpr std::array<U32, 3> Targets{4500, 4000, 3500}; // Centiseconds, days 1–3
constexpr U32 FirstSVC = 0xfff930;

enum Hook : U32 {
    Rules, Warning, TimerColor, Finish, ResultText, Reward, SaveRecord, Platform, PlatformInit
};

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
    Site{0x4cea60, 0xe3a05000, 0xe1c45cb0}, // Lift scale initialized, before collision registration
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
    // Use the record the game selected so the rules, HUD and reward all agree.
    const auto load = [&](U32 reg, U32 offset = 0) {
        const U32 address = regs[reg] + offset;
        const U32 delta = address - FirstRecord;
        const U32 index = delta / sizeof(U32);
        if (hard && delta % sizeof(U32) == 0 && index < Targets.size()) {
            // Result text tests elapsed <= record. Finish and reward use strict <.
            regs[reg] = Targets[index] - (hook == ResultText ? 1u : 0u);
        } else {
            regs[reg] = memory.Read(address).value_or(0);
        }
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
    case ResultText:
        load(0);
        break;
    case Reward:
        load(2);
        break;
    case SaveRecord:
        // A normal win always beats the saved record. A hard-mode win might not.
        // Protect both time and name even if the option was switched off
        // between finishing and collecting the reward.
        if (regs[3] >= memory.Read(regs[0]).value_or(~0u))
            regs[15] = RecordReturn;
        else
            memory.Write(regs[0], regs[3]);
        break;
    case PlatformInit: {
        regs[5] = 0; // Displaced MOV r5, #0
        // The lift model and dynamic collision share this scale. Keep the native
        // height and the separately spawned flower and rupee at their original sizes.
        constexpr U32 normal = std::bit_cast<U32>(0.1f);
        constexpr U32 narrow = std::bit_cast<U32>(0.1f * 0.85f);
        const U32 lift = regs[4];
        if (hard && memory.Read(lift + 0x58) == normal && memory.Read(lift + 0x60) == normal) {
            memory.Write(lift + 0x58, narrow);
            memory.Write(lift + 0x60, narrow);
        }
        break;
    }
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
