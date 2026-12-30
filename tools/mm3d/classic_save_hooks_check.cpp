// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/classic_save_hooks.h"
#include <fstream>
#include <iostream>
#include <map>
#include <cstdlib>
using namespace MM3D::ClassicSaving;
void Check(bool ok,const char* what){if(!ok){std::cerr<<what<<'\n';std::exit(1);}}
struct Memory {
    std::map<U32,U32> words;
    std::optional<U32> Read(U32 p){auto i=words.find(p);return i==words.end()?std::nullopt:std::optional(i->second);}
    void Write(U32 p,U32 v){Check(words.contains(p),"invalid write");words[p]=v;}
};
struct Service {
    int begin=0,finish=0,load=0;bool allow=true,commit=true;
    bool Begin(unsigned,Kind){++begin;return allow;}
    bool Finish(unsigned,Kind){++finish;return commit;}
    unsigned copies=0,source=3,destination=3;
    void Copy(unsigned from,unsigned to){++copies;source=from;destination=to;}
    unsigned prefetches=0;
    int reward_saves = 0;
    void SaveRewards(const MM3D::RewardHistory&) { ++reward_saves; }
    MM3D::RewardHistory LoadRewards(unsigned) { return {}; }
    void PrefetchPictograph(U32 save){Check(save==0x7751d8,"preload active save only");++prefetches;}
    void Load(unsigned,std::span<const std::uint8_t>){++load;}
};
// Simulate the PopupWindow calls made from StateSotSave::Calc, including the
// return through the same hook with a clobbered r0 on every guest call.
void RewindChecks(const std::vector<unsigned char>& binary) {
    namespace P = MM3D::PopupWindow;
    using Page = RewindPopup::Page;
    constexpr U32 ctx = 0x20000000, layout = 0x21000000, resource = 0x22000000,
                  stack = 0x23000000, job = 0x24000000, formatter = 0x25000000;
    for (bool classic : {false, true}) for (int scenario = 0; scenario < 5; ++scenario) {
        // Success, write failure, checkpoint failure, No, and B from Yes.
        if ((classic && scenario >= 3) || (!classic && scenario == 2))
            continue;
        enabled = classic;
        Hook hook;
        Memory m;
        Service service;
        service.commit = scenario != 2;
        m.words = {{ctx+0x180,4},{ctx+0x188,0},{ctx+0x158,0},{ctx+0x13c,0xa01},
                   {layout,MM3D::NativeMenuRate::PopupVtable},{layout+4,resource},
                   {resource+0x18,resource+0x20},{layout+0x178,layout+0x300},
                   {layout+0x208,0},{P::LayoutManager+0xc4,formatter},{formatter,123},
                   {0x7887f0,0},{job+8,scenario==1?0x80000000u:0u}};
        for (unsigned i=0;i<12;++i)
            m.words[resource+0x20+(i&~3u)] |= U32("PopupWindow"[i]) << ((i%4)*8);
        for (unsigned i=4;i<=256;i+=4) m.words[stack-i]=0;
        struct Code {
            const std::vector<unsigned char>& bytes;
            Memory& mem;
            std::optional<U32> Read(U32 at) {
                if (auto value=mem.Read(at)) return value;
                const U32 i=at-0x100000;
                if (size_t(i)+4>bytes.size()) return {};
                return bytes[i]|U32(bytes[i+1])<<8|U32(bytes[i+2])<<16|U32(bytes[i+3])<<24;
            }
            void Write(U32 at,U32 word){mem.Write(at,word);}
        } guest{binary,m};
        Check(RewindPopup::Supported(guest),"popup code and mode signatures");
        hook.rewards.current[3]=2;
        unsigned chimes=0, ticks=0, releases=0, decisions=0, backs=0;
        std::vector<U32> modes;
        const auto frame = [&](U32 pressed) {
            std::array<U32,16> r{};
            r[0]=r[4]=ctx;
            r[13]=stack;
            m.words[ctx+0x34]=pressed;
            U32 delta=0;
            for (unsigned i=0;i<16;++i) {
                r[15]=Sites[0][0]+4;
                hook.Handle(guest,r,0,service,&delta);
                switch(r[15]) {
                case P::Find: r[0]=21; break;
                case P::Create: r[0]=layout; break;
                case P::SetMessage:
                    if (r[1]==P::EraseQuestion) {
                        auto local=r;
                        local[4]=local[5]=formatter;
                        local[9]=r[1];
                        local[13]-=80;
                        hook.popup.message.TextArgument(m,local);
                        Check(local[1]==r[13],"only the local formatter uses custom text");
                    } else Check(r[1]==0x5728,"file-select saving text");
                    r[0]=1;
                    break;
                case P::SetMode: modes.push_back(r[1]); break;
                case P::Open:
                    Check(r[2]==unsigned(modes.back()==10),"only the question plays the open cue");
                    [[fallthrough]];
                case P::ShowMode: m.words[layout+0x174]=0x400|modes.back(); break;
                case P::SetCursor: break;
                case P::Close: m.words[layout+0x174]=0; break;
                case P::Release: ++releases; break;
                case P::Tick: ++ticks; r[0]=0; break;
                case MM3D::MenuSound::PlayEffect:
                    Check(modes.back()!=11,"saving is silent");
                    Check(r[0]!=0x010007dd,"no notebook stamp on rewind");
                    chimes+=r[0]==guest.Read(0x5ffa2c); // native Complete mode
                    decisions+=r[0]==U32(MM3D::PauseQuit::Cue::Decide);
                    backs+=r[0]==U32(MM3D::PauseQuit::Cue::Back);
                    break;
                default:
                    Check(r[13]==stack,"popup restores stack");
                    return r[15];
                }
                Check(r[14]==Sites[0][0],"popup guest call returns to cycle hook");
            }
            Check(false,"popup callback loop");
            return 0u;
        };
        constexpr U32 wait=0x7d1a9c, dawn=0x7d1b40, writer=RewindPopup::UpdateSite+4;
        const auto checkDawn = [&] {
            const auto before=ticks;
            for (unsigned i=0;i<30;++i) {
                Check(frame(3)==wait && !hook.popup.layout && !hook.popup.visible &&
                      releases==1 && ticks==before,"one second of black without popup or writer");
            }
            Check(frame(0)==dawn && !hook.popup.owner && releases==1,"advance to dawn once");
        };
        const auto first=frame(1);
        if (!classic) {
            Check(first==wait && !hook.popup.yes && modes==std::vector<U32>{10},"default No");
            if (scenario!=3)
                Check(frame(16)==wait && m.words[layout+0x208]==1,"select Yes");
            if (scenario>=3) {
                Check(frame(scenario==3?1:2)==wait && backs==1 && !decisions &&
                      !chimes && m.words[ctx+0x180]==4,"cancel without writing or chiming");
                checkDawn();
                continue;
            }
            Check(frame(1)==writer,"Yes starts saving");
        } else Check(first==writer && modes==std::vector<U32>{11},"classic skips question");
        Check(decisions==unsigned(!classic) && !backs,"only Yes plays Decide");
        Check(modes.back()==11 && m.words[ctx+0x180]==7 && !chimes,"spinner before snapshot");
        std::array<U32,16> r{};
        r[0]=ctx+0x148;
        hook.Handle(m,r,2,service);
        m.words[ctx+0x180]=8;
        Check(frame(2)==writer && !chimes && modes.back()==11,"cannot dismiss during write");
        r[0]=job;
        hook.Handle(m,r,3,service);
        hook.Handle(m,r,4,service);
        m.words[ctx+0x180]=9;
        for (unsigned i=0;i<15;++i) Check(frame(0)==wait,"wait for acknowledgment");
        Check(hook.popup.page==(scenario==0?Page::Saved:Page::Error) &&
              modes.back()==12 && chimes==unsigned(scenario==0),"only verified saves chime once");
        Check(hook.rewards.previous[3]==2 && ticks>=15,"one rewind despite callback re-entry");
        Check(frame(1)==wait,"dismiss result");
        checkDawn();
    }
    enabled=false;
}

int main(int argc,char** argv) {
    Check(argc==2,"supply supported Restoration binary");
    std::ifstream f(argv[1],std::ios::binary);std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)),{});
    RewindChecks(b);
    Memory code;
    for(auto s:Signatures)for(U32 n=0;n<s[1];n+=4){const U32 off=s[0]+n-0x100000;Check(off+4<=b.size(),"binary size");code.words[s[0]+n]=U32(b[off])|U32(b[off+1])<<8|U32(b[off+2])<<16|U32(b[off+3])<<24;}
    Check(CodeMatches(code),"supported binary guard");
    for(unsigned i=0;i<Sites.size();++i){Check(code.Read(Sites[i][0])==Sites[i][1],"site word");Check(Instruction(Sites[i][0],Sites[i][1])==(0xef000000|(FirstSVC+i)),"translation");}
    // Once one site has been translated, the full guard must still recognize
    // the supported binary so the remaining save sites can be installed.
    code.words[Sites[0][0]]=Instruction(Sites[0][0],Sites[0][1]);
    Check(CodeMatches(code),"guard accepts an already translated site");
    code.words[Sites[0][0]]=Sites[0][1];
    for(auto& [at,w]:code.words){w^=1;Check(!CodeMatches(code),"guard rejects mutated code");w^=1;}
    constexpr U32 ctx=0x20000000,play=0x21000000,job=0x22000000;
    for (bool classic : {false,true}) for (bool prompt : {false,true}) for (bool rewind : {false,true}) {
        enabled = classic;
        restoration_save_prompt = prompt;
        Memory mem;
        Hook day;
        Service writes;
        day.rewards.current[3] = 2;
        mem.words = {{play+0x10c,0},{play+0x110,0},{0x7f65ac,rewind?0x55aa0101u:0x55aa0001u}};
        std::array<U32,16> regs{};
        regs[4] = play; regs[3] = play+0x10c; regs[1] = 0x15d82c; regs[15] = Sites[5][0]+4;
        day.Handle(mem,regs,5,writes);
        if (!classic && !prompt) {
            Check(regs[15]==0x3a8ef8 && regs[2]==0x390 && mem.words[play+0x10c]==0x15d82c &&
                  mem.words[play+0x110]==0x390, "normal MM3D dispatch goes directly to dawn");
            Check(day.rewards.previous[3]==(rewind?2:0) && mem.words[0x7f65ac]==0x55aa0001,
                  "only actual rewinds promote history, unrelated flags preserved");
        } else {
            Check(regs[1]==10 && regs[15]==0x3a8ef4 && !mem.words[play+0x10c],
                  "Restoration prompt and Classic autosave retain save state dispatch");
        }
        Check(!writes.begin && !writes.finish,"day timer cannot initiate a save directly");
    }
    restoration_save_prompt=true;
    Memory m;m.words={{ctx+0x13c,0xa02},{ctx+0x180,4},{ctx+0x188,123},{0x7887f0,1},
      {play+0x13c,0x402},{play+0x10c,123},{ctx+0x148,job},{ctx+0x158,0},{job+8,0}};
    std::array<U32,16> r{};Hook hook;Service service;
    {
        Hook ordinary;
        Service history;
        enabled = false;
        ordinary.rewards.slot = 1;
        ordinary.rewards.enemy_defeats = 0xffff;
        ordinary.rewards.current[5] = 2;
        r[0] = ctx;
        ordinary.Handle(m,r,0,history);
        Check(!ordinary.rewards.enemy_defeats && ordinary.rewards.previous[5] == 2 && ordinary.rewards.current[5] == 0 &&
              r[3] == 4 && m.words[ctx+0x180] == 4, "ordinary reset promotes flags without touching prompt");
        for (bool success : {false,true}) {
            r[0] = ctx + 0x148;
            ordinary.Handle(m,r,2,history);
            m.words[job+8] = success ? 0 : 0x80000001;
            r[0] = job;
            ordinary.Handle(m,r,3,history);
            ordinary.Handle(m,r,4,history);
            ordinary.Handle(m,r,4,history);
            Check(history.reward_saves == int(success) && !history.begin && !history.finish,
                  "ordinary chest history commits once on successful saves only");
        }
        r = {};
    }
    for(bool classic:{false,true})for(bool success:{false,true}) {
        enabled=classic;r[5]=job;m.words[job+8]=success?0:0x80000001;
        m.words[0x346d0c]=0x7751d8;
        for(U32 i=0;i<24;i+=4)m.words[0x77536c+i]=0x35343332u+0x01010101u*i;
        const auto count=service.prefetches;
        hook.Handle(m,r,8,service);hook.Handle(m,r,7,service);hook.Handle(m,r,7,service);
        Check(service.prefetches==count+unsigned(success),"preload once per successful file load in either saving mode");
        Check(((m.words[0x775370]>>8)&255)==(success?0x32:0x37),
              "repair the old All masks order only on a successful load");

    }
    m.words[job+8]=0;
    // Replay the native poll frame for Copy, another dialog, and a failed job.
    constexpr U32 sp=0x23004000;
    m.words[sp]=ctx;m.words[ctx]=0x63a550;m.words[ctx+0x5c0]=2;m.words[ctx+0x5c8]=1;
    const auto copy_call=0x5b7fc4u;
    const auto offset=copy_call-0x100000;
    m.words[copy_call]=U32(b.at(offset))|U32(b.at(offset+1))<<8|U32(b.at(offset+2))<<16|U32(b.at(offset+3))<<24;
    for (auto caller : {0x5b81dcu,copy_call+4}) for (auto result : {0x80000001u,0u}) {
        m.words[sp+12]=caller;m.words[job+8]=result;
        r[0]=job;r[13]=sp;hook.Handle(m,r,3,service);
        Check(r[0]==result,"poll preserves native result");
        Check(service.copies==unsigned(caller==copy_call+4 && result==0),"only a successful file copy clones checkpoints");
    }
    Check(service.source==2 && service.destination==1,"copy uses the selected slots");
    r={};
    m.words[0x577b74]=0x62e;
    for(bool classic:{false,true,false}) {
        enabled=classic;
        for(unsigned i=0;i<r.size();++i)r[i]=0x100000+i;
        auto expected=r;expected[1]=classic?0xc01:0x62e;
        const auto unchanged=m.words;
        hook.Handle(m,r,15,service);
        Check(r==expected&&m.words==unchanged,"activation prompt remap only when classic saving is enabled");
    }
    // An unmarked activation uses the normal prompt, even if strikes are now on.
    constexpr U32 owl=0x23000000;
    m.words[owl]=0x1b2;m.words[owl+0x1c]=0;
    for(bool classic:{false,true})for(bool sword:{false,true})for(bool feather:{false,true}) {
        enabled=classic;MM3D::OwlSword::enabled=sword;m.words[owl+0x1c]=feather?0x200:0;
        r={};r[4]=owl;r[5]=1;r[6]=play;r[15]=0x577acc;
        auto expected=r;
        expected[1]=classic?0xc01:0x62e;
        const auto unchanged=m.words;hook.Handle(m,r,15,service);
        Check(r==expected&&m.words==unchanged,"keep the native activation prompt");
    }
    // Live debugger found the normal conversation handler waiting forever
    // for state 2 with no textbox. Exercise completion then its real next query.
    constexpr U32 player=0x24000000;
    m.words[play+0x20dc]=player;m.words[player+0xe14]=0x22d06c;
    m.words[player+0x11dd0]=owl;m.words[owl+0x268]=MM3D::OwlSword::Idle;
    m.words[player+0x11db0]=0x20010040;m.words[player+0x92c]=7;
    for(bool classic:{false,true})for(bool sword:{false,true})for(bool feather:{false,true})
    for(bool strike:{false,true})for(unsigned variant=0;variant<5;++variant) {
        enabled=classic;MM3D::OwlSword::enabled=sword;m.words[owl+0x1c]=feather?0x200:0;
        m.words[owl+0x28c]=strike?0xabcdff01u:0xabcd0001u;
        m.words[owl+0x268]=MM3D::OwlSword::Opening;
        m.words[player+0x11dd0]=owl;
        r={};r[4]=owl;r[5]=1;r[6]=play;r[15]=0x577acc;
        auto activation=r;
        const bool quiet=strike&&!feather;
        if(quiet) {
            activation[0]=MM3D::OwlSword::Idle;activation[5]=0;activation[15]=0x577adc;
        } else activation[1]=classic?0xc01:0x62e;
        hook.Handle(m,r,15,service);
        Check(r==activation,"only a strike skips the immediate save prompt");
        m.words[owl+0x268]=variant==4?MM3D::OwlSword::Opening:MM3D::OwlSword::Idle;
        if(variant==1)m.words[player+0x11dd0]=owl+0x1000;
        r={};r[4]=player;r[6]=variant==2?play+0x1000:play;r[0]=variant==3?4:0;
        auto expected=r;expected[7]=player+0x10000;
        if(quiet&&variant==0)expected[0]=2;
        const auto unchanged=m.words;hook.Handle(m,r,16,service);
        Check(r==expected&&m.words==unchanged,"finish only the matching strike conversation");
        r[0]=0;hook.Handle(m,r,16,service);
        Check(r[0]==0,"subsequent A conversation is not overridden");
    }
    MM3D::OwlSword::enabled=false;
    r={};
    enabled=false;r[0]=ctx;auto before=m.words;hook.Handle(m,r,0,service);
    Check(m.words==before&&r[3]==4,"off leaves native state");
    enabled=true;hook.Handle(m,r,0,service);
    Check(m.words[ctx+0x180]==7&&m.words[ctx+0x188]==0,"skip cycle choice");
    r[0]=ctx+0x148;r[14]=0x16f6b4;hook.Handle(m,r,2,service);
    Check(service.begin==1&&hook.kind==Kind::Cycle,"classify cycle writer");
    r[0]=job;hook.Handle(m,r,3,service);hook.Handle(m,r,4,service);
    Check(service.finish==1&&hook.cycle_committed,"successful cycle commit");
    m.words[ctx+0x180]=9;r[4]=ctx;hook.Handle(m,r,1,service);
    Check(r[3]==9&&m.words[ctx+0x180]==9,"preserve native success message transition");
    constexpr U32 cycle_window=0x29000000;
    m.words[ctx+0x174]=cycle_window;m.words[cycle_window+8+0xd4]=15;
    for(unsigned lifecycle:{0x0a01u,0x0a02u}) for(unsigned status=7;status<=10;++status) {
        m.words[ctx+0x13c]=lifecycle;
        m.words[ctx+0x180]=status;
        auto draw_before=m.words;
        hook.BeginCycleDraw(m,cycle_window);
        Check(m.words[cycle_window+8+0xd4]==(status<10?14:15),"hide only saving window, show success");
        hook.EndCycleDraw(m);Check(m.words==draw_before,"restore draw flags exactly");
    }
    m.words[ctx+0x180]=8;
    for(unsigned lifecycle:{0x0a00u,0x0901u,0x0402u}) {
        m.words[ctx+0x13c]=lifecycle;auto before_other_state=m.words;
        hook.BeginCycleDraw(m,cycle_window);hook.EndCycleDraw(m);
        Check(m.words==before_other_state,"changing and unrelated states never hidden");
    }
    m.words[ctx+0x13c]=0x0a01;
    enabled=false;auto disabled_draw=m.words;
    hook.BeginCycleDraw(m,cycle_window);hook.EndCycleDraw(m);
    Check(m.words==disabled_draw,"disabled mode retains Restoration window");enabled=true;
    hook.BeginCycleDraw(m,play);hook.EndCycleDraw(m);
    Check(m.words==disabled_draw,"other layouts untouched");
    // Native error cleanup also returns done: never commit or quit for it.
    r[0]=play+0x3bec;r[14]=0x4bfc30;m.words[r[0]]=job;m.words[r[0]+0x10]=0;
    hook.Handle(m,r,2,service);m.words[job+8]=0x80000001;
    r[0]=job;hook.Handle(m,r,3,service);hook.Handle(m,r,4,service);
    Check(service.finish==1&&hook.quit==0,"native save error");
    // Native message fixture: final page, copied Yes/No text objects.
    constexpr U32 win=0x23000000,labels=0x24000000,objects=0x25000000,list=0x26000000;
    m.words[0x6b3724]=win;m.words[win+0x3f4]=0xc01;
    m.words[win+0x404]=4;m.words[win+0x408]=5;m.words[win+0x444]=play;
    for(unsigned page=0;page<4;++page) {
        m.words[win+0x404]=page;
        Check(!OwlPresentation::FinalWindow(m),"informational/warning pages are not confirmation");
    }
    m.words[win+0x404]=4;
    Check(OwlPresentation::FinalWindow(m)==win,"fifth page recognized as final confirmation");
    m.words[win+0x430]=0;m.words[win+0x3dc]=9;m.words[win+0x3b8]=0x01010001;
    m.words[win+0x318]=0;m.words[win+0x3c0]=0;
    m.words[0x6b3758]=list;m.words[0x6b375c]=2;
    m.words[list]=objects;m.words[list+4]=objects+0x20;
    m.words[objects]=m.words[objects+0x20]=0x63d4fc;
    m.words[objects+8]=labels;m.words[objects+12]=3;
    m.words[objects+0x28]=labels+4;m.words[objects+0x2c]=2;
    m.words[labels]=0x736559;m.words[labels+4]=0x6f4e;
    auto put_labels=[&](std::string_view yes,std::string_view no) {
        m.words[objects+12]=yes.size();m.words[objects+0x2c]=no.size();
        for(unsigned i=0;i<yes.size();++i)OwlPresentation::Byte(m,labels+i,static_cast<unsigned char>(yes[i]));
        for(unsigned i=0;i<no.size();++i)OwlPresentation::Byte(m,labels+4+i,static_cast<unsigned char>(no[i]));
    };
    struct Pair {std::string_view yes,no;std::u32string_view glyphs;unsigned yes_count;};
    for(const Pair pair:{Pair{"Yes","No",U"YesNo",3},Pair{"Oui","Non",U"OuiNon",3},
                         Pair{"Sí","No",U"SíNo",2},Pair{"Sì","No",U"SìNo",2},Pair{"Ja","Nein",U"JaNein",2}}) {
        put_labels(pair.yes,pair.no);
        const auto before=m.words;OwlPresentation localized;
        Check(localized.Confirm(m,play),"localized final choices accepted");
        Check(localized.choice_glyphs==pair.glyphs && localized.yes_glyphs==pair.yes_count,
              "accepted localized labels select the correct glyphs for drawing");
        localized.Reset(m);Check(m.words==before,"restore localized UTF-8 spans");
    }
    put_labels("Yes","Nein");
    Check(!hook.presentation.Confirm(m,play),"mismatched choices do not retain the prompt");
    put_labels("Ja","Nein");
    const auto yes_word=m.words[labels],no_word=m.words[labels+4];
    const U32 engine=win+0x368;
    m.words[engine+0x10]=0x3f800000;m.words[engine+0x1c]=1;m.words[win+0x3d8]=10;
    r[0]=engine;r[2]=1;hook.Handle(m,r,11,service);
    Check(OwlPresentation::Byte(m,engine+0x53)==0&&OwlPresentation::Byte(m,engine+0x58)==0,"choices no longer force instant reveal");
    hook.Handle(m,r,10,service);
    Check(m.words[engine+0x10]==std::bit_cast<U32>(.90f),"90 percent reveal");
    // No second update between the last glyph and the native close decision.
    r[4]=engine;hook.Handle(m,r,14,service);
    Check(r[0]==1&&OwlPresentation::Byte(m,engine+0x53)==1,
          "same-update end decision enters choices instead of closing");
    r[0]=play+0x3bec;hook.Handle(m,r,2,service);m.words[job+8]=0;
    Check(hook.presentation.window==win,"capture verified final prompt");
    r[0]=play;r[15]=Sites[12][0]+4;hook.Handle(m,r,12,service);
    Check(r[15]==Sites[12][0]+4&&m.words[labels+4]==no_word,"retain prompt without corrupting parsed source");
    Check(m.words[win+0x3dc]==9 && OwlPresentation::Byte(m,win+0x3b8)==5,
          "confirmation keeps completed page drawable, never inactive");
    constexpr U32 stack=0x28000000;
    m.words[stack]=0x12345678;m.words[stack+4]=0x1cd888;
    r[13]=stack;r[0]=engine;const auto page_before=m.words;
    hook.Handle(m,r,10,service);
    Check(r[13]==stack+8&&r[4]==0x12345678&&r[15]==0x1cd888&&m.words==page_before,
          "freeze updates with balanced native stack and no page changes");
    Check(exit_fade==ExitFade::Idle,"never fade before commit");
    r[4]=play+0x3bec;r[0]=job;hook.Handle(m,r,3,service);hook.Handle(m,r,4,service);
    r[5]=play;r[4]=0x27000000;
    while(hook.presentation.frames<14)hook.Handle(m,r,9,service);
    Check(exit_fade==ExitFade::Idle,"confirmation holds for first fourteen updates");
    hook.Handle(m,r,9,service);
    Check(m.words[play+0x13c]==0x402&&exit_fade==ExitFade::Out,"verified commit starts fade with prompt retained");
    Check(m.words[labels]==yes_word,"Yes source remains intact for rendering");
    hook.Handle(m,r,9,service);
    Check(m.words[play+0x13c]==0x402,"wait for renderer black acknowledgement");
    exit_fade=ExitFade::Black;hook.Handle(m,r,9,service);
    Check(m.words[play+0x13c]==0x300&&m.words[play+0x10c]==0&&exit_fade==ExitFade::In,"black returns to actual title");
    Check(m.words[labels]==yes_word&&m.words[labels+4]==no_word,"restore label bytes before leaving");
    exit_fade=ExitFade::Idle;
    // Host commit failure must not quit, and no checkpoint means ordinary owl save.
    m.words[play+0x13c]=0x402;service.commit=false;r[0]=play+0x3bec;
    hook.Handle(m,r,2,service);
    r[5]=play;
    while(hook.presentation.frames<15)hook.Handle(m,r,9,service);
    Check(exit_fade==ExitFade::Out&&m.words[play+0x13c]==0x402,
          "slow write fades at half second without exiting before verification");
    r[4]=play+0x3bec;r[0]=job;hook.Handle(m,r,3,service);hook.Handle(m,r,4,service);
    Check(exit_fade==ExitFade::Idle&&!hook.presentation.window,
          "failed commit cancels fade and returns normal presentation");
    Check(m.words[play+0x13c]==0x402,"commit failure stays in game");
    service.allow=false;r[0]=play+0x3bec;hook.Handle(m,r,2,service);Check(hook.kind==Kind::None,"unarmed remains native");
    r[0]=play;r[15]=Sites[12][0]+4;hook.Handle(m,r,12,service);
    Check(r[15]==0x1cee24,"unarmed save retains ordinary message call");
    m.words[win+0x430]=1;
    Check(!hook.presentation.Confirm(m,play),"No never starts confirmation");
    enabled=false;r[0]=engine;r[2]=1;hook.Handle(m,r,11,service);
    Check(OwlPresentation::Byte(m,engine+0x58)==1,"disabled choice instruction replay");
    std::cout<<"Classic native hook guards, disabled replay, cycle/owls and write failures passed.\n";
}
