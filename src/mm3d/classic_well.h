// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/region.h"
#include "mm3d/resource_bytes.h"

namespace MM3D::ClassicWell {
inline std::atomic_bool requested{false};
inline std::atomic_bool enabled{false};

// The two reads of the request table (inventory check and payment) must agree
// even if the menu is opened between them. Patch the session image once.
inline bool Apply(std::uint64_t title, ResourceBytes::Bytes& code) {
    using namespace ResourceBytes;
    constexpr U32 base = 0x100000;
    constexpr U32 table = 0x68515c - base;
    if (!Region::Supported(title) || code.size() < table + 160 ||
        Hash(code, 0x45f75c - base, 0x45f86c - base) != 0x490f9b0f1cec491eULL ||
        Hash(code, 0x45fb6c - base, 0x45fc1c - base) != 0x87438d6ecee08413ULL ||
        Hash(code, table, table + 160) != 0xe28ad8768d54c229ULL)
        return false;

    // En_Talk_Gibud compares the presented action with the table, then
    // normally accepts additional potion and milk actions. Keep the exact
    // comparison in r8 and require the native bottle inventory check.
    Put(code, 0x45f764 - base, 0xe3a0b000); // mov r11, #0
    Put(code, 0x45f778 - base, 0xea00001d); // b 0x45f7f4
    // Each row is {action, item, amount, bottled}.
    Put(code, table + 1 * 16 + 8, 5);  // Magic Beans
    Put(code, table + 5 * 16 + 8, 10); // Deku Nuts
    Put(code, table + 6 * 16 + 8, 10); // Bombs
    return true;
}
} // namespace MM3D::ClassicWell
