// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <cstdint>

namespace MM3D::MaskInventory {

using U32 = std::uint32_t;
inline constexpr U32 Base = 0x77536c;
// Inverse of MM3D's item-to-slot table at 0x626cdc. The Song of Time
// checks for the Deku Mask (0x32) in the sixth mask slot specifically.
inline constexpr std::array<std::uint8_t, 24> BySlot{
    0x3e, 0x38, 0x47, 0x45, 0x40, 0x32, 0x3a, 0x46, 0x39, 0x42, 0x48, 0x33,
    0x3c, 0x3d, 0x37, 0x3f, 0x36, 0x34, 0x43, 0x41, 0x3b, 0x44, 0x49, 0x35,
};

template <class Memory>
void GrantAll(Memory& memory) {
    for (U32 i = 0; i < BySlot.size(); i += 4) {
        U32 word = 0;
        for (U32 j = 0; j < 4; ++j)
            word |= U32(BySlot[i + j]) << (8 * j);
        memory.Write(Base + i, word);
    }
}

// Only the old All masks cheat wrote the complete consecutive sequence.
// Leave partial inventories and every other arrangement alone.
template <class Memory>
void RepairLegacyOrder(Memory& memory) {
    for (U32 i = 0; i < BySlot.size(); i += 4) {
        const auto word = memory.Read(Base + i);
        if (!word)
            return;
        for (U32 j = 0; j < 4; ++j)
            if (((*word >> (8 * j)) & 0xff) != 0x32 + i + j)
                return;
    }
    GrantAll(memory);
}
} // namespace MM3D::MaskInventory
