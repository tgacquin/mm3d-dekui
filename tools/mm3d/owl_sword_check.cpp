// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/owl_sword.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <optional>
#include <unordered_map>
using namespace MM3D::OwlSword;
struct Memory {
    std::unordered_map<U32,U32> words;
    std::optional<U32> Read(U32 at){auto i=words.find(at);return i==words.end()?std::nullopt:std::optional<U32>(i->second);}
    void Write(U32 at,U32 w){words[at]=w;}
};
int main(int argc,char** argv) {
    Memory m;constexpr U32 owl=0x9000000,hit=0x9100000,player=0x9200000;
    for(auto [a,w]:Guards)m.words[a]=w;
    assert(CodeMatches(m,TriggerPC));
    for(auto [a,w]:Guards){m.words[a]^=1;assert(!CodeMatches(m,TriggerPC));m.words[a]=w;}
    for(auto [a,w]:SpawnGuards)m.words[a]=w;
    assert(CodeMatches(m,SpawnPC));
    for(auto [a,w]:SpawnGuards){m.words[a]^=1;assert(!CodeMatches(m,SpawnPC));m.words[a]=w;}
    assert(Instruction(AcceptedPC, AcceptedWord) == (0xef000000 | AcceptedSVC));
    assert(Instruction(AcceptedPC, AcceptedWord ^ 1) == (AcceptedWord ^ 1));
    assert(Instruction(SpawnPC,SpawnWord)==(0xef000000|SpawnSVC));
    assert(Instruction(SpawnPC,SpawnWord^1)==(SpawnWord^1));
    // Swamp owls and feathers before/after purification, plus other checkpoints.
    for(bool classic:{false,true})for(bool sword:{false,true})
    for(U32 id:{0x1b2u,0x7bu})for(U32 params:{0x17u,0x37u,0x1d0u,0x220u,0x240u,0x390u,0xffffu}) {
        enabled=sword;
        std::array<U32,16> r{};
        r[0]=0x650000;r[2]=id;r[13]=0x9300000;r[15]=SpawnPC+4;
        auto expected=r;
        expected[5]=r[0]+32*id;
        Spawn(m,r,classic);
        assert(r==expected); // Missing params must leave the spawn intact.
        m.words[r[13]+0x60]=params;
        if(classic&&id==0x1b2&&(params&0x200))expected[15]=SpawnNull;
        Spawn(m,r,classic);
        assert(r==expected);
        m.words.erase(r[13]+0x60);
    }
    assert(Instruction(TriggerPC,TriggerWord)==(0xef000000|TriggerSVC));
    assert(Instruction(TriggerPC,TriggerWord^1)==(TriggerWord^1));
    assert(Instruction(TriggerPC+4,TriggerWord)==TriggerWord);
    m.words[owl]=0x701b2;m.words[owl+4]=9;m.words[owl+0x1c]=0;
    m.words[0x775324]=0;m.words[0x626c3c]=1;m.words[owl+0x268]=Idle;
    m.words[owl+0x264]=0;m.words[owl+0x21c]=0x20d;m.words[owl+0x248]=hit;
    m.words[owl+0x28c]=0xabcd0001;m.words[owl+0x238]=0xa5021234;
    m.words[player+0xe14]=0x1fcb34;
    m.words[owl + TextWord] = 0xabcd;
    const auto initial=m.words;
    for(U32 weapon:{2u,8u,32u,128u,256u,512u,0x1000000u}) {
        m.words=initial;m.words[hit]=weapon;enabled=false;
        auto before=m.words;Update(m,owl);assert(m.words==before&&!Locked(m,owl));
        enabled=true;assert(Locked(m,owl));Update(m,owl);
        assert(m.words[owl+0x268]==Idle);
        assert((m.words[owl+0x28c]&0xff00)==((weapon&0x1000202)?0x500:0));
        assert(m.words[owl+4]==9);assert(m.words[0x775324]==0);
    }
    // Only an inactive owl can require a strike. Other owl flags must not
    // affect the offer. Quills have their own Classic Saving rule.
    for(U32 slot=0;slot<10;++slot)for(bool feather:{false,true}) {
        m.words=initial;
        m.words[owl+0x1c]=slot|(feather?FeatherFlag:0);
        m.words[0x626c3c+4*slot]=1u<<slot;
        for(bool active:{false,true}) {
            m.words[0x775324]=0xabcd03ffu ^ (active?0:(1u<<slot));
            const auto before=m.words;
            for(bool on:{false,true,false}) {
                enabled=on;
                assert(Locked(m,owl)==(on&&!feather&&!active));
                assert(CanStrike(m,owl)==(on&&!feather&&!active));
                for (bool classic : {false, true}) {
                    auto offer = m;
                    const bool inscription = on && !feather && !active;
                    assert(PrepareOffer(offer, owl, classic) == !(feather && classic));
                    assert(offer.words[owl + TextWord] == (inscription ? 0x0c00abcdu : 0xabcdu));
                    assert(AcceptedDestination(offer, owl) == (inscription ? FinishOffer : 0));
                }
                assert(m.words==before);
            }
        }
    }
    // A closed owl can be examined, but a pending hit owns the next Talk.
    m.words = initial;
    enabled = true;
    for (auto action : {Idle, MM3D::OwlIntro::Intro}) {
        MM3D::OwlIntro::disabled = true;
        m.words[owl + 0x268] = action;
        for (U32 ticks : {0u, 2u, 5u, 255u}) {
            m.words[owl + 0x28c] = ticks << 8;
            m.words[owl + TextWord] = 0xabcd;
            assert(PrepareOffer(m, owl, false) == (ticks == 0));
            assert(AcceptedDestination(m, owl) ==
                   (ticks == 0 ? FinishOffer : ticks == 255 ? 0 : ShowInscription));
        }
        m.words[owl + 4] |= 0x100;
        std::array<U32,16> r{};
        r[0] = owl;
        StrikeTrigger(m, r, false);
        assert(!AcceptedDestination(m, owl) && (m.words[owl + 0x28c] & 0xff00) == 0xff00);
        m.words[owl + 4] &= ~0x100;
    }
    MM3D::OwlIntro::disabled = false;
    m.words = initial;
    assert(AcceptedDestination(m, owl) == ShowInscription);
    assert(PrepareOffer(m, owl, false) && PrepareOffer(m, owl, false));
    enabled = false;
    assert(AcceptedDestination(m, owl) == FinishOffer);
    enabled = true;
    m.words[hit] = 2;
    Update(m, owl);
    assert(m.words[owl + TextWord] == 0xabcd && !PrepareOffer(m, owl, false));
    m.words = initial;
    m.words[owl + TextWord] = 0x0c01abcd;
    assert(!PrepareOffer(m, owl, false) && m.words[owl + TextWord] == 0x0c01abcd);
    m.words.erase(owl + TextWord);
    assert(!PrepareOffer(m, owl, false));
    // Both supported weapons preserve accepted conversations for native Update.
    for(U32 weapon:{2u,512u,0x1000000u}) {
        m.words=initial;m.words[hit]=weapon;m.words[owl+4]|=0x100;
        const auto before=m.words;Update(m,owl);assert(m.words==before);
    }
    // Only a valid armed owl may continue to the guarded native Talk path.
    for(bool classic:{false,true})for(bool on:{false,true})
    for(bool active:{false,true})for(bool feather:{false,true})
    for(U32 timer:{0u,1u,2u,5u,255u}) {
        m.words=initial;enabled=on;m.words[0x775324]=active?1:0;
        m.words[owl+0x1c]=feather?0x200:0;
        m.words[owl+0x28c]=0xabcd0001|(timer<<8);
        std::array<U32,16> r{};
        for(unsigned i=0;i<r.size();++i)r[i]=0x9100000+4*i;
        r[0]=owl;r[5]=player;r[15]=TriggerPC+4;
        auto expected_regs=r;auto expected_memory=m.words;
        if(active||feather||!on||timer<2||timer>5) {
            expected_regs[15]=TriggerReturn;
            expected_memory[owl+0x28c]&=~0xff00u;
            expected_memory[owl+0x238]&=~0x20000u;
        } else expected_regs[3]=owl+0x28c;
        StrikeTrigger(m,r,classic);
        assert(r==expected_regs&&m.words==expected_memory);
    }
    // A newly started conversation must keep its original target.
    for(bool readable:{false,true}) {
        m.words=initial;enabled=true;m.words[owl+0x28c]|=0x200;
        m.words[player+0x11dd0]=0x9300000;
        if(readable)m.words[player+0xe14]=0x22d06c;
        else m.words.erase(player+0xe14);
        std::array<U32,16> r{};r[0]=owl;r[5]=player;
        StrikeTrigger(m,r,false);
        assert(r[15]==TriggerReturn && !(m.words[owl+0x28c]&0xff00));
        assert(m.words[player+0x11dd0]==0x9300000);
    }
    // A broken stick must not be dereferenced once the hit is accepted.
    for(bool active:{false,true})for(bool skip_intro:{false,true})for(U32 weapon:{2u,512u,0x1000000u}) {
        enabled=true;MM3D::OwlIntro::disabled=skip_intro;
        m.words=initial;m.words[hit]=weapon;m.words[0x775324]=active;
        m.words[owl+0x268]=skip_intro?MM3D::OwlIntro::Intro:Idle;
        std::array<U32,16> r{};r[0]=owl;r[5]=player;
        StrikeTrigger(m,r,false);assert(r[15]==TriggerReturn);
        Update(m,owl);
        if(active) {
            assert(m.words[owl+0x28c]==0xabcd0001&&!Locked(m,owl));
            continue;
        }
        assert(m.words[owl+0x28c]==0xabcd0501);
        assert(m.words[owl+0x21c]==0xd&&m.words[owl+4]==9);
        m.words.erase(hit);
        for(unsigned timer=5;timer>=2;--timer) {
            m.words[owl+0x21c]|=0x200;
            StrikeTrigger(m,r,false);
            assert(r[15]==TriggerPC+4 && r[3]==owl+0x28c);
            Update(m,owl);
            assert(((m.words[owl+0x28c]>>8)&255)==timer);
            m.words[owl+0x28c]-=0x100;
        }
        m.words[owl+4]|=0x100;
        StrikeTrigger(m,r,false);assert(r[15]==TriggerReturn);
        assert(m.words[owl+0x28c]==0xabcd0001 && m.words[owl+4]==0x109);
    }
    MM3D::OwlIntro::disabled=false;
    // The native countdown marks its Talk with -1. Keep it until the wings
    // finish opening, even if the player toggles the option in the meantime.
    for(bool on:{false,true}) {
        m.words=initial;enabled=on;m.words[owl+0x28c]=0xabcdff01;
        std::array<U32,16> r{};r[0]=owl;r[5]=player;
        for(U32 action:{Activate,Opening}) {
            m.words[owl+0x268]=action;
            StrikeTrigger(m,r,false);
            assert(r[15]==TriggerReturn&&m.words[owl+0x28c]==0xabcdff01);
        }
        m.words[0x775324]=1;
        assert(QuietCompletion(m,owl)&&m.words[owl+0x28c]==0xabcd0001);
        assert(!QuietCompletion(m,owl));
        enabled=true;m.words[owl+0x268]=Idle;m.words[hit]=2;
        Update(m,owl);assert(!Locked(m,owl)&&m.words[owl+0x28c]==0xabcd0001);
    }
    // Bad/missing hit data and a statue already talking or saving are ignored.
    for(unsigned scenario=0;scenario<7;++scenario) {
        m.words=initial;m.words[hit]=2;enabled=true;
        if(scenario==0)m.words[owl+0x248]=0;
        if(scenario==1)m.words[owl+0x248]=hit+1;
        if(scenario==2)m.words[owl+0x248]=0xfffffffc;
        if(scenario==3)m.words.erase(hit);
        if(scenario==4)m.words[owl+0x264]=1;
        if(scenario==5)m.words[owl+0x264]=0x01000000;
        if(scenario==6)m.words[owl+0x268]=0x577a8c; // Wings already opening.
        const auto before=m.words;Update(m,owl);assert(m.words==before);
    }
    for(int mode=1;mode<4;++mode) {
        m.words=initial;m.words[hit]=512;enabled=true;
        if(mode==1)m.words[owl+0x1c]=0x200; // Feather statue.
        if(mode==2)m.words[owl]=0x123; // Other actor.
        if(mode==3)m.words[owl+0x1c]=15; // Invalid index.
        const auto before=m.words;assert(!Locked(m,owl));Update(m,owl);assert(m.words==before);
    }
    m.words=initial;m.words[hit]=512;m.words[owl+0x21c]=0x0d;Update(m,owl);
    assert(m.words[owl+0x268]==Idle); // Swinging nearby without a collision is insufficient.
    // Feather checkpoints use the same pre-actor hit timer for every weapon.
    // Repeated hits and toggling Classic Saving during a countdown must leave
    // no delayed Talk, A offer, direct activation or write to the save bits.
    for(bool sword:{false,true})for(unsigned bit=0;bit<32;++bit) {
        m.words=initial;enabled=sword;m.words[owl+0x1c]=0x203;
        m.words[hit]=1u<<bit;m.words[0x626c3c+3*4]=8;
        std::array<U32,16> r{};r[0]=owl;r[5]=player;
        for(unsigned tick=0;tick<8;++tick) {
            m.words[owl+0x238]|=0x20000;
            StrikeTrigger(m,r,true);
            assert(r[15]==TriggerReturn && !(m.words[owl+0x28c]&0xff00));
            assert(!(m.words[owl+0x238]&0x20000));
            Update(m,owl);
            assert(m.words[owl+0x268]==Idle && m.words[0x775324]==0);
            assert(m.words[owl+4]==9 && FeatherBlocked(m,owl,true));
        }
        assert(!FeatherBlocked(m,owl,false));
        r[15]=TriggerPC+4;
        StrikeTrigger(m,r,false);
        assert(r[15]==TriggerReturn);
    }
    m.words=initial;m.words[owl+0x1c]=0x200;m.words[owl]=0x123;
    assert(!FeatherBlocked(m,owl,true));
    m.words[owl]=0x1b2;m.words.erase(owl+0x1c);
    assert(!FeatherBlocked(m,owl,true));
    assert(!FeatherBlocked(m,owl+1,true));
    for(int i=1;i<argc;++i) {
        std::ifstream f(argv[i],std::ios::binary);assert(f);
        auto check=[&](const auto& guards) {
            for(auto [a,w]:guards) {
                U32 v=0;f.seekg(a-0x100000);f.read(reinterpret_cast<char*>(&v),4);
                assert(f&&v==w);
            }
        };
        check(Guards);
        check(SpawnGuards);
    }
    std::cout<<"Owl sword/stick activation, delayed-Talk suppression, accepted conversations, classic feather spawn and interaction lockout, disabled replay and signatures passed.\n";
}
