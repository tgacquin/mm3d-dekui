// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <bit>
#include <cstdint>

namespace MM3D::RomaniRanch {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 TravelTicks = 3600;
constexpr U32 HardSpeedPercent = 175;

// The native path uses elapsed game time since this alien's spawn. Scaling just
// the slope keeps the Inverted Song of Time and the respawn schedule intact.
constexpr U32 ProgressRate(bool hard) {
    const float speed = hard ? HardSpeedPercent / 100.f : 1.f;
    return std::bit_cast<U32>(speed / TravelTicks);
}
static_assert(ProgressRate(false) == 0x3991a2b4);

// On re-entry two actors independently check the first tick *past* arrival.
constexpr U32 ArrivalDeadline(U32 first_spawn, bool hard) {
    const U32 ticks = hard ? TravelTicks * 100 / HardSpeedPercent : TravelTicks;
    return first_spawn + ticks + 1;
}

struct Layout {
    U32 progress;
    U32 ranch_check;
    U32 invasion_check;
};
constexpr Layout Layouts[]{{0x50afcc, 0x439470, 0x4ad438}, {0x50b12c, 0x4395c8, 0x4ad580}};
constexpr U32 RateWord = 0xeddf0a34;     // VLDR s1, [pc, #208]
constexpr U32 DeadlineWord = 0xe2800011; // ADD r0, r0, #17 after ADD r0, r1, #3584
constexpr U32 RateSVC = 0xfff92e, DeadlineSVC = 0xfff92f;

// The radar compares the actor ID with 400 before branching to a shared
// marker draw. Keep the EQ condition so other actors never enter this hook.
constexpr U32 MarkerPCs[]{0x4fd338, 0x4fd498};
constexpr U32 MarkerBranch = 0x0a00008e, MarkerSVC = 0xfff94f;
constexpr U32 DrawMarker = 0x23c, NextActor = 0x248; // relative to the following instruction

constexpr bool MarkerSite(U32 pc) {
    return pc == MarkerPCs[0] || pc == MarkerPCs[1];
}

// The invasion spawns actor 400 with the path in the high byte, type in
// bits 4–7 and instance index in bits 0–2. The dog and UFO share this ID.
constexpr U32 MarkerTarget(U32 resume, U32 params, bool hard) {
    const bool alien = (params & 0xf0) == 0x10;
    return resume + (hard && alien ? NextActor : DrawMarker);
}

constexpr U32 Instruction(U32 pc, U32 word) {
    if (word == MarkerBranch && MarkerSite(pc))
        return 0x0f000000 | MarkerSVC; // SVCEQ
    if (word != RateWord && word != DeadlineWord)
        return word;
    for (const auto& layout : Layouts) {
        if (pc == layout.progress && word == RateWord)
            return 0xef000000 | RateSVC;
        if ((pc == layout.ranch_check || pc == layout.invasion_check) && word == DeadlineWord)
            return 0xef000000 | DeadlineSVC;
    }
    return word;
}

// Require the whole layout so the movement and re-entry checks agree.
template <class Memory>
bool CodeMatches(Memory& code, U32 pc) {
    if (MarkerSite(pc)) {
        const U32 resume = pc + 4;
        return code.Read(pc - 8) == 0xe1d400f0 && code.Read(pc - 4) == 0xe3500e19 &&
               code.Read(pc) == MarkerBranch && code.Read(pc + 4) == 0xca000040 &&
               code.Read(resume + DrawMarker) == 0xe59d0004 &&
               code.Read(resume + DrawMarker + 4) == 0xe28d1008 &&
               code.Read(resume + NextActor) == 0xe5944134;
    }
    for (const auto& [progress, ranch, invasion] : Layouts) {
        if (pc != progress && pc != ranch && pc != invasion)
            continue;
        return code.Read(progress - 4) == 0xee002a10 && code.Read(progress) == RateWord &&
               code.Read(progress + 4) == 0xeeb80ac0 && code.Read(progress + 8) == 0xee200a20 &&
               code.Read(progress + 8 + 208) == ProgressRate(false) &&
               code.Read(ranch - 4) == 0xe2810c0e && code.Read(ranch) == DeadlineWord &&
               code.Read(ranch + 4) == 0xe15c0000 &&
               code.Read(invasion - 4) == 0xe2810c0e && code.Read(invasion) == DeadlineWord &&
               code.Read(invasion + 4) == 0xe1500002;
    }
    return false;
}

} // namespace MM3D::RomaniRanch
