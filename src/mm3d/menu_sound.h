// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/menu_page_switch.h"
#include "mm3d/native_menu_rate.h"
#include "mm3d/pause_quit.h"

namespace MM3D::MenuSound {
using namespace NativeInventory;
constexpr U32 PC=0x13921c,Word=0x95c40000,SVC=0xffff98,Request=0x6a0dcc;
// Native duplicate-effect callback: suppress requests while an identical voice
// is younger than the configured frame limit. Preserve its LS condition.
constexpr std::array<U32,24> Code{
    0xe92d4038,0xe1a04000,0xe1a01000,0xe1a0000d,0xeb010d84,0xe5940000,
    0xe59f403c,0xe3500000,0x159000ac,0xe5941004,0x03e00000,0xe1500001,
    0x1a000006,0xe59d0000,0xe3500000,0x1b017ea9,0xe5941008,0xe1500001,
    0x93a00000,Word,0xe1a0000d,0xeb010d66,0xe8bd8038,Request};
constexpr U32 AfterPageUpdate=0x104e54, InventoryCloseCall=0x5c2864;
constexpr U32 UpdateSVC=0xfffe84, InventorySVC=0xfffe85, CloseEffect=0x0100076d, PlayEffect=0x2006e4;
constexpr U32 StartOptions=0x19825c, HoldOptions=0x198080, StartSVC=0xfffe86;
constexpr U32 TextArgument=0x1b8cdc, TextSVC=0xfffe87;
constexpr U32 ActiveCloseVoice=0x198044, CloseVoiceSVC=0xffdf80;
constexpr U32 ReturnPanelOpen=0x5bf670;
template<class M> bool ReturnPanelCodeMatches(M& m) {
    // ReturnToStart loads its entrance animation, starts it, then plays the
    // ordinary menu-open sound once after setting up the eight item slots.
    return m.Read(0x5bec1c)==0xe28f1f9d && m.Read(0x5bf5d8)==0xe1c403d0 &&
        m.Read(0x5bf5dc)==0xebef4a89 && m.Read(ReturnPanelOpen-4)==0xe59f0010 &&
        m.Read(ReturnPanelOpen)==0xebf1041b && m.Read(0x5bf684)==0x0100076c;
}
inline U32 Instruction(U32 pc,U32 word) {
    if(pc==ActiveCloseVoice && word==0xe59000ac)return 0xef000000|CloseVoiceSVC;
    if(pc==ReturnPanelOpen && word==0xebf1041b)return 0xe320f000;
    if(pc==TextArgument && word==0xe1a01005)return 0xef000000|TextSVC;
    if((pc==StartOptions || pc==HoldOptions) && word==0xe3a03000)return 0xef000000|StartSVC;
    if(pc==AfterPageUpdate && word==0xe320f000)return 0xef000000|UpdateSVC;
    if(pc==InventoryCloseCall && word==0xebf0f79e)return 0xef000000|InventorySVC;
    return pc==PC&&word==Word?0x9f000000|SVC:word;
}
template<class M> bool CodeMatches(M& m) {
    for(unsigned i=0;i<Code.size();++i)if(m.Read(0x1391d0+4*i)!=Code[i])return false;
    return MenuPageSwitch::CodeMatches(m);
}
template<class M> bool CloseCodeMatches(M& m) {
    for(auto [pc,word]:std::array<std::pair<U32,U32>,21>{{
        {0x104e50,0xe12fff32},{AfterPageUpdate,0xe320f000},{0x104e58,0xeb00d095},
        {0x1390b4,0xe59f0000},{InventoryCloseCall,0xebf0f79e},{0x5c288c,CloseEffect},
        {0x597448,CloseEffect},{0x1b03bc,0x72f5bc},{PlayEffect,0xe92d4010},
        {0x5c2884,0x656b00},{0x5a5820,0x0bf16baf},{0x5a59b0,CloseEffect},
        {0x200734,0xeafe5e22},{0x197fc4,0xe92d4ff0},{0x197fd4,0xed2d8b04},
        {0x197fd8,0xe24dd00c},{StartOptions,0xe3a03000},{HoldOptions,0xe3a03000},
        {0x198258,0xe59d1004},{0x198268,0xebff8f94},{0x19808c,0xebffef6b}}})
        if(m.Read(pc)!=word)return false;
    return CodeMatches(m);
}
template<class M> bool NotebookExit(M& m) {
    constexpr U32 screen=0x72f5bc;
    const U32 book=m.Read(screen+8).value_or(0), next=m.Read(screen+12).value_or(0);
    return Pointer(book,0x18) && m.Read(0x656b08)==book && m.Read(book)==0x63a3bcu &&
           next && m.Read(0x656b04)==next && !(m.Read(book+0x14).value_or(~0u)&0xff00);
}
template<class M> bool CloseVoiceCodeMatches(M& m) {
    return m.Read(0x19802c)==0xe59f03b4 && m.Read(0x1983e8)==CloseEffect &&
           m.Read(0x198038)==0xe5950648 && m.Read(ActiveCloseVoice)==0xe59000ac &&
           m.Read(0x19804c)==0x0a000013 && m.Read(0x19800c)==0xe3a01000 &&
           m.Read(0x198010)==0xe1a00002 && m.Read(0x198014)==0xebffefd7 &&
           m.Read(0x198018)==0xea00000c;
}
template<class M> bool AssignmentSoundOnExit(M& m, U32 effect) {
    switch (effect) {
    case 0x01000774: // DECIDE after confirming a button assignment
    case 0x010007e0: // ICON_MOVE
    case 0x010007e1: // ICON_MOVE_SET
    case 0x010007d5: // TOUCH3 and TOUCH4 after updating the equipped slots
    case 0x010007d6:
        break;
    default:
        return false;
    }
    const auto page = m.Read(0x72f5bc + 8).value_or(0);
    const auto vtable = m.Read(page);
    return vtable == MenuPageSwitch::ItemsVtable || vtable == MenuPageSwitch::MasksVtable;
}
template<class M,class R> void ResolveCloseVoice(M& m,R& r) {
    const U32 voice=r[0], effect=m.Read(voice+0xac).value_or(0);
    const bool notebook_sound=effect==0x010007d7 || effect==0x01000775 || effect==0x01000774;
    // A bumper handoff plays WIN_OPEN. The inventory and Gear close paths
    // enter PlayEffect from these two sites only after accepting the exit.
    const auto caller=m.Read(r[13]+0x3c);
    const bool pause_switch=effect==0x0100076c && (caller==AfterPageUpdate+4 || caller==0x5a5824);
    if(r[6]==CloseEffect && (pause_switch ||
       (caller==AfterPageUpdate+4 && AssignmentSoundOnExit(m,effect)) ||
       (notebook_sound && NotebookExit(m)))) {
        r[2]=voice;
        r[15]=0x19800c; // native Stop(voice, 0), then continue starting the close cue
    } else {
        r[0]=effect; // displaced LDR r0,[r0,#0xac]
    }
}
// Both PlayEffect paths have already loaded the handle and finished using their
// three local stack words. StartSound consumes the flagged options synchronously.
template<class M,class R> void StartOptionsForCue(M& m,R& r) {
    r[3]=0; // displaced MOV r3,#0 (default start options)
    if(r[6]!=CloseEffect)return;
    const U32 sp=r[13];
    if(!Pointer(sp,0x40))return;
    const auto caller=m.Read(sp+0x3c);
    if(caller!=AfterPageUpdate+4 && caller!=0x5a5824) {
        // Event Notes and Schedule request gameplay and play this effect in the
        // same input handler. Some paths tail-call PlayEffect with the caller's LR.
        if(!NotebookExit(m))return;
    }
    // The original close sequence rests for twelve ticks on both tracks.
    // The native seek executes their setup before the first audible tick.
    m.Write(sp,1);   // enable start offset only
    m.Write(sp+4,1); // StartOffsetType::Tick
    m.Write(sp+8,12);
    r[3]=sp;
}
template<class M> bool MenuPage(M& m,U32 page) {
    auto v=m.Read(page);if(!v)return false;
    return *v==MenuPageSwitch::ItemsVtable||*v==MenuPageSwitch::MasksVtable||
        *v==MenuPageSwitch::GearVtable||*v==MenuPageSwitch::MapVtable;
}
struct CloseCue {
    U32 page=0,gameplay=0;
    template<class M> bool AlreadyPlayed(M& m,U32 ctx) const {
        return page && ctx==0x72f5bc && m.Read(ctx+8)==page && m.Read(ctx+12)==gameplay;
    }
    // At return from the page's Update the game has accepted the destination.
    // Nested Back actions and rejected input never create this transition.
    template<class M,class R> void AfterUpdate(M& m,R& r) {
        const U32 ctx=r[4];
        if(AlreadyPlayed(m,ctx))return;
        *this={};
        if(ctx!=0x72f5bc)return;
        const U32 next=m.Read(ctx+12).value_or(0);
        if (!next && MenuPage(m, m.Read(ctx+8).value_or(0))) {
            const auto cue = PauseQuit::prompt.TakeCue();
            if (cue != PauseQuit::Cue::Silent) {
                r[0] = static_cast<U32>(cue);
                r[14] = AfterPageUpdate+4;
                r[15] = PlayEffect;
            }
            return;
        }
        if(!next || m.Read(0x656b04)!=next || (m.Read(ctx+16).value_or(0)&0xffff)!=0x101)return;
        const U32 current=m.Read(ctx+8).value_or(0);
        if(!Pointer(current,0x794))return;
        const U32 vt=m.Read(current).value_or(0);
        using namespace MenuPageSwitch;
        if(!((vt==ItemsVtable && m.Read(0x656b10)==current) ||
             (vt==MasksVtable && m.Read(0x656b18)==current) ||
             (vt==MapVtable && m.Read(0x656b14)==current && Byte(m,current+0x78e)==0)))return;
        // Gear already calls PlayEffect in its B handler, before requesting play.
        page=current;gameplay=next;
        r[0]=CloseEffect;r[14]=AfterPageUpdate+4;r[15]=PlayEffect;
    }
    template<class M,class R> void InventoryCall(M& m,R& r) const {
        r[14]=InventoryCloseCall+4;
        r[15]=(r[0]==CloseEffect && AlreadyPlayed(m,r[5]))?r[14]:PlayEffect;
    }
};
template<class M> bool AllowRepeat(M& m,U32 ctx,U32 request,U32 sp=0) {
    if(request!=Request || m.Read(request+4)!=static_cast<U32>(NameKeyboard::Cue::PageSwitch))return false;
    // WIN_OPEN also plays outside the keyboard. Match both saved return addresses:
    // the duplicate callback pushes 0x10 bytes above PlayEffect's 0x40-byte frame.
    if(Pointer(sp,0x50) && m.Read(sp+0x0c)==0x198234 &&
       m.Read(sp+0x10+0x3c)==NativeMenuRate::FileInputResume)return true;
    if(!Pointer(ctx,0x14))return false;
    auto current=m.Read(ctx+8),next=m.Read(ctx+12);
    // Only handoffs within these menu pages, or their settled open state.
    return current&&MenuPage(m,*current)&&next&&(!*next||MenuPage(m,*next));
}
template<class M> void Store(M& m,U32 ctx,U32 address,U32 value,U32 sp=0) {
    if(AllowRepeat(m,ctx,address,sp))return;
    // Replay STRB, retaining the adjacent request fields.
    auto word=m.Read(address&~3u);if(!word)return;
    const unsigned shift=(address&3)*8;
    m.Write(address&~3u,(*word&~(255u<<shift))|((value&255)<<shift));
}
}
