// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <cstdint>

namespace MM3D {
// Each scene has a 32-bit chest flag mask at play + 0x2304. Promote flags
// at the Song of Time transition. Owl saves retain both sets independently.
struct RewardHistory {
    using U32 = std::uint32_t;
    std::array<U32, 256> previous{}, current{};
    U32 enemy_defeats = 0; // Legacy DKC2–4 save field. No longer used for drops.
    // Last late payment, retained across cycles until the wallet is earned.
    U32 spider_house_day = 0;
    // Only the alternate order needs a record. Native quest flags identify stock progress.
    bool koume_swapped = false;
    unsigned slot = 3;

    void SelectSlot(unsigned selected) {
        if (slot != selected) {
            *this = {};
            slot = selected;
        }
    }

    void NextCycle() {
        enemy_defeats = 0;
        for (unsigned i = 0; i < previous.size(); ++i) {
            previous[i] |= current[i];
            current[i] = 0;
        }
    }
    bool Empty() const {
        if (enemy_defeats || spider_house_day || koume_swapped) return false;
        for (unsigned i = 0; i < previous.size(); ++i)
            if (previous[i] || current[i]) return false;
        return true;
    }
};
} // namespace MM3D
