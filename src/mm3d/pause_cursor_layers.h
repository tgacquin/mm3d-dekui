// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/native_inventory.h"

namespace MM3D::PauseCursorLayers {

using namespace NativeInventory;

template <class Memory>
void OrderEquippedFrames(Memory& memory, NativeInventory::Hook& inv, U32 layout) {
    if (layout != inv.panel || !inv.inventory_page || !inv.inventory_owner ||
        (inv.pass != 3 && inv.pass != 5) ||
        memory.Read(GuestAddress::CurrentPagePointer) != inv.inventory_owner ||
        memory.Read(inv.inventory_owner + 0x9c).value_or(0) >> 24 != 1 || !inv.CurrentPanel(memory))
        return;
    const U32 all = VisiblePath(memory, layout + 8, {"all"});
    const U32 grid = VisiblePath(
        memory, all,
        {LayoutNamed(memory, layout, "MenuMask") ? "mask_set_pos_g" : "item_set_pos_g"});
    const U32 list = memory.Read(all + 0x14).value_or(0);
    if (!grid || memory.Read(all + 0x18).value_or(0) < 5 || !Pointer(list, 20) ||
        memory.Read(list + 16) != grid)
        return;
    constexpr const char* names[]{"set_frame3_g", "set_frame2_g", "set_frame1_g", "set_frame0_g"};
    std::array<U32, 4> equipped{};
    for (unsigned i = 0; i < 4; ++i) {
        equipped[i] = memory.Read(list + 4 * i).value_or(0);
        if (!Named(memory, equipped[i], names[i]))
            return;
    }

    // Children paint last to first. Put the attached opening grid above its
    // four blue frames. The separate yellow cursor follows in the draw queue.
    for (unsigned i = 0; i < 5; ++i) {
        const U32 at = list + 4 * i, after = i ? equipped[i - 1] : grid;
        inv.frames.back().push_back({at, *memory.Read(at), after});
        memory.Write(at, after);
    }
}
}
