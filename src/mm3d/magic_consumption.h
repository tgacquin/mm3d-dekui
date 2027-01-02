// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>

namespace MM3D::MagicConsumption {

using U32 = std::uint32_t;
inline std::atomic<float> multiplier{1.f};

// One unit is half a charged spin. The global multiplier applies when the game requests magic.
constexpr int ChargedSpinUnits = 2;
constexpr int MaxQuickSpinUnits = 4 * ChargedSpinUnits;

constexpr int Quarters(float value) {
    return int(std::clamp(value, 1.f, 2.f) * 4.f + .5f);
}

enum class Operation { Request, Reserve, Payment, Immediate, Arrow, Bubble, Beam, Spikes, Startup, Tick, Reload };
struct Site {
    U32 restoration, original, word, next;
    Operation op;
};

// Each substitution replays a non-flag-setting instruction. Validate the full
// set together so a changed eligibility check cannot leave a scaled debit.
constexpr std::array<Site, 15> Sites{{
    {0x2264d0, 0x2262c0, 0xe1a05001, 0xe1a07000, Operation::Request},
    {0x2265ec, 0x2263dc, 0xe1c458be, 0xe1c408b4, Operation::Reserve}, // projectile
    {0x2266a8, 0x226498, 0xe1c458be, 0xe3580000, Operation::Reserve}, // charged spin
    {0x334ad0, 0x334a98, 0xe0421001, 0xe6af1071, Operation::Payment},
    {0x2267a8, 0x226598, 0xe0400005, 0xe5ca013f, Operation::Immediate},
    {0x226dac, 0x226b9c, 0xe1d003df, 0xe1500001, Operation::Arrow},
    {0x22f830, 0x22f63c, 0xe1d113df, 0xe3510002, Operation::Bubble},
    {0x235d8c, 0x235b98, 0xe5d0013f, 0xe3500000, Operation::Beam},
    {0x1f8684, 0x1f8474, 0xe1d003df, 0xe3500002, Operation::Spikes},
    {0x171460, 0x171304, 0xe2400002, 0xe5cb013f, Operation::Startup},
    {0x1713e4, 0x171288, 0xe2411001, 0xe6bf1071, Operation::Tick}, // Lens
    {0x1714dc, 0x171380, 0xe2411001, 0xe6bf1071, Operation::Tick}, // spikes/barrier
    {0x1715d4, 0x171478, 0xe2411001, 0xe6bf1071, Operation::Tick}, // Giant's Mask
    {0x171444, 0x1712e8, 0xe1c413bc, 0xea000034, Operation::Reload},
    {0x17151c, 0x1713c0, 0xe1c413bc, 0xe1d508b6, Operation::Reload},
}};
constexpr U32 FirstSVC = 0xfff800, EndSVC = FirstSVC + Sites.size();

inline U32 Instruction(U32 pc, U32 word) {
    if (pc < 0x171288 || (pc > 0x235d8c && pc != 0x334ad0 && pc != 0x334a98))
        return word;
    for (U32 i = 0; i < Sites.size(); ++i) {
        const auto& site = Sites[i];
        if (word == site.word && (pc == site.restoration || pc == site.original))
            return 0xef000000 | (FirstSVC + i);
    }
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory, U32 pc) {
    for (const auto& site : Sites) {
        if (pc != site.restoration && pc != site.original)
            continue;
        const bool restoration = pc == site.restoration;
        for (const auto& check : Sites) {
            const U32 at = restoration ? check.restoration : check.original;
            if (memory.Read(at) != check.word || memory.Read(at + 4) != check.next)
                return false;
        }
        return memory.Read(0x68d628) == 0x02080404; // Fire, Ice, Light, bubble
    }
    return false;
}

// The meter stores whole units. Keep quarter units separately for payments
// and elapsed time so each advances only when the game spends or ticks.
class Drain {
public:
    template <class Memory, class Registers>
    void Apply(Operation op, Memory& memory, Registers& r, float setting, bool infinite) {
        const U32 rate = Quarters(setting);
        if (rate != last_rate) {
            *this = Drain{};
            last_rate = rate;
        }
        const bool unlimited = infinite || (rate > 4 && (memory.Read8(GuestAddress::WeekEventFlags + 14) & 8));
        const U32 factor = unlimited ? 4 : rate;
        const auto cost = [&](U32 base) { return (base * factor + cost_carry) / 4; };

        switch (op) {
        case Operation::Request:
            // Only a successful request reaches Reserve or Immediate. A
            // rejected request must not replace an outstanding reservation.
            r[5] = r[1];
            if ((r[2] == 0 || r[2] == 4 || r[2] == 7) && std::int32_t(r[1]) > 0) {
                r[5] = cost(r[1]);
                requested = (r[1] * factor) % 4;
            } else {
                requested = 0;
            }
            break;
        case Operation::Reserve:
            memory.Write16(r[4] + 142, r[5]);
            reserved = r[5] ? requested : 0;
            break;
        case Operation::Payment:
            if (r[1] && !unlimited)
                cost_carry = (cost_carry + reserved) % 4;
            reserved = 0;
            r[1] = r[2] - r[1];
            break;
        case Operation::Immediate:
            if (r[5] && !unlimited)
                cost_carry = (cost_carry + requested) % 4;
            r[0] -= r[5];
            break;
        case Operation::Arrow:
        case Operation::Bubble:
        case Operation::Spikes: {
            // Replay LDRSB. Fail the following compare before spawning or
            // powering up. The native minigame exception still runs.
            const unsigned reg = op == Operation::Bubble ? 1 : 0;
            const auto fill = std::int8_t(memory.Read8(r[reg] + 63));
            const U32 base = op == Operation::Arrow ? r[1] : 2;
            r[reg] = factor > 4 && fill > 0 && U32(fill) < cost(base) ? 0 : U32(fill);
            break;
        }
        case Operation::Beam: {
            const U32 fill = memory.Read8(r[0] + 0x13f);
            r[0] = fill < cost(1) ? 0 : fill;
            break;
        }
        case Operation::Startup:
            r[0] -= cost(2); // Native signed clamp follows this store.
            cost_carry = (cost_carry + 2 * factor) % 4;
            break;
        case Operation::Tick: {
            // The native expiry branch requires exactly zero. Carry a whole
            // tick past expiry into the timer reload in the same update.
            tick_carry += factor;
            const U32 ticks = tick_carry / 4;
            tick_carry %= 4;
            overshoot = r[1] == 1 && ticks == 2;
            r[1] -= ticks - overshoot;
            break;
        }
        case Operation::Reload:
            memory.Write16(r[4] + 60, r[1] - (overshoot && r[1] > 1));
            overshoot = false;
            break;
        }
    }

private:
    U32 last_rate = 4;
    U32 requested = 0, reserved = 0, cost_carry = 0;
    U32 tick_carry = 0;
    bool overshoot = false;
};

} // namespace MM3D::MagicConsumption
