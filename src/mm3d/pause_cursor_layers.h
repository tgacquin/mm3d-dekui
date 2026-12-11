// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/native_inventory.h"

namespace MM3D::PauseCursorLayers {
using namespace NativeInventory;

template<class M> void OrderEquippedFrames(M& m,NativeInventory::Hook& inv,U32 layout) {
    if(layout!=inv.panel || !inv.inventory_page || !inv.inventory_owner || (inv.pass!=3 && inv.pass!=5) ||
       m.Read(0x72f5c4)!=inv.inventory_owner || m.Read(inv.inventory_owner+0x9c).value_or(0)>>24!=1 ||
       !inv.CurrentPanel(m))return;
    const U32 all=VisiblePath(m,layout+8,{"all"});
    const U32 grid=VisiblePath(m,all,{LayoutNamed(m,layout,"MenuMask")?"mask_set_pos_g":"item_set_pos_g"});
    const U32 list=m.Read(all+0x14).value_or(0);
    if(!grid || m.Read(all+0x18).value_or(0)<5 || !Pointer(list,20) || m.Read(list+16)!=grid)return;
    constexpr const char* names[]{"set_frame3_g","set_frame2_g","set_frame1_g","set_frame0_g"};
    std::array<U32,4> equipped{};
    for(unsigned i=0;i<4;++i) {
        equipped[i]=m.Read(list+4*i).value_or(0);
        if(!Named(m,equipped[i],names[i]))return;
    }
    // Children paint last to first. Put the attached opening grid above its
    // four blue frames. The separate yellow cursor follows in the draw queue.
    for(unsigned i=0;i<5;++i) {
        const U32 at=list+4*i,after=i?equipped[i-1]:grid;
        inv.frames.back().push_back({at,*m.Read(at),after});
        m.Write(at,after);
    }
}
}
