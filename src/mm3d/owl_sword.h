// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/owl_intro.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <utility>
namespace MM3D::OwlSword {
using U32=std::uint32_t;
inline std::atomic<bool> enabled{false};
constexpr U32 UpdatePC=0x4bfabc,UpdateWord=0xe1a04000,OfferPC=0x4bfcac,OfferWord=0xebfc0d5e;
constexpr U32 FirstSVC=0xfffe21,Idle=0x58d8d4,Activate=0x30e86c,Opening=0x577a8c;
constexpr U32 TriggerPC=0x7d3c4c,TriggerWord=0xe2803fa3,TriggerReturn=0x7d3cbc;
constexpr U32 TriggerSVC=0xfffe27; // 0xfffe23..26 belong to BomberApproach/OwlIntro.
constexpr U32 StatueId=0x1b2,FeatherFlag=0x200;
constexpr U32 SpawnPC=0x1f4c04,SpawnWord=0xe0805282,SpawnSVC=0xfffe28,SpawnNull=0x1f4e94;
inline U32 Instruction(U32 pc,U32 word) {
    if(pc==SpawnPC&&word==SpawnWord)return 0xef000000|SpawnSVC;
    if(pc==UpdatePC&&word==UpdateWord)return 0xef000000|FirstSVC;
    if(pc==OfferPC&&word==OfferWord)return 0xef000000|(FirstSVC+1);
    if(pc==TriggerPC&&word==TriggerWord)return 0xef000000|TriggerSVC;
    return word;
}
inline constexpr std::array<std::pair<U32,U32>,27> Guards{{
    {0x4bfab4,0xe92d4ff0},{UpdatePC,UpdateWord},{OfferPC,OfferWord},
    {0x30e9d0,Opening},{0x489574,Idle},{0x4bfdd0,Activate},{0x4bfdbc,0x7752d8},
    {0x4bfdc0,0x626c3c},{0x68cef0,0x01000202},
    // Guard both activation paths together; never install only half the fix.
    {0x7d3c10,0xe92d41f0},{TriggerPC,TriggerWord},{0x7d3c50,0xe1d330d1},
    {0x7d3c54,0xe1a04000},{0x7d3c58,0xe3530001},{0x7d3c5c,0xda000017},
    {0x7d3c60,0xe5d0123a},{0x7d3c74,0xe5c0328d},{0x7d3c78,0xe5c0123a},
    {0x7d3c7c,0xe3530001},{0x7d3c80,0x18bd81f0},{0x7d3ca8,0x05c53dce},
    {0x7d0f10,0xe5831dd0},{0x7d0f20,0x2209a8},
    {0x7d3cb0,0xebfff491},{0x7d3cb4,0xe3e03000},{0x7d3cb8,0xe5c4328d},{TriggerReturn,0xe8bd81f0}
}};
// The room loader and scripted spawns share this frame, params load and null return.
inline constexpr std::array<std::pair<U32,U32>,15> SpawnGuards{{
    {0x1f4bc8,0xe92d4fff},{0x1f4bcc,0xed2d0b04},{0x1f4bd0,0xed2d8b04},{0x1f4bd4,0xe24dd004},
    {0x1f4c00,0xe35100ff},{SpawnPC,SpawnWord},{0x1f4c08,0x2a0000a1},
    {0x1f4d60,0xe1cd06d0},{0x1f4d8c,0xe1c401bc},
    {SpawnNull,0xe3a00000},{SpawnNull+4,0xeafffff0},
    {0x1f4e60,0xe28dd004},{0x1f4e64,0xecbd8b04},{0x1f4e68,0xe28dd020},{0x1f4e6c,0xe8bd8ff0}
}};
template<class M> bool CodeMatches(M& m,U32 pc) {
    if(pc==SpawnPC) {
        for(auto [a,w]:SpawnGuards)if(m.Read(a)!=w)return false;
    } else {
        for(auto [a,w]:Guards)if(m.Read(a)!=w)return false;
    }
    return true;
}
template<class M,class R> void Spawn(M& m,R& r,bool classic_saving) {
    // Replay ADD r5,r0,r2,LSL #5 without disturbing the actor limit comparison.
    r[5]=r[0]+(r[2]<<5);
    if(!classic_saving||r[2]!=StatueId)return;
    // Entry SP+8 is now SP+0x60. Take the native failure path before allocation.
    const auto params=m.Read(r[13]+0x60);
    if(params&&(*params&FeatherFlag))r[15]=SpawnNull;
}
// Feather checkpoints share the owl actor but carry the 0x200 parameter bit.
// Keep this separate from sword activation: Classic Saving disables feathers
// independently of whether sword activation is enabled.
template<class M> bool FeatherBlocked(M& m,U32 actor,bool classic_saving) {
    if(!classic_saving || actor<0x100000 || actor>0x3ffffd70 || (actor&3))return false;
    const auto id=m.Read(actor),params=m.Read(actor+0x1c);
    return id && (*id&65535)==StatueId && params && (*params&FeatherFlag);
}
template<class M> std::optional<U32> OwlSlot(M& m,U32 actor) {
    if(actor<0x100000||actor>0x3ffffd70||(actor&3))return {};
    const auto id=m.Read(actor),params=m.Read(actor+0x1c);
    if(!id||(*id&65535)!=StatueId||!params||(*params&FeatherFlag)||(*params&15)>=10)return {};
    return *params&15;
}
// Activation belongs to the save. Once the wings open, only Talk can save.
template<class M> bool Locked(M& m,U32 actor) {
    if(!enabled)return false;
    const auto slot=OwlSlot(m,actor);
    if(!slot)return false;
    const auto save=m.Read(0x775324),bit=m.Read(0x626c3c+4*(*slot));
    return save&&bit&&*bit&&((*save&65535)&*bit)==0;
}
// Restoration writes -1 to activation_timer after starting Talk from a hit.
// Consume that marker once, even if the setting changed during the cutscene.
template<class M> bool QuietCompletion(M& m,U32 actor) {
    if(!OwlSlot(m,actor)||m.Read(actor+0x268)!=Opening)return false;
    const auto timer=m.Read(actor+0x28c);
    if(!timer||(*timer&0xff00)!=0xff00)return false;
    m.Write(actor+0x28c,*timer&~0xff00u);
    return true;
}
// Never replace a conversation that the player or another actor has already started.
template<class M> bool CanStrike(M& m,U32 actor) {
    if(!Locked(m,actor))return false;
    const auto flags=m.Read(actor+4),state=m.Read(actor+0x264),action=m.Read(actor+0x268);
    return flags && !(*flags&0x100) && state && !(*state&0xff0000ff) && action &&
           (*action==Idle||OwlIntro::AllowsSword(*action));
}

// Update validates the hit and starts the timer. Let Restoration handle only
// its countdown and pending-cutscene cleanup, then call native Talk once.
// Never let its unfiltered collision test start a second conversation.
template<class M,class R> void StrikeTrigger(M& m,R& r,bool classic_saving) {
    const U32 actor=r[0];
    r[15]=TriggerReturn;
    if(actor<0x100000||actor>0x3ffffd70||(actor&3))return;
    const auto timer=m.Read(actor+0x28c),element=m.Read(actor+0x238);
    if(!timer||!element)return;
    const auto ticks=(*timer>>8)&255;
    // R5 is the player. A conversation may have started since the hit.
    if(ticks>=2&&ticks<=5&&CanStrike(m,actor) && r[5]>=0x100000 && r[5]<=0x3ffee22c &&
       !(r[5]&3) && m.Read(r[5]+0xe14).value_or(0x22d06c)!=0x22d06c) {
        r[3]=actor+0x28c; // Replay ADD and continue to the native countdown.
        r[15]=TriggerPC+4;
        return;
    }
    const auto action=ticks==255?m.Read(actor+0x268).value_or(0):0;
    if(ticks && action!=Activate && action!=Opening)
        m.Write(actor+0x28c,*timer&~0xff00u);
    if((*element&0x20000u)||FeatherBlocked(m,actor,classic_saving))
        m.Write(actor+0x238,*element&~0x20000u);
}
template<class M> void Update(M& m,U32 actor) {
    if(!CanStrike(m,actor))return;
    const auto timer=m.Read(actor+0x28c),collision=m.Read(actor+0x21c);
    if(!timer||(*timer&0xff00)||!collision||!(*collision&0x200))return;
    const auto hit=m.Read(actor+0x248);
    if(!hit||*hit<0x100000||*hit>0x3fffffd8||(*hit&3))return;
    const auto attack=m.Read(*hit);
    if(attack&&(*attack&0x01000202)) {
        m.Write(actor+0x21c,*collision&~0x200u);
        m.Write(actor+0x28c,*timer|0x500u);
    }
}
} // namespace MM3D::OwlSword
