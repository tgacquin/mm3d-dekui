// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/hold_up_preview.h"

namespace MM3D::OcarinaPreview {
// Only armed by the isolated developer launcher. Replay the transition from
// the end of the Ocarina pickup (0x2311ac) once on reaching playable idle.
template <class Memory, class Registers>
bool Start(Memory& m, Registers& r) {
    using namespace HoldUpPreview;
    const U32 p = r[4], g = r[6];
    if (!m.Read16(r[0] + 60) || !Hook::Ready(m, p, g) || m.Read8(g + 0xc529))
        return false;
    constexpr U32 transition[]{
        0xe59f807c, 0xe3a02b07, 0xe2870903, 0xe59f9074, 0xe3a03014, 0xe18820b7, 0xe3a01003,
        0xe5c03529, 0xe5c01534, 0xe3e0c00d, 0xe289acfa, 0xe5c05535, 0xe1c9c9be, 0xe5ca1763,
    };
    constexpr U32 common = 0x7787d8;
    if (m.Read32OrNullopt(0x231230) != 0xc52e || m.Read32OrNullopt(0x231234) != common)
        return false;
    for (unsigned i = 0; i < std::size(transition); ++i)
        if (m.Read32OrNullopt(0x2311ac + i * 4) != transition[i])
            return false;
    m.Write16(g + 0xc52e, 0x1c00);
    m.Write8(g + 0xc534, 3);
    m.Write8(g + 0xc535, 0);
    m.Write16(common + 158, 0xfff2);
    m.Write8(common + 64000 + 0x763, 3);
    m.Write8(g + 0xc529, 20);
    r[0] = 0; // No pickup offer on the transition frame.
    return true;
}
} // namespace MM3D::OcarinaPreview
