#include <cassert>
#include <fstream>
#include <unordered_map>
#include "mm3d/menu_sound.h"
using namespace MM3D::MenuSound;
struct Memory {
    std::unordered_map<U32,U32> words;
    std::optional<U32> Read(U32 a){auto it=words.find(a);return it==words.end()?std::nullopt:std::optional<U32>(it->second);}
    void Write(U32 a,U32 v){words[a]=v;}
};
int main(int argc,char** argv){
    Memory m;constexpr U32 ctx=0x9000000,page=ctx+0x100,next=page+0x100;
    m.words[ctx+8]=page;m.words[ctx+12]=0;
    for(U32 v:{MM3D::MenuPageSwitch::ItemsVtable,MM3D::MenuPageSwitch::MasksVtable,
        MM3D::MenuPageSwitch::GearVtable,MM3D::MenuPageSwitch::MapVtable}) {
        m.words[page]=v;m.words[Request+4]=0x0100076c;m.words[Request]=0x12345601;
        const auto before=m.words;Store(m,ctx,Request,0);assert(m.words==before);
        m.words[ctx+12]=next;m.words[next]=MM3D::MenuPageSwitch::ItemsVtable;
        assert(AllowRepeat(m,ctx,Request));m.words[next]=0;assert(!AllowRepeat(m,ctx,Request));m.words[ctx+12]=0;
        for(U32 id:{0x0100076du,0x01000775u,0x01000791u,0u}){
            m.words[Request+4]=id;m.words[Request]=0x12345601;
            Store(m,ctx,Request,0);assert(m.words[Request]==0x12345600);
        }
    }
    m.words[Request+4]=0x0100076c;m.words[page]=0;
    assert(!AllowRepeat(m,ctx,Request));assert(!AllowRepeat(m,0,Request));
    assert(MM3D::MenuSound::Instruction(PC,Word)==0x9fffff98);assert(MM3D::MenuSound::Instruction(PC+4,Word)==Word);
    {
        namespace P=MM3D::MenuPageSwitch;
        constexpr U32 screen=0x72f5bc, play=0x9200000;
        CloseCue cue;
        std::array<U32,16> regs{};
        regs[4]=regs[5]=regs[7]=screen;
        m.Write(0x656b04,play);
        m.Write(screen+8,page);
        for(auto [vt,slot]:std::array<std::pair<U32,U32>,4>{{
            {P::ItemsVtable,0x656b10},{P::MasksVtable,0x656b18},
            {P::MapVtable,0x656b14},{P::GearVtable,0x656b0c}}}) {
            m.Write(page,vt);m.Write(slot,page);m.Write(page+0x78c,0);
            m.Write(screen+16,0x101);
            for(U32 destination:{0u,next}) {
                m.Write(screen+12,destination);
                auto before=regs;cue.AfterUpdate(m,regs);assert(regs==before);
            }
            m.Write(screen+12,play);
            m.Write(screen+16,0x100);
            auto before=regs;cue.AfterUpdate(m,regs);assert(regs==before);
            m.Write(screen+16,0x101);
            if(vt==P::MapVtable) {
                m.Write(page+0x78c,0x10000);cue.AfterUpdate(m,regs);assert(regs==before);
                m.Write(page+0x78c,0);
            }
            cue.AfterUpdate(m,regs);
            if(vt==P::GearVtable) {assert(regs==before);continue;}
            assert(regs[0]==CloseEffect && regs[14]==AfterPageUpdate+4 && regs[15]==PlayEffect);
            regs=before;cue.AfterUpdate(m,regs);assert(regs==before);
            assert(cue.AlreadyPlayed(m,screen));
            regs[0]=CloseEffect;cue.InventoryCall(m,regs);assert(regs[15]==InventoryCloseCall+4);
            m.Write(screen+8,play);m.Write(screen+12,0);
            cue.AfterUpdate(m,regs);assert(!cue.page);
            cue.InventoryCall(m,regs);assert(regs[15]==PlayEffect);
            m.Write(screen+8,page);
        }
    }
    {
        constexpr U32 stack=0x9000000;
        std::array<U32,16> regs{};
        regs[13]=stack;
        for(U32 effect:{CloseEffect,CloseEffect-1,0x01000775u,QuestClear})
            for(U32 caller:{AfterPageUpdate+4,0x5a5824u,0x597310u,0x123456u,RewindSaveCaller}) {
                regs[6]=effect;regs[3]=~0u;
                m.Write(stack+0x3c,caller);
                const auto before=m.words;
                StartOptionsForCue(m,regs);
                if(effect==CloseEffect && (caller==AfterPageUpdate+4 || caller==0x5a5824)) {
                    assert(regs[3]==stack && m.Read(stack)==1 && m.Read(stack+4)==1 && m.Read(stack+8)==12);
                } else if(effect==QuestClear && caller==RewindSaveCaller) {
                    assert(regs[3]==stack && m.Read(stack)==1 && m.Read(stack+4)==1 && m.Read(stack+8)==47);
                } else assert(!regs[3] && m.words==before);
                m.words=before;
            }
    }
    {
        constexpr U32 screen=0x72f5bc,stack=0x9001000;
        std::array<U32,16> regs{};
        regs[13]=stack;regs[6]=CloseEffect;
        m.Write(stack+0x3c,0x5ae03c);m.Write(0x656b08,page);m.Write(page,0x63a3bc);
        m.Write(screen+8,page);m.Write(0x656b04,next);m.Write(page+0x14,0);
        for(U32 dest:{0u,next+4,next}) {
            m.Write(screen+12,dest);StartOptionsForCue(m,regs);
            assert(regs[3]==(dest==next?stack:0u));
        }
        constexpr U32 voice=0x9240000;
        for(U32 playing:{0x010007d7u,0x01000775u,0x01000774u,0x0100078fu}) {
            for(U32 destination:{0u,next}) {
                regs[0]=voice;regs[2]=0;regs[15]=ActiveCloseVoice+4;
                m.Write(screen+12,destination);m.Write(voice+0xac,playing);
                ResolveCloseVoice(m,regs);
                if(destination==next && playing!=0x0100078fu)
                    assert(regs[2]==voice && regs[15]==0x19800c);
                else assert(regs[0]==playing && regs[15]==ActiveCloseVoice+4);
            }
        }
        for(U32 caller:{AfterPageUpdate+4,0x5a5824u,0x123456u}) {
            m.Write(stack+0x3c,caller);m.Write(voice+0xac,0x0100076c);
            regs[0]=voice;regs[15]=ActiveCloseVoice+4;
            ResolveCloseVoice(m,regs);
            assert(regs[15]==(caller==0x123456?ActiveCloseVoice+4:0x19800c));
        }
        assert(m.Read(stack+8)==12);
        m.Write(page+0x14,0x100);StartOptionsForCue(m,regs);assert(regs[3]==0);
        m.Write(page+0x14,0);regs[6]=CloseEffect+1;StartOptionsForCue(m,regs);assert(regs[3]==0);
    }
    {
        namespace P = MM3D::MenuPageSwitch;
        constexpr U32 stack = 0x9001000, voice = 0x9240000;
        Memory inventory;
        inventory.Write(0x72f5bc + 8, page);
        for (U32 vtable : {P::ItemsVtable, P::MasksVtable, P::MapVtable, P::GearVtable}) {
            inventory.Write(page, vtable);
            for (U32 playing : {0x01000774u, 0x010007e0u, 0x010007e1u, 0x010007d5u,
                                0x010007d6u, 0x0100078fu}) {
                inventory.Write(voice + 0xac, playing);
                for (U32 caller : {AfterPageUpdate + 4, 0x5a5824u, 0x123456u}) {
                    inventory.Write(stack + 0x3c, caller);
                    for (U32 request : {CloseEffect, CloseEffect - 1}) {
                        std::array<U32, 16> regs{};
                        regs[0] = voice;
                        regs[6] = request;
                        regs[13] = stack;
                        regs[15] = ActiveCloseVoice + 4;
                        auto expected = regs;
                        if ((vtable == P::ItemsVtable || vtable == P::MasksVtable) &&
                            playing != 0x0100078f && caller == AfterPageUpdate + 4 &&
                            request == CloseEffect) {
                            expected[2] = voice;
                            expected[15] = 0x19800c;
                        } else {
                            expected[0] = playing;
                        }
                        ResolveCloseVoice(inventory, regs);
                        assert(regs == expected);
                    }
                }
            }
        }
    }
    {
        constexpr U32 sp=0x9001000, options=sp+0x100;
        std::array<U32,16> regs{};
        regs[13]=sp; regs[0]=1;
        Memory launch;
        launch.words={{sp+0xac,QuestClear},{sp+0x80,47},{sp+0x84,1},{sp+0xe0,options},
                      {options+0x3c,RewindSaveCaller},{sp+0x18,0x1519},{sp+0x2c,0x3f}};
        for (auto [address,value]:launch.words) {
            auto other=launch;
            other.Write(address,value^1);
            const auto before=other.words;
            FilterSaveChime(other,regs);
            assert(other.words==before);
        }
        auto failed=launch;
        regs[0]=0;
        FilterSaveChime(failed,regs);
        assert(failed.words==launch.words);
        regs[0]=1;
        FilterSaveChime(launch,regs);
        failed.Write(sp+0x2c,0x1d);
        assert(launch.words==failed.words);
    }
    assert(argc==2);std::ifstream file(argv[1],std::ios::binary);assert(file);
    U32 word;for(U32 a=0x100000;file.read(reinterpret_cast<char*>(&word),4);a+=4)m.words[a]=word;
    assert(CloseCodeMatches(m));
    assert(SequenceCodeMatches(m));
    assert(MM3D::MenuSound::Instruction(SequenceReady,m.words.at(SequenceReady))==(0xef000000|SequenceSVC));
    m.words[0x5d2a00]^=1;assert(!SequenceCodeMatches(m));m.words[0x5d2a00]^=1;
    // The saved return addresses used for keyboard repeats depend on these frames.
    assert(m.Read(0x1391d0)==0xe92d4038 && m.Read(0x198230)==0xe12fff38);
    assert(m.Read(MM3D::NativeMenuRate::FileInputResume)==0xe5940020);
    assert(CloseVoiceCodeMatches(m));
    assert(MM3D::MenuSound::Instruction(ActiveCloseVoice,m.words.at(ActiveCloseVoice))==(0xef000000|CloseVoiceSVC));
    assert(ReturnPanelCodeMatches(m));
    assert(MM3D::MenuSound::Instruction(ReturnPanelOpen,m.words.at(ReturnPanelOpen))==0xe320f000);
    assert(MM3D::MenuSound::Instruction(0x5bf890,m.words.at(0x5bf890))==m.words.at(0x5bf890)); // closing cue
    m.words[0x5bf684]^=1;assert(!ReturnPanelCodeMatches(m));
    for(auto [pc,svc]:std::array<std::pair<U32,U32>,4>{{{AfterPageUpdate,UpdateSVC},{InventoryCloseCall,InventorySVC},
        {StartOptions,StartSVC},{HoldOptions,StartSVC}}}) {
        auto word=m.words.at(pc);
        assert(MM3D::MenuSound::Instruction(pc,word)==(0xef000000|svc));
        m.words[pc]^=1;assert(!CloseCodeMatches(m));m.words[pc]=word;
    }
    assert(MM3D::MenuSound::CodeMatches(m));m.words[PC]^=1;assert(!MM3D::MenuSound::CodeMatches(m));
}
