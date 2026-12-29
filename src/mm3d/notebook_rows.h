// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/native_inventory.h"
#include "mm3d/notebook_scrollbar.h"
#include "mm3d/notebook_scroll.h"
#include <chrono>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
namespace MM3D::NotebookRows {
using namespace NativeInventory;
inline std::atomic<bool> enabled{true};
inline std::atomic<bool> show_tenth_row{false};
inline std::atomic<bool> immediate_event_exit{false};
constexpr float ExitLeadFrames=2.f;
constexpr U32 EnterPC=0x5ab324,ExitPC=0x5ab850,FirstSVC=0xffffd9;
constexpr U32 SyncPC=0x5b36f4,SyncSVC=0xffffdb;
constexpr U32 BindEndPC=ExitPC-4, MarkPC=0x5ab5ac;
constexpr U32 BindEndSVC=0xffed01, MarkSVC=0xffed02;
constexpr U32 RefreshPagePC=0x5ad020,RefreshPageSVC=0xffed03;
constexpr U32 CloseStartPC=0x5aae20,CloseStartWord=0xeeb00a48,CloseStartSVC=0xffed04;
template<class M> U32 CloseStartFrame(M& m,U32 clip,U32 original) {
    if(immediate_event_exit && original==0 && Pointer(clip,0x18) &&
       DialogueScale::Name(m,m.Read(clip+8).value_or(0),"out_up_questlist_anim"))
        return std::bit_cast<U32>(ExitLeadFrames);
    return original;
}
inline U32 Instruction(U32 pc,U32 word) {
    if(pc==CloseStartPC && word==CloseStartWord)return 0xef000000|CloseStartSVC;
    if(pc==RefreshPagePC && word==0xe3a000ff)return 0xef000000|RefreshPageSVC;
    if(pc==BindEndPC&&word==0xe28dd044)return 0xef000000|BindEndSVC;
    if(pc==MarkPC&&word==0xeb00267a)return 0xef000000|MarkSVC;
    if(pc==EnterPC&&word==0xe1a04000)return 0xef000000|FirstSVC;
    if(pc==ExitPC&&word==0xe1a00004)return 0xef000000|(FirstSVC+1);
    if(pc==SyncPC&&word==0xe1a04000)return 0xef000000|SyncSVC;
    return word;
}
template<class M> bool CodeMatches(M& m,U32 pc=0) {
    if(pc==CloseStartPC)
        return m.Read(pc-8)==0xebeefc0cu && m.Read(pc-4)==0xe5943074u &&
            m.Read(pc)==CloseStartWord && m.Read(pc+4)==0xe1a01000u && m.Read(pc+16)==0xebef9c74u;
    return m.Read(RefreshPagePC-4)==0xebfffc45 && m.Read(RefreshPagePC)==0xe3a000ff &&
        m.Read(RefreshPagePC+4)==0xe1c407b0 && m.Read(RefreshPagePC+8)==0xe28dd00c &&
        m.Read(0x5aa838)==0xeb0002b7 && m.Read(0x161ae8)==0xe92d4030 &&
        m.Read(0x5b11ec)==0xeb00093f && m.Read(0x5b1198)==0xe3855026 &&
        m.Read(0x5b111c)==0xe5c41255 && m.Read(0x5b116c)==0xe5c42255 &&
        m.Read(0x5ab144)==0xe3100a01 && m.Read(0x5b378c)==0xebffdee2 &&
        m.Read(0x5b37a8)==0xebffe262 && m.Read(MarkPC)==std::optional<U32>(0xeb00267a)&&
        m.Read(SyncPC-4)==std::optional<U32>(0xe92d41f0)&&
        m.Read(SyncPC)==std::optional<U32>(0xe1a04000)&&
        m.Read(SyncPC+4)==std::optional<U32>(0xe1a07001)&&
        m.Read(SyncPC+8)==std::optional<U32>(0xe5b01068)&&
        m.Read(EnterPC-8)==std::optional<U32>(0xe92d4ff7)&&
        m.Read(EnterPC-4)==std::optional<U32>(0xe24dd038)&&
        m.Read(EnterPC)==std::optional<U32>(0xe1a04000)&&
        m.Read(EnterPC+4)==std::optional<U32>(0xebef8f7f)&&
        m.Read(ExitPC-4)==std::optional<U32>(0xe28dd044)&&
        m.Read(ExitPC)==std::optional<U32>(0xe1a00004)&&
        m.Read(ExitPC+4)==std::optional<U32>(0xe8bd4ff0);
}
inline std::mutex capture_mutex;
inline std::vector<std::string> capture_lines;
inline std::atomic<long long> capture_until{0};
inline long long Now() {return std::chrono::duration_cast<std::chrono::milliseconds>(
    std::chrono::steady_clock::now().time_since_epoch()).count();}
inline void StartCapture() {
    std::scoped_lock lock(capture_mutex);capture_lines.clear();capture_until=Now()+15000;
}
struct Hook {
    using Write=NativeInventory::Hook::Write;
    U32 layout=0,observed_owner=0;
    unsigned calls=0;
    long long last_sample=0;
    unsigned padding=0;
    bool tail_window=false;
    std::array<int,9> positions{0,1,2,3,4,5,6,7,8};
    std::array<U32,9> anchors{};
    std::vector<Write> restore;
    std::unordered_map<U32,float> row_alpha;
    bool updating_events=false;
    EventScroll scroll;
    RowArt extra_art;
    RowArt exit_art;
    std::array<float,4> exit_basis{};
    U32 exit_reference=0;
    float exit_pitch=0,exit_slide=0;
    int pending_exit=-1;
    bool binding_exit=false;
    enum class BindPhase { Idle, Binding, Selecting, Updating, Primary };
    BindPhase phase=BindPhase::Idle;
    U32 bind_owner=0,bind_sp=0,window_state=0,count_state=0,force_state=0,extra_layout=0;
    // The auxiliary bind invalidates the game's nine cached quest IDs. Restore
    // untouched plates so scrolling only refreshes artwork that actually changed.
    std::array<Write,9> plate_ids{};
    U32 reference=0;
    bool full_nine=false;
    bool extra_first=false;
    float extra_pitch=0,extra_slide=0;
    std::array<float,4> art_basis{};

    U32 refresh_owner=0,refresh_stack=0;
    unsigned refresh_index=0;

    template<class M,class R> void RefreshPage(M& m,R& regs,U32& s0,bool active) {
        // Event Notes binds its rows, portraits and selection after updating
        // layout matrices. Publish the new bindings on the first visible frame,
        // using the game's layout updater with zero animation time.
        constexpr U32 layouts[]{0x34,0x1d4,0x40,0x350,0x278,0x27c,0x280,0x284,0x288,0x28c};
        if(refresh_owner!=regs[4] || refresh_stack!=regs[13]) {
            refresh_index=0;refresh_owner=regs[4];refresh_stack=regs[13];
        }
        while(active && refresh_index<std::size(layouts)) {
            auto layout=m.Read(regs[4]+layouts[refresh_index++]).value_or(0);
            if(!Pointer(layout,0x148))continue;
            regs[0]=layout;s0=0;regs[14]=RefreshPagePC;regs[15]=0x161ae8;
            return;
        }
        refresh_index=0;refresh_owner=refresh_stack=0;
        regs[0]=255; // displaced MOV
    }

    template<class M> static void RemoveCategoryArrow(M& m,U32 layout) {
        if(!LayoutNamed(m,layout,"QuestCategoryPlate"))return;
        using Tree=NotebookPrompt::Hook;
        U32 plate=layout+8;
        for(const char* name:{"all","category_plate_g","plate_g"}) {
            plate=Tree::Child(m,plate,name);
            if(!plate)return;
        }
        const auto geometry=[&](const char* name) {
            const auto pane=Tree::Child(m,plate,name);
            return pane?m.Read(pane+0x28).value_or(0):0u;
        };
        const U32 left=geometry("category_plate_pane00"),middle=geometry("category_plate_pane01");
        const auto matches=[&](U32 g,float x,float width,float u,float uw) {
            return Pointer(g,0x7c) && (m.Read(g+4).value_or(0)&0xffff)==6 &&
                   m.Read(g+0x14)==std::bit_cast<U32>(x) && m.Read(g+0x20)==std::bit_cast<U32>(width) &&
                   m.Read(g+0x28)==std::bit_cast<U32>(u) && m.Read(g+0x30)==std::bit_cast<U32>(uw);
        };
        if(!matches(left,-184,32,0,32.f/512) || !matches(middle,-152,304,32.f/512,0))return;
        // The down triangle occupies the inner half of the 32-texel left cap.
        // Keep its rounded outer 16 texels at native scale. The existing center
        // strip repeats one clean atlas column across the rest of the header.
        m.Write(left+0x20,std::bit_cast<U32>(16.f));
        m.Write(left+0x30,std::bit_cast<U32>(16.f/512));
        m.Write(middle+0x14,std::bit_cast<U32>(-168.f));
        m.Write(middle+0x20,std::bit_cast<U32>(320.f));
    }

    template<class M,class R> void Bind(M& m,R& regs,bool active) {
        const U32 owner=regs[0],sp=regs[13];
        regs[4]=owner;
        if(phase==BindPhase::Primary && sp==bind_sp && owner==bind_owner) {
            phase=BindPhase::Idle;
            Enter(m,owner);
            return;
        }
        phase=BindPhase::Idle;
        if(active)scroll.BeforeBind(m,owner,extra_art,art_basis);
        extra_art={};
        exit_art={};
        reference=exit_reference=0;
        pending_exit=-1;
        full_nine=false;
        // Adjust the live category layouts before either the native row window
        // or the supplemental row captures them, including on notebook reopen.
        if(Pointer(owner,0x258)) {
            for(unsigned i=0;i<3;++i)
                RemoveCategoryArrow(m,m.Read(owner+0x1c8+4*i).value_or(0));
        }
        if(!active || !enabled.load() || !Pointer(owner,0x258)) {
            Enter(m,owner);
            return;
        }
        auto state=m.Read(owner+0x254),count=m.Read(owner+0x70),force=m.Read(sp+60);
        const int total=count?int(*count>>24):0;
        const int start=state?int(static_cast<std::int8_t>(*state&255)):-3;
        if(!state || !force || total<9 || total>67 ||
           start< -2 || start>=total || !LayoutNamed(m,m.Read(owner+0x34).value_or(0),"UpQuestlist")) {
            Enter(m,owner);
            return;
        }
        full_nine=total==9 || !show_tenth_row.load();
        const int first=std::clamp(start,0,total-9);
        extra_first=!full_nine && first+9==total;
        // One logical row sits underneath the green banner when scrolled.
        // Prepare its localized artwork before the native slots are recycled.
        pending_exit=first-int(extra_first)-1;
        binding_exit=full_nine;
        if(full_nine && pending_exit<0) {
            Enter(m,owner);
            return;
        }
        const int index=binding_exit?pending_exit:(extra_first?first-1:first+9);
        if(binding_exit)pending_exit=-1;
        bind_owner=owner;bind_sp=sp;window_state=*state;count_state=*count;force_state=*force;
        if(!StartAuxiliary(m,index))Enter(m,owner);
    }
    template<class M> bool StartAuxiliary(M& m,int index) {
        for(unsigned i=0;i<plate_ids.size();++i) {
            auto plate=m.Read(bind_owner+0x7c+i*4).value_or(0);
            auto id=m.Read(plate+0x178);
            if(!Pointer(plate,0x17c) || !id)return false;
            plate_ids[i]={plate+0x178,*id,0};
        }
        phase=BindPhase::Binding;
        m.Write(bind_owner+0x254,(window_state&~255u)|U32(index));
        m.Write(bind_owner+0x70,(count_state&0xffffffu)|(U32(index+1)<<24));
        m.Write(bind_sp+60,1);
        return true;
    }
    template<class M,class R> void FinishBind(M& m,R& regs,U32& s0) {
        if(phase==BindPhase::Idle || regs[13]!=bind_sp || regs[4]!=bind_owner) {
            regs[13]+=68;
            return;
        }
        const auto call=[&](U32 fn,U32 object) {
            regs[0]=object;regs[14]=BindEndPC;regs[15]=fn;s0=0;
        };
        if(phase==BindPhase::Binding) {
            auto anchor=m.Read(bind_owner+0x138+7*4).value_or(0);
            extra_layout=m.Read(anchor+0x20).value_or(0);
            for(unsigned i=0;extra_layout && i<9;++i) {
                if(m.Read(bind_owner+0x7c+i*4)!=extra_layout)continue;
                auto player=m.Read(bind_owner+0xa0+i*16).value_or(0);
                if(!Pointer(player))break;
                phase=BindPhase::Selecting;
                call(0x192ae0,player);
                return;
            }
        }
        if((phase==BindPhase::Binding || phase==BindPhase::Selecting) && Pointer(extra_layout,0x148)) {
            phase=BindPhase::Updating;
            call(0x161ae8,extra_layout);
            return;
        }
        if(phase==BindPhase::Updating) {
            auto& art=binding_exit?exit_art:extra_art;
            auto& basis=binding_exit?exit_basis:art_basis;
            art.Capture(m,extra_layout);
            unsigned i=0;
            for(auto off:{0xecu,0xfcu,0xe0u,0xf4u})
                basis[i++]=std::bit_cast<float>(m.Read(extra_layout+8+off).value_or(0));
            if(!(basis[2]>0 && basis[3]>0))art.words.clear();
        }
        for(auto plate:plate_ids) {
            if(plate.address!=extra_layout+0x178)m.Write(plate.address,plate.before);
        }
        if(pending_exit>=0) {
            binding_exit=true;
            const int index=pending_exit;
            pending_exit=-1;
            if(StartAuxiliary(m,index)) {
                regs[0]=bind_owner;regs[15]=EnterPC+4; // r4 already holds the owner.
                return;
            }
        }
        m.Write(bind_owner+0x70,count_state);
        m.Write(bind_owner+0x254,window_state);
        m.Write(bind_sp+60,force_state);
        regs[0]=bind_owner;regs[15]=EnterPC;
        phase=BindPhase::Primary;
    }
    template<class M> U32 DrawExtra(M& m,NotebookPrompt::Hook::Frame& frame,U32 content,U32 sp,
                                     float list_scale) {
        // The previous entry uses only draw scratch. Its position is one pitch
        // above the visible window, in the space uncovered by the rising banner.
        if(exit_reference) {
            const U32 child=m.Read(exit_reference+0x20).value_or(0);
            if(Pointer(child,0x148)) {
                const auto value=[&](U32 off){return std::bit_cast<float>(m.Read(child+8+off).value_or(0));};
                const float sx=value(0xe0)/exit_basis[2],sy=value(0xf4)/exit_basis[3];
                content=exit_art.Draw(m,frame,content,sp,value(0xec)-sx*exit_basis[0]+exit_slide*list_scale,
                    value(0xfc)-sy*exit_basis[1]+exit_pitch*list_scale,sx,sy,value(0x134),false,nullptr,
                    EventCell{std::bit_cast<float>(m.Read(exit_reference+0xfc).value_or(0))+exit_pitch*list_scale,
                              std::abs(extra_pitch*list_scale)});
            }
        }
        if(!show_tenth_row || !reference || extra_art.words.empty())return content;
        auto child=m.Read(reference+0x20).value_or(0);
        if(!Pointer(child,0x148))return content;
        const auto value=[&](U32 off){return std::bit_cast<float>(m.Read(child+8+off).value_or(0));};
        const float sx=value(0xe0)/art_basis[2],sy=value(0xf4)/art_basis[3];
        const bool last_color=!hide_event_colors && !extra_first &&
            (m.Read(observed_owner+0x70).value_or(0)>>24)==anchors.size()+1;
        const bool fade=last_color && fade_last_event_color;
        U32 sheet=0;
        const float pitch=extra_pitch*list_scale;
        const EventCell cell{std::bit_cast<float>(m.Read(reference+0xfc).value_or(0))+pitch,
                             std::abs(pitch)};
        const float visibility=scroll.offset && scroll.window.layout==layout?
            scroll.Visibility(extra_first?0:scroll.window.count-1):1.f;
        const U32 root=extra_art.Draw(m,frame,content,frame.sp?content:sp,value(0xec)-sx*art_basis[0]+extra_slide*list_scale,
            value(0xfc)-sy*art_basis[1]+pitch,sx,sy,value(0x134),
            last_color && !fade && extend_last_event_color,fade?&sheet:nullptr,cell,visibility,!extra_first && !scroll.HasLeavingBelow(scroll.window.first+scroll.window.count-1));
        return sheet?DrawFade(m,frame,root,sp,sheet):root;
    }

    template<class M> U32 LastEventLayout(M& m,U32 owner,U32 up,bool visible_window=false) const {
        const unsigned total=m.Read(owner+0x70).value_or(0)>>24;
        if (!total || (!visible_window && total>anchors.size()+1)) return 0;
        const bool expanded=enabled && up==layout && owner==observed_owner;
        const bool has_extra=expanded && show_tenth_row && !extra_art.words.empty() && total>anchors.size();
        if (has_extra && !extra_first) return 0; // DrawExtra owns the final row.
        unsigned bound=has_extra?1:0;
        U32 last=0;
        float last_position=std::numeric_limits<float>::lowest();
        for (unsigned i=0;i<anchors.size();++i) {
            const U32 slot=expanded?anchors[i]:m.Read(owner+0x138+4*i).value_or(0);
            if (!Pointer(slot,0x140)) continue;
            const U32 plate=m.Read(slot+0x20).value_or(0);
            if (!plate) continue;
            ++bound;
            if (visible_window && !(m.Read(slot+0xd4).value_or(0)&1))continue;
            const float pos=expanded?float(positions[i]):
                std::bit_cast<float>(m.Read(slot+0xfc).value_or(0));
            if (pos>last_position) { last_position=pos;last=plate; }
        }
        return (visible_window || bound==total) && LayoutNamed(m,last,"QuestPlate")?last:0;
    }

    template<class M> void Record(M& m,const char* phase,U32 current=0) {
        const auto now=Now();if(now>=capture_until.load())return;
        if(std::string_view(phase)=="draw"&&(current!=layout||now-last_sample<10))return;
        if(std::string_view(phase)=="draw")last_sample=now;
        std::ostringstream out;out<<now<<" "<<phase<<" enabled="<<enabled.load()<<" calls="<<calls
            <<" owner="<<std::hex<<observed_owner<<" layout="<<layout<<" current="<<current
            <<std::dec<<" padding="<<padding;
        if(auto state=m.Read(observed_owner+0x254))out<<" start="<<int(static_cast<std::int8_t>(*state&255))<<" selection="<<((*state>>8)&255);
        for(unsigned i=0;i<9;++i) {
            out<<" | "<<i<<":"<<std::hex<<anchors[i];
            for(U32 offset:{0x20u,0x84u,0xd4u,0xecu,0xf4u,0xfcu,0x128u,0x12cu,0x130u,0x134u}) {
                auto value=m.Read(anchors[i]+offset);out<<",";
                if(value)out<<*value;else out<<"?";
            }
            auto child=m.Read(anchors[i]+0x20);
            if(child&&*child) {
                auto id=m.Read(*child+0x178);out<<",id="<<(id?*id:0xffffffff);
                auto flags=m.Read(*child+8+0xd4);out<<",childflags="<<(flags?*flags:0xffffffff);
            }
            out<<",position="<<std::dec<<positions[i];
            if(child&&*child) {
                std::vector<U32> pending{*child+8};unsigned inspected=0;
                while(!pending.empty()&&inspected++<48) {
                    const U32 node=pending.back();pending.pop_back();
                    out<<" node="<<std::hex<<node;
                    for(U32 off:{0x84u,0xd4u,0xecu,0x128u,0x12cu,0x130u,0x134u}) {
                        auto v=m.Read(node+off);out<<",";if(v)out<<*v;else out<<"?";
                    }
                    auto list=m.Read(node+0x14),count=m.Read(node+0x18);
                    if(list&&count&&*count<=32)for(unsigned j=0;j<*count;++j) {
                        auto next=m.Read(*list+4*j);if(next&&*next)pending.push_back(*next);
                    }
                }
            }
            out<<std::dec;
        }
        std::scoped_lock lock(capture_mutex);
        if(capture_lines.size()<2048)capture_lines.push_back(out.str());
    }
    // Native vertical input sets the index now and defers the details until
    // the next update (or until scrolling ends). Bind both on this input,
    // advancing past any headings before native code reads the selected event.
    template<class M,class R> static bool SyncVerticalSelection(M& m,R& r) {
        const U32 owner=r[0];
        if(r[14]!=0x5b11f0 || (r[2]!=0x26 && r[2]!=0x27) || !Pointer(owner,0x25c) ||
           !LayoutNamed(m,m.Read(owner+0x34).value_or(0),"UpQuestlist"))return false;
        const auto state=m.Read(owner+0x254),phase=m.Read(owner+0x258);
        if(!state || !phase || ((*phase&255)!=1 && (*phase&255)!=2))return false;
        const unsigned direction=*state>>24;
        if(direction!=1 && direction!=2)return false;
        const int total=int(m.Read(owner+0x70).value_or(0)>>24);
        const U32 entries=m.Read(owner+0x68).value_or(0);
        int index=(*state>>8)&255,first=static_cast<std::int8_t>(*state&255);
        if(total>67 || index<1 || index>=total || !Pointer(entries,2*total))return false;
        const int step=direction==1?-1:1;
        const int native_index=index;
        for(;;) {
            const auto pair=m.Read(entries+4*(index/2));
            if(!pair)return false;
            if((*pair>>(16*(index%2)))&0x1000)break;
            index+=step;
            if(index<1 || index>=total)return false;
            // Native up/down window thresholds, including its final-row exception.
            if(step<0)first=std::min(first,index-3);
            else if(index<total-1)first=std::max(first,index-5);
        }
        if(index!=native_index)
            m.Write(owner+0x254,(*state&0xffff0000u)|(U32(index)<<8)|(U32(first)&255));
        m.Write(owner+0x258,*phase&~255u);
        r[2]|=0x18; // Bind plates and description on this native update.
        if(first!=static_cast<std::int8_t>(*state&255))r[2]|=1; // Refresh scrollbar.
        r[3]=0; // Native settled scroll track.
        return true;
    }
    template<class M> bool ImmediateScroll(M& m,U32 owner,U32 flags,U32 animation) {
        if(!enabled.load()||!animation||!(flags&1)||!Pointer(owner,0x258))return false;
        auto up=m.Read(owner+0x34),count=m.Read(owner+0x70);
        return up&&count&&LayoutNamed(m,*up,"UpQuestlist")&&(*count>>24)>=9&&(*count>>24)<=67;
    }
    template<class M> void Enter(M& m,U32 owner) {
        if(observed_owner!=owner){row_alpha.clear();updating_events=false;}
        ++calls;observed_owner=owner;Record(m,"enter");
        if(!restore.empty())return;
        layout=0;padding=0;
        if(!enabled.load()||!Pointer(owner,0x258))return;
        auto up=m.Read(owner+0x34),state=m.Read(owner+0x254),count=m.Read(owner+0x70);
        if(!up||!LayoutNamed(m,*up,"UpQuestlist")||!state||!count)return;
        const int start=static_cast<std::int8_t>(*state&255);
        const unsigned total=*count>>24;
        if(start< -2||total==0||total>67)return;
        constexpr std::array<unsigned,9> order{7,5,3,1,0,2,4,6,8};
        for(unsigned i=0;i<9;++i) {
            auto p=m.Read(owner+0x138+4*order[i]);
            if(!p||!Pointer(*p,0x140))return;
            anchors[i]=*p;
        }
        padding=unsigned(std::max(0,-start));layout=*up;
        const int load_start=total<9?0:std::clamp(start,0,int(total)-9);
        tail_window=total<9||load_start==int(total)-9;
        const int shift=load_start-start;
        for(int j=0;j<9;++j)positions[(j+shift+18)%9]=j+shift;
        if(!shift)return;
        restore.push_back({owner+0x254,*state,(*state&~255u)|U32(load_start)});
        for(unsigned i=0;i<9;++i)
            restore.push_back({owner+0x138+4*order[i],anchors[i],anchors[(int(i)+shift+18)%9]});
        for(auto w:restore)m.Write(w.address,w.after);
    }
    template<class M> void Leave(M& m) {
        Record(m,"loaded");
        for(auto w:restore)m.Write(w.address,w.before);
        restore.clear();
    }
    template<class M> bool Scrollbar(M& m,NativeInventory::Hook& helper,std::vector<Write>& writes,
                                    float bottom,float fraction,float visible_fraction) {
        auto layout_ptr=m.Read(observed_owner+0x78);
        if(!layout_ptr||!LayoutNamed(m,*layout_ptr,"ScrollBar"))return true;
        return NotebookScrollbar::Resize(m,*layout_ptr,helper,writes,bottom,fraction,visible_fraction);
    }
    struct RowTransition {
        bool opening;
        float frame;
        float Offset(unsigned rank,unsigned count,float travel) const {
            // Both native tracks take three frames per plate. Distribute the
            // visible ranks across the authored start and end times.
            const float delay=(opening?0.f:ExitLeadFrames)+(opening?8.f:6.f)*float(rank)/float(count>1?count-1:1);
            const float progress=std::clamp((frame-delay)/3.f,0.f,1.f);
            return -travel*(opening?1.f-progress:progress);
        }
    };
    template<class M> void PrepareUpdateFade(M& m,U32 current) {
        if(!layout || current!=layout)return;
        updating_events=false;
        if(!enabled || !LayoutNamed(m,current,"UpQuestlist"))return;
        const auto players=m.Read(layout+0x14c).value_or(0),count=m.Read(layout+0x150).value_or(0);
        if(!count || count>64 || !Pointer(players,count*4))return;
        for(unsigned i=0;i<count;++i) {
            const auto player=m.Read(players+i*4).value_or(0);
            if(!Pointer(player,0x18))continue;
            const auto clip=m.Read(player+0xc).value_or(0);
            if(!Pointer(clip,0x18))continue;
            const auto name=m.Read(clip+8).value_or(0);
            if(!DialogueScale::Name(m,name,"out_update_anim") && !DialogueScale::Name(m,name,"in_update_anim"))continue;
            // Both update clips animate null_plate00..07 together. Slot 08
            // has no track. Copy the evaluated local opacity before the game
            // propagates it to the plate, lettering, portrait and color sheet.
            using Tree=NotebookPrompt::Hook;
            const U32 all=Tree::Child(m,layout+8,"all"),source=Tree::Child(m,all,"null_plate00");
            const U32 spare=Tree::Child(m,all,"null_plate08");
            if(!source||!spare)return;
            const auto alpha=m.Read(source+0xd0),flags=m.Read(spare+0xd4),defaults=m.Read(spare+0xd8);
            if(!alpha || *alpha>std::bit_cast<U32>(1.f) || !flags || !defaults)return;
            updating_events=*alpha!=std::bit_cast<U32>(1.f);
            constexpr U32 dirty=1u<<26;
            m.Write(spare+0xd0,*alpha);
            m.Write(spare+0xd4,*flags|dirty);
            m.Write(spare+0xd8,(*defaults&~dirty)|(*alpha==std::bit_cast<U32>(1.f)?dirty:0));
            return;
        }
    }
    template<class M> std::optional<RowTransition> ReadRowTransition(M& m) const {
        const auto players=m.Read(layout+0x14c),count=m.Read(layout+0x150);
        if(!players||!count||*count>64||!Pointer(*players,*count*4))return {};
        for(unsigned i=0;i<*count;++i) {
            const auto player=m.Read(*players+i*4).value_or(0);
            if(!Pointer(player,0x18))continue;
            const auto animation=m.Read(player+0xc).value_or(0);
            if(!Pointer(animation,0x18))continue;
            const auto name=m.Read(animation+8),time=m.Read(player+0x10);
            if(!name||!time)continue;
            const bool opening=DialogueScale::Name(m,*name,"in_up_questlist_anim");
            if(!opening&&!DialogueScale::Name(m,*name,"out_up_questlist_anim"))continue;
            const float frame=std::bit_cast<float>(*time);
            if(std::isfinite(frame)&&frame>=0 && frame<=(opening?11.f:12.f))
                return RowTransition{opening,frame};
        }
        return {};
    }
    template<class M> bool Expand(M& m,U32 current,NativeInventory::Hook& helper,std::vector<Write>& writes,
                                  float scroll_offset=0.f) {
        Record(m,"draw",current);
        const bool cursor=layout&&LayoutNamed(m,current,"CursorQuestPlate");
        if(current!=layout&&!cursor) {
            // Attached QuestPlate layouts are submitted separately too. Their
            // computed opacity can be regenerated after the parent draw ends.
            auto child=m.Read(anchors[0]+0x20),alpha=m.Read(anchors[0]+0x134);
            if(!updating_events&&child&&*child==current&&alpha&&*alpha==0&&LayoutNamed(m,current,"QuestPlate")) {
                std::vector<U32> visited;std::vector<Write> identity;
                if(!helper.Transform(m,current+8,identity,visited,{1,0,0,1,0,0}))return false;
                for(auto node:visited)if(auto saved=row_alpha.find(node+0x134);saved!=row_alpha.end())
                    if(!helper.Stage(m,writes,node+0x134,std::bit_cast<U32>(saved->second)))return false;
            }
            return true;
        }
        // Attachment visibility cannot override a hidden animated parent group.
        if(!cursor) {
            auto children=m.Read(layout+8+0x14),count=m.Read(layout+8+0x18);
            if(children&&count&&*count==1&&Pointer(*children)) {
                auto all=m.Read(*children);
                if(all&&Named(m,*all,"all")) {
                    auto list=m.Read(*all+0x14),n=m.Read(*all+0x18);
                    if(list&&n&&*n==13&&Pointer(*list,52)) {
                        for(unsigned j=0;j<*n;++j) {
                            auto node=m.Read(*list+j*4);if(!node)return false;
                            if(Named(m,*node,"null_plate07")||Named(m,*node,"null_plate08")||
                               Named(m,*node,"null_plate05")||Named(m,*node,"null_plate06")) {
                                auto flags=m.Read(*node+0xd4);if(!flags)return false;
                                if(!helper.Stage(m,writes,*node+0xd4,*flags|1u))return false;
                                // The bound anchors are null_pointer leaves,
                                // underneath these null_plate groups. Native
                                // rendering rejects a zero-alpha group before
                                // ever reaching the repaired anchor/subtree.
                                if(!updating_events&&Named(m,*node,"null_plate07")) {
                                    auto alpha=m.Read(*node+0x134),parent=m.Read(*all+0x134);
                                    if(alpha&&parent&&*alpha==0&&
                                       !helper.Stage(m,writes,*node+0x134,*parent))return false;
                                }
                            }
                        }
                    }
                }
            }
        }
        std::vector<U32> seen;
        auto state=m.Read(observed_owner+0x254);if(!state)return false;
        const int selected=int((*state>>8)&255)-int(static_cast<std::int8_t>(*state&255));
        int hidden=-1;
        // Fixed local origin matches the first native list position (Y=51).
        // Keep the layout's own parent transform, rather than following an
        // animated center row.
        auto root_y=m.Read(layout+8+0xfc),root_basis=m.Read(layout+8+0xf4);
        if(!root_y||!root_basis)return false;
        const float origin=std::bit_cast<float>(*root_y)+51.f*std::bit_cast<float>(*root_basis);
        const float spacing=38.f*std::bit_cast<float>(*root_basis);
        if(!std::isfinite(origin)||!std::isfinite(spacing)||spacing<=0||spacing>100)return false;
        std::vector<unsigned> ordered;
        for(unsigned i=0;i<9;++i) {
            auto child=m.Read(anchors[i]+0x20);if(!child)return false;
            if(*child)ordered.push_back(i);
        }
        std::sort(ordered.begin(),ordered.end(),[&](unsigned a,unsigned b){return positions[a]<positions[b];});
        // If the extra art could not be prepared, retain the original eight-row
        // window and its selection rules. A nine-entry list fits directly.
        const bool supplemental=show_tenth_row.load();
        const bool extended=supplemental && !extra_art.words.empty() && ordered.size()==9;
        if(!extended && !full_nine && extra_art.words.empty() && ordered.size()>8) {
            auto first_child=m.Read(anchors[ordered.front()]+0x20);
            const bool first_is_event=first_child&&LayoutNamed(m,*first_child,"QuestPlate");
            // A short list can already be the final loaded window while its
            // first category is still on screen. Keep that heading until the
            // selection actually needs the ninth row.
            const bool hide_first=positions[ordered.back()]==selected||
                (tail_window&&first_is_event&&positions[ordered.front()]!=selected);
            hidden=int(hide_first?ordered.front():ordered.back());
            ordered.erase(hide_first?ordered.begin():ordered.end()-1);
        }
        // The native animation has tracks for a full eight-row window. With
        // fewer rows (including category/banner rows), recycled slots do not
        // carry a reliable shared phase. Mirror each live slot around its
        // resting X instead; this preserves left-in/left-out motion for
        // partially populated notebooks.
        const bool partial_window=ordered.size()<8;
        std::array<float,9> targets{};
        for(unsigned rank=0;rank<ordered.size();++rank)targets[ordered[rank]]=origin+float(rank+(extended&&extra_first))*spacing;
        // UpQuestlist's nine null_plate anchors rest at local X=212.
        // Preserve the working entrance. For exit, derive the native clock
        // from the seven complete linear tracks, then stagger by visible rank.
        // Spare slots have no exit X track and physical slots rotate on scroll.
        auto root_x=m.Read(layout+8+0xec),root_x_basis=m.Read(layout+8+0xe0);
        if(!root_x||!root_x_basis)return false;
        auto buffer_alpha=m.Read(anchors[0]+0x134);
        const bool buffer_exit=!updating_events&&buffer_alpha&&std::bit_cast<float>(*buffer_alpha)==0.f;
        const float rest_x=std::bit_cast<float>(*root_x)+212.f*std::bit_cast<float>(*root_x_basis);
        const float travel=388.f*std::bit_cast<float>(*root_x_basis);
        const unsigned visible_rows=unsigned(ordered.size())+unsigned(extended);
        auto transition=ReadRowTransition(m);
        // Short lists retain their native entrance timing. On exit, every
        // visible rank needs motion, even one bound to an unanimated spare slot.
        if(transition && transition->opening && visible_rows<9)transition.reset();
        float exit_frame=2.f;
        if(buffer_exit && !transition) {
            if(!std::isfinite(travel)||travel<=0)return false;
            // Native out_up_questlist_anim: 30fps, start frames2..8,
            // three-frame linear travel212->600, last finishes at frame11.
            for(unsigned i=1;i<=7;++i) {
                auto x=m.Read(anchors[i]+0xec);if(!x)return false;
                const float progress=(std::bit_cast<float>(*x)-rest_x)/travel;
                if(!std::isfinite(progress))return false;
                if(progress>0)exit_frame=std::max(exit_frame,float(i+1)+3.f*std::min(progress,1.f));
            }
        }

        if(!transition && buffer_exit && (exit_frame>2.f || !partial_window))transition=RowTransition{false,exit_frame};
        // Changing event categories fades the list while the header lifts.
        // Draw the same preceding row as on close, using the neighbor's fade
        // without adding a horizontal slide to the update animation.
        const bool closing=transition && !transition->opening;
        const bool exit_row=(closing || (updating_events && !transition)) && !exit_art.words.empty() &&
            ordered.size()==9 && (full_nine || extended);
        const unsigned animated_rows=visible_rows+unsigned(exit_row);
        const auto slide=[&](unsigned i)->std::optional<float> {
            auto x=m.Read(anchors[i]+0xec);if(!x)return {};
            if(partial_window && !transition) {
                const float current=std::bit_cast<float>(*x);
                const float dx=2.f*rest_x-2.f*current;
                if(!std::isfinite(dx))return {};
                return dx;
            }
            if(transition) {
                const auto row=std::find(ordered.begin(),ordered.end(),i);
                const unsigned rank=unsigned(row-ordered.begin())+unsigned(extended&&extra_first)+unsigned(exit_row);
                const float dx=rest_x+transition->Offset(rank,animated_rows,travel)-std::bit_cast<float>(*x);
                if(!std::isfinite(dx))return {};
                return dx;
            }
            unsigned source=i;
            if(i==0||i==8) {
                if(positions[8]<positions[0])source=i==8?0:8;
            }
            auto phase=m.Read(anchors[source]+0xec);if(!phase)return {};
            const float dx=2.f*rest_x-std::bit_cast<float>(*phase)-std::bit_cast<float>(*x);
            if(!std::isfinite(dx))return {};
            return dx;
        };
        if(cursor) {
            for(auto i:ordered)if(positions[i]==selected) {
                auto old=m.Read(current+8+0xfc);if(!old)return false;
                auto dx=slide(i);if(!dx)return false;
                return helper.Transform(m,current+8,writes,seen,{1,0,0,1,*dx,targets[i]-std::bit_cast<float>(*old)});
            }
            return true;
        }
        reference=extended?anchors[extra_first?ordered.front():ordered.back()]:0;
        exit_reference=exit_row?anchors[ordered.front()]:0;
        if(exit_row) {
            const unsigned neighbor=1+unsigned(extended&&extra_first);
            exit_pitch=-float(neighbor)*spacing;
            exit_slide=closing ? transition->Offset(0,animated_rows,travel)-
                                 transition->Offset(neighbor,animated_rows,travel) : 0.f;
        }
        extra_pitch=extra_first?-spacing:spacing;
        extra_slide=0;
        if(extended && transition) {
            const unsigned rank=extra_first?0:visible_rows-1;
            const unsigned neighbor=extra_first?1:rank-1;
            extra_slide=transition->Offset(rank+exit_row,animated_rows,travel)-transition->Offset(neighbor+exit_row,animated_rows,travel);
        }
        auto total_bits=m.Read(observed_owner+0x70);
        if(total_bits&&!ordered.empty()) {
            const int total=int(*total_bits>>24);
            const int first=int(static_cast<std::int8_t>(*state&255))+positions[ordered.front()]-(extended&&extra_first);
            const int visible=int(ordered.size())+int(extended);
            const int range=std::max(1,total-visible);
            std::vector<Write> scrollbar_writes;
            // Use the Schedule track's 356-unit bottom before the shared
            // screen mapping. A shorter Events track was stretched afterwards,
            // enlarging its caps and empty end insets relative to Schedule.
            if(Scrollbar(m,helper,scrollbar_writes,std::bit_cast<float>(*root_y)+356.f*std::bit_cast<float>(*root_basis),
                         (float(first)-scroll_offset)/float(range),
                         float(visible)/float(std::max(1,total))))
                writes.insert(writes.end(),scrollbar_writes.begin(),scrollbar_writes.end());
        }
        for(unsigned i=0;i<9;++i) {
            auto child=m.Read(anchors[i]+0x20),flags=m.Read(anchors[i]+0xd4);
            auto old=m.Read(anchors[i]+0xfc);
            if(!child||!flags||!old)return false;
            if(!*child)continue;
            const auto visited_start=seen.size();
            const float dy=int(i)==hidden?0.f:targets[i]-std::bit_cast<float>(*old);
            auto dx=slide(i);
            if(!dx||!std::isfinite(dy)||!helper.Transform(m,anchors[i],writes,seen,{1,0,0,1,*dx,dy}))return false;
            if(i==0 && !updating_events) {
                // The native exit zeros inherited opacity throughout slot07.
                // Retain each descendant's last visible opacity (including
                // intentionally transparent children), scoped to this draw.
                for(auto j=visited_start;j<seen.size();++j) {
                    const U32 at=seen[j]+0x134;auto bits=m.Read(at);
                    if(!bits)continue;
                    const float alpha=std::bit_cast<float>(*bits);
                    if(!std::isfinite(alpha)||alpha<0||alpha>1)continue;
                    if(!buffer_exit)row_alpha[at]=alpha;
                    else if(auto old=row_alpha.find(at);old!=row_alpha.end()) {
                        if(!helper.Stage(m,writes,at,std::bit_cast<U32>(old->second)))return false;
                    }
                }
            }
            if(!helper.Stage(m,writes,anchors[i]+0xd4,int(i)==hidden?*flags&~1u:*flags|1u))return false;
        }
        return true;
    }
};
}
