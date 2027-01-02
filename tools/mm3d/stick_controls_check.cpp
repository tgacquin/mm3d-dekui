// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/stick_controls.h"
#include "mm3d/control_swap.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <unordered_map>
using namespace MM3D::StickControls;
struct Memory {
    std::unordered_map<U32,U32> words;
    std::optional<U32> Read(U32 at) const {
        const auto i=words.find(at);return i==words.end()?std::nullopt:std::optional<U32>(i->second);
    }
    void Write(U32 at,U32 value) {words.at(at)=value;}
};
struct Fixture {
    Memory m{{{Scratch,0xabcd0000},{State+8,0},{State+12,0},{State+16,0}}};
    Hook hook;
    std::array<U32,16> r{};
    void Equip(U32 slot, U32 item) {
        constexpr U32 first = 0x7751d8 + 0x152;
        auto& word = m.words[(first + slot) & ~3u];
        const U32 shift = 8 * ((first + slot) & 3);
        word = (word & ~(255u << shift)) | (item << shift);
    }
    void Pad(U32 held=0,U32 pressed=0,U32 released=0,U32 native=0) {
        r[2]=native;r[3]=held;r[4]=State;r[5]=Scratch;r[15]=PadPC+4;
        m.words[State+8]=held;m.words[State+12]=pressed;m.words[State+16]=released;
        hook.Pad(m,r);
        if (r[15]==PadPC+4 && (r[3]&ZR)) {
            // Restoration translates these chords before the FirePC load.
            for (unsigned edge=0;edge<2;++edge) {
                auto& bits=m.words[State+8+edge*4];
                for (auto [button,item]:std::array<std::pair<U32,U32>,2>{{{0x400,1},{0x800,2}}}) {
                    if(bits&button)m.words[Scratch]|=item<<(edge*8);
                    bits&=~button;
                }
            }
        }
        hook.Fire(m,r);
        assert(r[3]==(m.words[Scratch]&0xffff));
        assert((m.words[Scratch]&0xffff0000)==0xabcd0000);
    }
    Fixture() {Configure(false);shoulder_fire=false;host_buttons=0;host_pressed=0;}
    void Enable() {Configure(true);Pad();}
};
static void CheckDeadzones() {
    constexpr U32 reader=0x8000740;
    const auto pair=[](int x,int y) {
        return U32(std::uint16_t(x)) | (U32(std::uint16_t(y)) << 16);
    };
    Memory m;
    m.words[State+0xd8]=reader;
    // Captured circle and C-stick calibration. Left is radial, right per-axis.
    for (U32 offset : {8u,44u}) {
        m.words[reader+offset]=pair(offset==44 ? 46 : 40,36);
        m.words[reader+offset+4]=pair(40,145);
        m.words[reader+offset+8]=pair(145,145);
        m.words[reader+offset+12]=offset==44 ? 0 : 1;
    }
    assert(Instruction(DeadzonePC,DeadzoneWord)==(0xef000000|DeadzoneSVC));
    assert(Instruction(DeadzonePC,DeadzoneWord^1)==(DeadzoneWord^1));
    std::array<U32,16> regs{};
    regs[4]=State;
    regs[5]=reader;
    regs[15]=DeadzonePC+4;
    m.words[State]=pair(16,-16);
    m.words[State+4]=pair(-16,16);
    const auto original=m.words;
    assert(!controller_deadzones_only);
    ApplyDeadzones(m,regs);
    assert(regs[2]==State+6 && regs[15]==DeadzonePC+4 && m.words==original);

    controller_deadzones_only=true;
    ApplyDeadzones(m,regs);
    assert(regs[15]==AfterFilters);
    assert(m.words[State]==pair(11,-11) && m.words[State+4]==pair(-12,12));
    for (int sign : {1,-1}) {
        int previous=0;
        for (int i=0;i<=156;++i) {
            m.words[State]=pair(sign*i,0);
            m.words[State+4]=pair(0,sign*i);
            ApplyDeadzones(m,regs);
            const int x=sign*std::int16_t(m.words[State]);
            const int y=sign*std::int16_t(m.words[State+4]>>16);
            assert(x>=previous && x<=99 && y>=0 && y<=109);
            assert((x==0)==(i==0) && (y==0)==(i==0));
            previous=x;
        }
        assert(m.words[State]==pair(99*sign,0) && m.words[State+4]==pair(0,109*sign));
    }
    assert(LinearStick(m,reader+44,pair(109,109))==pair(70,70));
    // Missing calibration for just one stick must preserve both native calls.
    m.words=original;
    m.words.erase(reader+8+12);
    regs[15]=DeadzonePC+4;
    ApplyDeadzones(m,regs);
    assert(regs[15]==DeadzonePC+4 && m.words[State]==original.at(State) &&
           m.words[State+4]==original.at(State+4));
    controller_deadzones_only=false;
}
static void CheckFinAim() {
    namespace Aim = MM3D::ThirdPersonAim;
    constexpr U32 game=0x10000000, ui=game+0x20000, main=game+0x30000, player=game+0x40000;
    constexpr U32 B=2, L=0x200, R=0x100, action=player+0x11e20;
    assert(Instruction(FinHoldPC,FinHoldWord)==(0xef000000|FinHoldSVC));
    assert(Instruction(FinHoldPC,0)==0);
    assert(Instruction(FinCatchPC,FinCatchWord)==(0xef000000|FinCatchSVC));
    assert(Instruction(FinCatchPC,0)==0);
    assert(Instruction(FinTargetPC,FinTargetWord)==(0xef000000|FinTargetSVC));
    for (bool clicks : {false,true}) for (U32 button : {B,R}) {
        Fixture f;
        if (clicks) f.Enable();
        auto& w=f.m.words;
        w.insert({{0x72f5c0,ui},{ui+0x16c,game},{0x656b04,main},{0x72f5c4,main},{0x72f5c8,0},
                  {game+0x13c,0x402},{game+0x148,0x6c},{game+0xa78,0},{game+0x20dc,player},
                  {game+0x4a8,game},{game+0x4ac,player},{game+0x560,13},{player,0xff020000},
                  {player+0x1f8,0x08000401},{player+0x1fc,0x0208044d},{player+0xdfc,0},
                  {player+0x11db0,0x1100000},{action,Aim::RaiseFins}});
        for (auto [at,word] : FinCode) w[at]=word;
        auto nativeRelease=[&](U32 target) {
            f.Pad(B|target,B|target);
            f.Pad(target,0,B);
            assert(w[State+8]==target && !w[State+12] && w[State+16]==B && !f.hook.fins.player);
        };
        Aim::enabled=false;
        nativeRelease(L);
        Aim::enabled=true;
        w[action]=0;
        nativeRelease(L); // punch
        w[action]=Aim::HoldFins;
        w[player+0xdfc]=player+0x20000;
        nativeRelease(L); // lock-on
        w[player+0xdfc]=0;
        w[FinTargetPC]^=1;
        nativeRelease(L);
        w[FinTargetPC]^=1;
        shoulder_fire=button==R;
        if (clicks) {
            w[game+0x560]=4;
            w[player+0x11db0]=0x1028000;
        } else w[action]=Aim::RaiseFins;
        nativeRelease(0); // B alone, even if the camera still reports parallel aim
        f.Pad(B|L,B|L);
        f.Pad(B,0,L);
        f.Pad(0,0,B);
        assert(!w[State+8] && w[State+16]==B && !f.hook.fins.player);
        f.Pad(B|L,B|L);
        f.Pad(0,0,B|L);
        assert(!w[State+8] && w[State+16]==(B|L) && !f.hook.fins.player);
        std::array<U32,16> regs{};
        regs[4]=player;
        regs[2]=w[player+0x11db0];
        regs[8]=player+0x12000;
        w[regs[8]+0x9cc]=State;
        regs[15]=FinTargetPC+4;
        f.hook.fins.TargetInput(f.m,regs);
        assert(regs[0]==State && regs[15]==FinTargetPC+4);
        f.Pad(B|L,B|L);
        f.Pad(L,0,B);
        assert(w[State+8]==(B|L) && !w[State+12] && !w[State+16]);
        f.hook.fins.TargetInput(f.m,regs);
        if (clicks) assert(regs[0]==State && regs[15]==FinTargetPC+4);
        else assert(!regs[0] && regs[15]==0x204bd8);
        w[game+0x560]=4;
        w[player+0x11db0]=0x1028000;
        w[action]=Aim::HoldFins;
        for (int i=0;i<30;++i) {
            f.Pad(L);
            assert(w[State+8]==(B|L) && !w[State+12] && !w[State+16]);
        }
        f.Pad(L|button,button);
        assert(w[State+8]==L && !w[State+12] && w[State+16]==B);
        w[action]=Aim::ThrowFins;
        f.Pad(button,0,L);
        assert(!w[State+8] && !w[State+12] && w[State+16]==L && !f.hook.fins.player);
        w[action]=Aim::FinsInFlight;
        f.Pad(0,0,button);
        assert(!w[State+8] && !w[State+16] && !f.hook.fins.player);
        regs[15]=FinTargetPC+4;
        f.hook.fins.TargetInput(f.m,regs);
        assert(regs[0]==State && regs[15]==FinTargetPC+4);
        // Pressing L again after a release cannot rearm a committed shot.
        // Holding L through the catch allows repeated throws without a B tap.
        auto checkCatch = [&](U32 expected, U32 caller = CatchReadyCall+4) {
            regs[0]=0x68d59c;
            w[regs[0]+0x258]=0;
            regs[5]=game;
            regs[14]=caller;
            f.hook.fins.CatchInput(f.m,regs);
            assert(regs[0]==expected && !w[0x68d59c+0x258]);
        };
        w[action]=Aim::CatchFins;
        f.Pad(L,L);
        checkCatch(0);
        w[action]=Aim::HoldFins;
        f.Pad(B|L,B);
        f.Pad(L,0,B);
        auto throwFins = [&] {
            f.Pad(button|L,button);
            assert(w[State+8]==L && w[State+16]==B && !w[State+12]);
            w[action]=Aim::ThrowFins;
            f.Pad(button|L);
            w[action]=Aim::FinsInFlight;
            f.Pad(button|L);
            assert(w[State+8]==L && !w[State+16] && !w[State+12]);
            checkCatch(0);
        };
        for (int i=0;i<2;++i) {
            throwFins();
            w[action]=Aim::CatchFins;
            f.Pad(button|L);
            checkCatch(0,CatchReadyCall+8);
            checkCatch(1);
            checkCatch(0);
            w[action]=Aim::RaiseFins;
            f.Pad(button|L);
            assert(w[State+8]==(B|L) && !w[State+12] && !w[State+16]);
            w[action]=Aim::HoldFins;
            f.Pad(L,0,button);
            assert(w[State+8]==(B|L) && !w[State+12] && !w[State+16]);
        }
        // A physical release after a catch cancels instead of throwing.
        const auto lowerFins = [&] {
            assert(!w[State+8] && w[State+16]==L);
            regs[15]=FinTargetPC+4;
            f.hook.fins.TargetInput(f.m,regs);
            assert(regs[15]==FinTargetPC+4);
            regs[0]=42;
            regs[15]=FinHoldPC+4;
            f.hook.fins.HoldInput(regs);
            assert(!regs[0] && regs[15]==CancelFins && !f.hook.fins.player);
            regs[15]=FinHoldPC+4;
            f.hook.fins.HoldInput(regs);
            assert(regs[15]==FinHoldPC+4);
        };
        f.Pad(0,0,L);
        lowerFins();
        for (bool swapped : {false,true}) {
            MM3D::ControlSwap::Reader reader;
            reader.Map(0,false,swapped);
            const U32 physical=swapped ? ZL : L;
            const U32 target=reader.Map(physical,false,swapped);
            assert(target==L);
            w[action]=Aim::RaiseFins;
            f.Pad(B|target,B|target);
            f.Pad(target,0,B);
            f.Pad(0,0,reader.Map(physical,false,swapped));
            w[action]=Aim::HoldFins;
            lowerFins();
            // Pressing target after the native throw cannot reclaim it.
            nativeRelease(0);
            f.Pad(target,target);
            assert(w[State+8]==target && w[State+12]==target && !f.hook.fins.player);
            f.Pad(0,0,target);
            assert(!w[State+8] && w[State+16]==target && !f.hook.fins.player);
        }
        f.Pad(L,0,B);
        throwFins();
        f.Pad(0,0,L|button);
        assert(!f.hook.fins.player && w[State+16]==L);
        w[action]=Aim::CatchFins;
        f.Pad(L,L);
        checkCatch(0);
        w[action]=Aim::HoldFins;
        f.Pad(L,0,B);
        throwFins();
        w[player+0xdfc]=player+0x20000;
        w[action]=Aim::CatchFins;
        f.Pad(L,0,button);
        checkCatch(0);
        assert(!f.hook.fins.player);
        w[player+0xdfc]=0;
        w[action]=Aim::HoldFins;
        f.Pad(L,0,B);
        w[player+0xdfc]=player+0x20000;
        f.Pad(L);
        assert(w[State+8]==(B|L) && !w[State+12] && !w[State+16]);
        // The native lock pointer can persist until after this input sample.
        f.Pad(0,0,L);
        lowerFins();
        w[player+0xdfc]=0;
        w[action]=Aim::HoldFins;
        f.Pad(L,0,B);
        assert(f.hook.fins.player==player);
        w[0x72f5c8]=1;
        f.Pad();
        assert(!w[State+8] && !f.hook.fins.player);
    }
    Aim::enabled=false;
    shoulder_fire=false;
}
int main(int argc,char** argv) {
    CheckDeadzones();
    CheckFinAim();
    {
        namespace S=MM3D::ControlSwap;
        S::Reader hid,ir;
        const U32 chord=S::Start|S::L|S::ZR|1;
        assert(hid.Map(chord,false,false)==chord);
        assert(hid.Map(chord,true,true)==1 && ir.Map(chord,false,true)==(S::Start|1));
        hid.Map(0,true,true);ir.Map(0,false,true);
        assert(hid.Map(chord,true,true)==(S::Select|S::ZL|S::R|1));
        assert(ir.Map(chord,false,true)==(S::Start|S::ZL|S::R|1));
        assert(hid.Map(chord,false,true)==(S::ZL|S::R|1));
    }
    assert(Instruction(PadPC,PadWord)==(0xef000000|PadSVC));
    assert(Instruction(FirePC,FireWord)==(0xef000000|FireSVC));
    assert(Instruction(MapPC,MapWord)==(0xef000000|MapSVC));
    assert(Instruction(PadPC,PadWord^1)==(PadWord^1));
    {
        Fixture f;f.Pad(ZL|ZR, ZR,ZL,0x0909);
        assert(f.m.words[Scratch]==0xabcd0909&&f.r[15]==PadPC+4);
        assert(f.m.words[State+8]==(ZL|ZR)&&f.m.words[State+12]==ZR&&f.m.words[State+16]==ZL);
        f.hook.Map(f.m,f.r);assert(f.r[15]==0x7d06d4); // previous shortcut route
    }
    // Only the original layout interprets ZR+X/Y as item chords.
    for(bool stick:{false,true})for(bool fire:{false,true})for(U32 button:{0x400u,0x800u}) {
        Fixture f;if(stick)f.Enable();
        shoulder_fire=fire;
        f.Pad(ZR|button,ZR|button);
        const U32 item=stick || button==0x800 ? 2 : 1;
        assert((f.m.words[Scratch]&65535)==item*0x101);
        assert(f.m.words[State+8]==(stick?button:ZR));
        assert(f.m.words[State+12]==(stick?button:ZR));
    }
    for(const U32 trigger:{ZR,ZL}) {
        Fixture f;f.Enable();const U32 action=trigger==ZL?1:2;
        constexpr U32 Others=1|0x400|0x800|0xf0; // A, X, Y and D-pad survive
        f.Pad(trigger|Others,trigger|Others,0,0x0808);
        assert((f.m.words[Scratch]&0xffff)==(0x0808|action|(action<<8)));
        assert(f.m.words[State+8]==Others&&f.m.words[State+12]==Others&&f.r[15]==0x7cfbf0);
        f.Pad(trigger,0);assert((f.m.words[Scratch]&0xffff)==action);
        f.Pad(0,0,trigger);assert(f.m.words[Scratch]==0xabcd0000&&f.m.words[State+16]==0);
    }
    {
        Fixture f;f.Enable();Publish(Right);f.Pad();
        assert((f.m.words[Scratch]&0xffff)==0x0404&&f.m.words[State+8]==ZL&&f.m.words[State+12]==ZL);
        Publish(Right);f.Pad();assert((f.m.words[Scratch]&0xffff)==4&&f.m.words[State+12]==0);
        Publish(0);f.Pad();assert((f.m.words[Scratch]&0xffff)==0&&f.m.words[State+16]==ZL);
        // A complete short click between guest reads is delivered once.
        Publish(Right);Publish(0);f.Pad();assert((f.m.words[Scratch]&0xffff)==0x0404);
        f.Pad();assert((f.m.words[Scratch]&0xffff)==0&&f.m.words[State+16]==ZL);
        Configure(false);Publish(Right);f.Pad(ZL,ZL);
        assert(f.m.words[State+8]==ZL&&(f.m.words[Scratch]&0xffff)==0&&f.r[15]==PadPC+4);
    }
    {
        Fixture f;Publish(Left|Right);Configure(true);f.Pad(ZL|ZR,ZL|ZR);
        assert((f.m.words[Scratch]&0xffff)==0&&f.m.words[State+8]==0&&!f.hook.map_pending);
        f.Pad(ZL|ZR,0);assert((f.m.words[Scratch]&0xffff)==0);
        Publish(0);f.Pad();Publish(Right);f.Pad(ZR,ZR);
        assert((f.m.words[Scratch]&0xffff)==0x0606);
    }
    constexpr U32 Game=0x10000000,UI=0x10020000,Main=0x10030000;
    constexpr U32 Player=Game+0x40000, R=0x100, Cam=Game+0x408;
    for (bool clicks : {false, true}) {
        Fixture f;
        if (clicks) f.Enable();
        f.m.words.insert({{0x72f5c0,UI},{UI+0x16c,Game},{0x656b04,Main},
            {0x72f5c4,Main},{0x72f5c8,0},{Game+0x13c,0x0402},{Game+0xa78,0},
            {Game+0x20dc,Player},{Cam+0xa0,Game},{Cam+0xa4,Player},{Cam+0x158,12}});
        f.m.words[Player+0x1f8]=0x09020000; // bow on X
        for (U32 slot=1;slot<=4;++slot) f.Equip(slot,0xff);
        f.Pad(R,R);
        assert(f.m.words[State+8]==R && f.m.words[State+12]==R); // opt-in
        f.Pad();
        shoulder_fire=true;
        for (U32 slot=0; slot<5; ++slot) {
            constexpr U32 buttons[]{2,0x800,0x400,0,0}, touch[]{0,0,0,1,2};
            for (U32 item : {9u,10u,11u,12u,13u}) {
                f.Equip(slot,item==13 ? 0xf : item-8);
                f.m.words[Player+0x1f8]=(item<<24)|(slot<<16);
                f.Pad(R,R);
                assert(f.m.words[State+8]==buttons[slot] && f.m.words[State+12]==buttons[slot]);
                assert((f.m.words[Scratch]&65535)==touch[slot]*0x101);
                f.Pad(R);
                assert(f.m.words[State+8]==buttons[slot] && !f.m.words[State+12]);
                assert((f.m.words[Scratch]&65535)==touch[slot]);
                f.Pad(0,0,R);
                assert(!f.m.words[State+8] && f.m.words[State+16]==buttons[slot]);
                assert(!(f.m.words[Scratch]&65535));
            }
        }
        f.m.words[Cam+0x158]=6;
        f.Pad(R,R);
        assert(f.m.words[State+8]==1 && f.m.words[State+12]==1);
        assert(!(f.m.words[Scratch]&65535));
        f.Pad(R|1,1); // native shutter pressed while shoulder is already down
        assert(f.m.words[State+8]==1 && !f.m.words[State+12]);
        f.Pad(1,0,R);
        assert(f.m.words[State+8]==1 && !f.m.words[State+16]);
        f.Pad(0,0,1);
        f.Pad(R,R);
        f.m.words[0x72f5c4]=Main+4; // photo confirmation
        f.Pad(R,0);
        assert(!f.m.words[State+8] && !f.m.words[State+12] && !(f.m.words[Scratch]&65535));
        f.Pad(0,0,R);
        assert(!f.m.words[State+16]);
        f.Pad(R,R);
        assert(f.m.words[State+8]==R); // menu navigation
        f.m.words[0x72f5c4]=Main;
        f.m.words[Cam+0x158]=0;
        f.Pad(R,R);
        assert(f.m.words[State+8]==R); // shield outside aim
        const auto check_item = [&](bool fresh) {
            if (clicks) {
                assert((f.m.words[Scratch]&65535)==(fresh ? 0x202u : 2u));
            } else {
                assert(f.m.words[State+8]==ZR && f.m.words[State+12]==(fresh ? ZR : 0));
                assert(!(f.m.words[Scratch]&65535));
            }
        };
        f.Pad(ZR,ZR); check_item(true);
        f.Pad(ZR); check_item(false);
        f.Pad(0,0,ZR);
        f.m.words[Player+0x1f8]=0x09020000;
        f.Equip(2,1);
        f.m.words[Player+0x1fc]=1; // equipped bow between shots
        f.Pad(ZR,ZR); check_item(true); // ZR can select a different item between shots
        f.m.words[Cam+0x158]=12;
        f.Pad(ZR); check_item(false); // drawing an item keeps the initial shortcut held
        f.Pad(0,0,ZR);
        assert(!f.m.words[State+8] && !(f.m.words[Scratch]&65535));
        f.Pad(R,R); assert(f.m.words[State+12]==0x400 && !(f.m.words[Scratch]&65535));
        f.m.words[Cam+0x158]=0;
        f.Pad(R); assert(!(f.m.words[Scratch]&65535) && f.m.words[State+8]==0x400);
        f.Pad(0,0,R); assert(f.m.words[State+16]==0x400);
        f.Pad(ZR,ZR); check_item(true);
        f.Pad(0,0,ZR);
        for (U32 mode : {0u,31u,9u,10u,14u}) {
            f.m.words[Cam+0x158]=mode;
            for (bool has_actor : {false,true}) for (bool locked : {false,true}) {
                f.m.words[Player+0xdfc]=has_actor ? Player+0x20000 : 0;
                f.m.words[Player+0x11db0]=locked ? 0x8000 : 0;
                const auto action=has_actor && locked ? 0x400u : R;
                f.Pad(R,R);
                assert(f.m.words[State+12]==action && f.m.words[State+8]==action);
                f.Pad(0,0,R); assert(f.m.words[State+16]==action);
            }
        }
        f.m.words[Player+0xdfc]=0;
        f.m.words[Player+0x11db0]=0;
        f.m.words[Cam+0x158]=12;
        f.Pad(R,R); assert(f.m.words[State+12]==0x400);
        f.Pad(R,0); assert(f.m.words[State+8]==0x400 && !f.m.words[State+12]);
        f.Pad(0,0,R); assert(f.m.words[State+16]==0x400);
        if (clicks) {
            f.m.words[Cam+0x158]=0; // Equip a Hookshot assigned to ZR itself.
            f.m.words[Player+0x1f8]=0x0d040000;
            f.Pad(ZR,ZR); check_item(true);
            f.m.words[Cam+0x158]=12;
            f.Pad(ZR); check_item(false);
            f.Pad(0,0,ZR); assert(!(f.m.words[Scratch]&65535));
            f.Pad(ZR,ZR); check_item(true); // now fires through the same slot
            f.Pad(ZR); check_item(false);
            f.Pad(0,0,ZR); assert(!(f.m.words[Scratch]&65535));
        } else {
            f.m.words[Cam+0x158]=0;
            f.Pad(ZR|0x400,ZR|0x400);
            assert(f.m.words[State+12]==ZR && (f.m.words[Scratch]&65535)==0x101);
            f.Pad(0,0,ZR|0x400);
        }
        f.m.words[Cam+0x158]=3;
        f.Pad(); f.Pad(R,R); assert(f.m.words[State+12]==2);
        f.Pad(0,0,R); assert(f.m.words[State+16]==2);

        for (bool swapped : {false, true}) {
            MM3D::ControlSwap::Reader reader;
            reader.Map(0,false,swapped);
            const U32 physical_item = swapped ? R : ZR;
            const U32 physical_fire = swapped ? ZR : R;
            // Hold the firing button, then press Item II while still aiming.
            f.m.words[Cam+0x158]=12;
            // X drew the bow. The stored button can still name II, which now has a mask.
            f.Equip(1,0xff); f.Equip(2,1); f.Equip(3,0xff); f.Equip(4,0x40);
            f.m.words[Player+0x1f8]=0x09040000;
            const U32 fire=reader.Map(physical_fire,false,swapped);
            f.Pad(fire,fire); assert(f.m.words[State+12]==0x400);
            const U32 item=reader.Map(physical_item,false,swapped);
            f.Pad(fire|item,item);
            if (clicks) {
                assert(f.m.words[State+8]==0x400 && !f.m.words[State+12]);
                assert((f.m.words[Scratch]&65535)==0x202);
            } else {
                assert(f.m.words[State+8]==(ZR|0x400) && f.m.words[State+12]==ZR);
            }
            f.Pad(item,0,fire); check_item(false);
            assert(f.m.words[State+16]==0x400);
            f.Pad(0,0,item);
            f.m.words[Cam+0x158]=6;
            f.Pad(item,item); check_item(true);
            assert(!(f.m.words[State+12]&1)); // the item shoulder cannot take a photo
            f.Pad(0,0,item);
            f.Pad(fire,fire); assert(f.m.words[State+12]==1);
            f.Pad(0,0,fire);
            if (!clicks) {
                for (U32 button : {0x400u,0x800u}) {
                    f.m.words[Cam+0x158]=12;
                    f.Pad(fire,fire);
                    f.Pad(fire|item|button,item|button);
                    assert(f.m.words[State+8]==(ZR|0x400) && f.m.words[State+12]==ZR);
                    assert((f.m.words[Scratch]&65535)==(button==0x400?0x101:0x202));
                    f.Pad(0,0,fire|item|button);
                }
            }
        }
    }
    for(int bad=-1;bad<5;++bad) {
        Fixture f;f.Enable();
        f.m.words.insert({{0x72f5c0,UI},{UI+0x16c,Game},{0x656b04,Main},
            {0x72f5c4,Main},{0x72f5c8,0},{Game+0x13c,0x0402}});
        if(bad==0)f.m.words[0x72f5c4]=Main+4;
        if(bad==1)f.m.words[0x72f5c8]=Main+4;
        if(bad==2)f.m.words[Game+0x13c]=0x0602;
        if(bad==3)f.m.words[UI+0x16c]=Game+4;
        if(bad==4)f.m.words.erase(0x72f5c0);
        MM3D::HudAdjustments::hide_minimap=false;
        Publish(Left);f.Pad();assert(f.hook.map_pending);
        const auto before=f.m.words;f.r[4]=Game;f.hook.Map(f.m,f.r);
        assert(f.m.words==before&&!f.hook.map_pending);
        assert(MM3D::HudAdjustments::hide_minimap==(bad==-1));
        if(bad==-1)assert(f.r[0]==MM3D::MinimapShortcut::Sound&&f.r[14]==0x7d0708&&
                         f.r[15]==MM3D::MinimapShortcut::PlaySound);
        else assert(f.r[15]==0x7d0708);
        f.Pad();f.r[4]=Game;f.hook.Map(f.m,f.r);
        assert(f.r[15]==0x7d0708); // held click cannot repeat
        // A click which was never consumed in a menu expires next pad update.
        Publish(0);f.Pad();Publish(Left);f.Pad();assert(f.hook.map_pending);
        f.Pad();assert(!f.hook.map_pending);
    }
    if(argc==2) {
        std::ifstream file(argv[1],std::ios::binary);assert(file);Memory code;
        U32 word=0,at=0x100000;
        while(file.read(reinterpret_cast<char*>(&word),4)){code.words[at]=word;at+=4;}
        assert(CodeMatches(code,FinTargetPC) && CodeMatches(code,FinCatchPC) && CodeMatches(code,FinHoldPC));
        for (auto [pc,word] : FinCode) {
            code.words[pc]^=1;
            assert(!CodeMatches(code,FinCatchPC) && !CodeMatches(code,FinTargetPC));
            code.words[pc]=word;
        }
        assert(CodeMatches(code,DeadzonePC));
        for(U32 pc=DeadzonePC;pc<=AfterFilters;pc+=4) {
            code.words[pc]^=1;
            assert(!CodeMatches(code,DeadzonePC));
            code.words[pc]^=1;
        }
        assert(CodeMatches(code,PadPC)&&CodeMatches(code,MapPC));
        for(const auto range:std::array<std::array<U32,2>,3>{{{0x7cfba8,0x1dc},{0x878430,0x14},{0x7d1604,12}}})
            for(U32 off=0;off<range[1];off+=4) {
                code.words[range[0]+off]^=1;
                assert(!CodeMatches(code,PadPC)&&!CodeMatches(code,MapPC));
                code.words[range[0]+off]^=1;
            }
        code.words[MM3D::MinimapShortcut::PlaySound]^=1;assert(!CodeMatches(code,MapPC));
        // The new item mapping rejoins before all four native usability checks.
        assert(code.Read(0x7cfbf0)==0xe1d530b0u);
    }
    Configure(false);host_buttons=0;host_pressed=0;
    std::cout<<"Stick controls: native fallback, triggers, click edges, mode changes, minimap sound/context and code guards passed\n";
}
