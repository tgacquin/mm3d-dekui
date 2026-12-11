// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>

namespace MM3D::TargetRecenter {
using U32 = std::uint32_t;
inline std::atomic<bool> enabled{false};

// PARALLEL1 initializes its entry timer once, then eases yaw over the
// remaining triangular number of steps. Both games use that yaw routine.
// OoT3D 0x275860 reads four ticks from the camera registers at +0x1c2.
constexpr U32 Retail = 0x492dd0, Restoration = 0x492c78;
constexpr U32 Store = 0xe1c502b2, SVC = 0xfffb73;
constexpr U32 NativeTicks = 9, OotTicks = 4;

template<class M> bool Matches(M& m, U32 pc) {
    return (pc == Retail || pc == Restoration) &&
           m.Read(pc-16) == 0xe5d40026 && m.Read(pc-12) == 0xe3100004 &&
           m.Read(pc-8) == 0x13a0001e && m.Read(pc-4) == 0x03a00009 &&
           m.Read(pc) == Store && m.Read(pc+4) == 0xe59410a0 &&
           m.Read(pc+8) == 0xe59400a4;
}

template<class M> U32 EntryTicks(M& m, U32 camera, U32 ticks) {
    if (!enabled.load() || ticks != NativeTicks) return ticks;
    const auto mode = m.Read(camera+0x158);
    const auto params = m.Read(camera+0x24); // upper half holds PARALLEL1 interface flags
    if (!mode || (*mode & 0xffff) != 10 || !params || ((*params >> 16) & 0xe) != 2)
        return ticks;
    const U32 play = m.Read(camera+0xa0).value_or(0);
    if (!play || camera != play+0x408 || (m.Read(play+0xa78).value_or(~0u) >> 16) != 0)
        return ticks;
    const U32 player = m.Read(play+0x20dc).value_or(0);
    if (!player || m.Read(camera+0xa4) != player || m.Read(player+0xdfc) != 0u) return ticks;
    return OotTicks;
}
} // namespace MM3D::TargetRecenter
