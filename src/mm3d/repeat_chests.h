// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/reward_history.h"
#include <array>
#include <atomic>
#include <cstdint>

namespace MM3D::RepeatChests {
using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 Offer = 0x58847c, Open = 0x5883c8;
constexpr U32 OfferSVC = 0xfffa74, OpenSVC = 0xfffa75;
constexpr U32 OfferWord = 0xe5940418, OpenWord = 0xe5d4001c;
constexpr U32 Instruction(U32 pc, U32 word) {
    if (pc == Offer && word == OfferWord) return 0xef000000 | OfferSVC;
    if (pc == Open && word == OpenWord) return 0xef000000 | OpenSVC;
    return word;
}

// Validate both paths, including the get-item table (1-based, eight bytes
// per entry), the negated chest offer and the native treasure flag setter.
constexpr std::array<std::array<U32, 2>, 15> Checks{{
    {0x671ce8, 0x000b0006}, {0x31cb38, 0xe5840418},
    {0x588480, 0xe1a01006}, {0x588484, 0xe2602000}, {0x58848c, 0xebfc324d},
    {0x5883d0, 0xe200101f}, {0x5883e0, 0xeafcfa5c}, {0x4c6d58, 0xe2800a02},
    {0x68f220, 0xffb00084}, {0x68f228, 0xffaf0185}, {0x68f230, 0xffae0286},
    {0x68f238, 0xffae0287}, {0x68f240, 0xffac1488}, {0x68f248, 0xffab1489},
    {0x68f250, 0xffbd138a},
}};
template<class M> bool CodeMatches(M& m) {
    const auto offer = m.Read(Offer), open = m.Read(Open);
    if ((offer != OfferWord && offer != Instruction(Offer, OfferWord)) ||
        (open != OpenWord && open != Instruction(Open, OpenWord))) return false;
    for (auto [pc, word] : Checks)
        if (m.Read(pc) != word) return false;
    return true;
}

template<class M, class Registers>
void Handle(M& m, Registers& r, U32 svc, RewardHistory& history) {
    const U32 actor = r[4];
    const bool opening = svc == OpenSVC;
    // Replay LDRB r0,[r4,#0x1c] on opening or LDR r0,[r4,#0x418] on offer.
    const auto native = m.Read(actor + (opening ? 0x1c : 0x418));
    r[0] = native.value_or(0);
    if (opening) r[0] &= 255;
    if (!enabled || !native) return;

    // Get-item IDs 3 through 7 are 10, 20, 50, 100 and 200 rupees.
    const U32 item = opening ? m.Read(actor + 0x418).value_or(0) : *native;
    if (item < 3 || item > 7) return;
    const auto params = opening ? native : m.Read(actor + 0x1c);
    // Exclude replacement rewards in chests authored for a different item.
    if (!params || ((*params >> 5) & 0x7f) != item) return;
    const U32 scene = m.Read(r[6] + 0x148).value_or(~0u) & 0xffff;
    const U32 slot = m.Read(0x7887f0).value_or(~0u) & 0xffff;
    if (scene >= history.current.size() || slot >= 3) return;
    const U32 flag = 1u << (*params & 31);
    if (opening) {
        history.SelectSlot(slot);
        history.current[scene] |= flag;
    } else if (history.slot == slot && (history.previous[scene] & flag)) {
        r[0] = 2; // Blue rupee. Native presentation and wallet handling stay together.
    }
}
} // namespace MM3D::RepeatChests
