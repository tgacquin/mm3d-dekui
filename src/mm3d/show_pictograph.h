// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/items_map_prompt.h"
#include "mm3d/pictograph_entrance.h"

namespace MM3D::ShowPictograph {
using namespace NativeInventory;
enum Part : unsigned { Photo, Confirm, Return, Count };
constexpr std::array<ButtonPose,Count> Defaults{{{0,0,1},{0,0,.8f},{0,-2,.8f}}};
constexpr std::array<const char*,Count> Keys{"show_pictograph_photo_","show_pictograph_confirm_","show_pictograph_return_"};
using Options=std::array<ButtonPose,Count>;
inline std::array<AtomicButtonPose,Count> poses{{{0,0,1},{0,0,.8f},{0,-2,.8f}}};
constexpr int DefaultDimness=45;
inline std::atomic<int> dimness{DefaultDimness};
inline void Apply(const Options& options,int percent=DefaultDimness,
                  int fade=DefaultDurationMs,int move=DefaultDurationMs,
                  int speed=DefaultSpeed,int ease=DefaultEaseOut) {
    speed_percent=std::clamp(speed,MinSpeed,MaxSpeed);
    ease_out=std::clamp(ease,0,100);
    fade_ms=std::clamp(fade,0,MaxDurationMs);
    move_ms=std::clamp(move,0,MaxDurationMs);
    dimness=std::clamp(percent,0,100);
    for(unsigned i=0;i<Count;++i) {
        poses[i].x=options[i].x;poses[i].y=options[i].y;poses[i].scale=options[i].scale;
    }
}

// This presenter calls the shared A/B acknowledgement routine only in phase 1,
// after the photo decoder has finished. Report acknowledgement at that call
// site so the game closes message 0xff and enters its normal selection phase.
constexpr U32 AcknowledgePC=0x5c3094;
template<class M> bool IsAcknowledgement(M& m,U32 pc,U32 word) {
    return pc==AcknowledgePC && word==0xebefaabd &&
        m.Read(0x5c2d9c)==0xe3a010ff && m.Read(0x5c2da4)==0xebf0301e &&
        m.Read(pc+4)==0xe3500000 && m.Read(0x5c30b0)==0xebf03a58;
}

// Only the photo layout's VMOVNE s0,s16. Its sibling layout still uses the
// original frame delta, and MM3D retains control of both menu transitions.
constexpr U32 PhotoStepPC=0x5c2a50, PhotoStepSVC=0xfffa9d;
template<class M> bool IsPhotoStep(M& m,U32 pc,U32 word) {
    return pc==PhotoStepPC && word==0x1eb00a48 &&
        m.Read(pc-12)==0xe5950028 && m.Read(pc+4)==0x1bee7c23 &&
        m.Read(pc+8)==0xe595002c && m.Read(0x5c2bac)==0x15d00008;
}

struct Shutter {
    U32 owner=0,layout=0;
    std::optional<std::int64_t> opened;
    std::optional<ShutterSample> last;

    template<class M> void Draw(M& m,NativeInventory::Hook& inv,U32 page,std::int64_t now,std::uint64_t frame) {
        if(!layout || page!=layout || inv.frames.empty() || inv.GearPhoto(m,page))return;
        const U32 list=m.Read(page+0x14c).value_or(0);
        if(m.Read(page+0x150)!=1 || !Pointer(list))return;
        const U32 player=m.Read(list).value_or(0),clip=m.Read(player+12).value_or(0);
        if(!Pointer(player,0x18))return;
        const U32 name=Pointer(clip,0x18)?m.Read(clip+8).value_or(0):0;
        const bool entering=DialogueScale::Name(m,name,"in_picture_checking_anim");
        if(DialogueScale::Name(m,name,"out_picture_checking_anim") || DialogueScale::Name(m,name,"out_picture_anim")) {
            // The guest owns exit timing and releases the camera when the clip ends.
            // Its unmodified photo/frame draws provide the renderer's two endpoints.
            Publish({frame,{},{},true});
            opened.reset();last.reset();return;
        }
        if(!entering && (!opened || (name && !DialogueScale::Name(m,name,"idle_picture_anim")))) {
            if(opened)ResetSamples();
            opened.reset();last.reset();return;
        }
        const auto number=[&](U32 at){return std::bit_cast<float>(m.Read(at).value_or(0x7fc00000));};
        // The blackboard starts first. The photo is invisible through authored frame 3.
        if(entering && !(number(player+0x10)>=3.f))return;
        if(!opened || now<*opened)opened=now;
        auto current=EntrancePose::At(now-*opened);
        if((!entering || number(player+0x10)>=9.f) && current.alpha==1 && current.y==0 &&
           last && last->current.y==0 && last->current.alpha==1) {
            // Seed the closing clip even after a long wait on a settled photo.
            last=ShutterSample{frame,current,current};
            Publish(*last);return;
        }
        const U32 all=VisiblePath(m,page+8,{"all"});
        if(!all)return;
        // The checking clip ends at local (0,-52), scale 1. Resolve that
        // point through the live parent, including the HD width adjustment.
        const float dest_x=number(all+0xec)-52*number(all+0xe4);
        const float dest_y=number(all+0xfc)-52*number(all+0xf4)+current.y;
        const float parent_alpha=number(all+0x134);
        if(!std::isfinite(parent_alpha))return;
        std::vector<NativeInventory::Hook::Write> writes;
        for(const char* group:{"frame_base_g","picture_left_g","picture_right_g"}) {
            const U32 node=NotebookPrompt::Hook::Child(m,all,group);
            if(!node)return;
            // Invisible eye branches may have no calculated matrix yet.
            if(!(m.Read(node+0xd4).value_or(0)&1))continue;
            const float scale=number(node+0x98);
            if(!(scale>0) || !std::isfinite(scale))return;
            const float k=1/scale;
            std::vector<U32> nodes;
            if(!inv.Transform(m,node,writes,nodes,{k,0,0,k,dest_x-k*number(node+0xec),dest_y-k*number(node+0xfc)}))return;
            for(U32 p:nodes) {
                const float alpha=parent_alpha*current.alpha*(p==node?1.f:number(p+0xd0));
                if(!std::isfinite(alpha) || !inv.Stage(m,writes,p+0x134,std::bit_cast<U32>(alpha)))return;
            }
        }
        for(auto w:writes)m.Write(w.address,w.after);
        inv.frames.back().insert(inv.frames.back().end(),writes.begin(),writes.end());
        const auto prev=last && last->frame==frame?last->previous:
            last && last->frame+1==frame?last->current:current;
        last=ShutterSample{frame,prev,current};
        Publish(*last);
    }
};

struct Hook : Timing {
    using Write=NativeInventory::Hook::Write;
    ItemsMapPrompt::Hook prompts;
    NativeInventory::Hook helper;
    U32 pass=~0u,panel=0,all=0,empty=0,photo=0;
    std::array<U32,3> native_controls{};
    std::int64_t opened=0;
    std::optional<std::int64_t> picture_opened,closing;
    float progress=0,prompt_progress=0,movement=0;
    float close_alpha=1,close_prompt=1,close_movement=1;
    bool photo_pending=false,confirmed=false;
    std::vector<std::vector<Write>> frames;

    // MM3D waits for this specific player's out clip to finish before it
    // releases the page. Keep its fully visible first pose during our exit,
    // then let the native update evaluate the endpoint and complete normally.
    template<class M> U32 LayoutStep(M& m,U32 owner,U32 page,U32 delta,std::int64_t now) {
        if(!panel || panel!=page || m.Read(owner)!=NativeMenuRate::ShowPictographVtable ||
           m.Read(owner+0x28)!=page)return delta;
        const U32 player=m.Read(owner+0x3c).value_or(0);
        if(!Pointer(player,0x18) || (m.Read(player+8).value_or(0)&0xffff)!=1)return delta;
        const U32 clip=m.Read(player+12).value_or(0);
        if(!Pointer(clip,0x18))return delta;
        const U32 duration=m.Read(clip+12).value_or(0);
        if(!duration || duration>0xffff)return delta;
        if(m.Read(owner+0x44)==clip && (m.Read(owner+0x48).value_or(0)&255)==3) {
            if(!closing) {
                closing=now;
                // MM3D initializes the result byte to 0xff. Accepting the photo sets it to 0x0d.
                confirmed=((m.Read(owner+0x1c).value_or(0)>>16)&255)==0x0d;
                close_alpha=progress;close_prompt=prompt_progress;close_movement=movement;
            }
            const auto elapsed=now-*closing;
            if(Fraction(elapsed,fade_ms.load())<(confirmed?1.f:std::max(close_alpha,close_prompt)) ||
               Fraction(elapsed,move_ms.load())<(confirmed?1.f:close_movement))return 0;
        } else if(m.Read(owner+0x40)!=clip)return delta;
        // The presenter supplies the visual fade. Evaluate the authored end
        // pose once so the native fade does not multiply it a second time.
        m.Write(player+0x10,std::bit_cast<U32>(float(duration)));
        return delta;
    }

    // The game's NPC photo presenter submits MenuPhotoPresen at priority zero
    // on pass 5. Move that one entry before either screen consumes its queue.
    template<class M> void Pass(M& m,U32 manager,U32 screen,std::int64_t now) {
        pass=screen;
        if(screen!=5)return;
        const U32 previous=panel;
        panel=0;
        auto owner=m.Read(0x72f5c4).value_or(0);
        if(!Pointer(owner,0x4c) || m.Read(owner)!=NativeMenuRate::ShowPictographVtable)return;
        const U32 page=m.Read(owner+0x28).value_or(0);
        if(!LayoutNamed(m,page,"MenuPhotoPresen"))return;
        const U32 bottom=m.Read(manager+28).value_or(0),top=m.Read(manager+20).value_or(0);
        Buckets from,to;
        if(bottom==top || !helper.ReadQueue(m,bottom,from) || !helper.ReadQueue(m,top,to))return;
        auto pos=std::find(from[0].begin(),from[0].end(),page);
        if(pos==from[0].end() || to[15].size()>=32)return;
        unsigned matches=0;
        for(const auto& bucket:from)matches+=std::count(bucket.begin(),bucket.end(),page);
        if(matches!=1)return;
        for(const auto& bucket:to)if(std::ranges::find(bucket,page)!=bucket.end())return;
        using Tree=NotebookPrompt::Hook;
        all=Tree::Child(m,page+8,"all");if(!all)return;
        empty=Tree::Child(m,all,"dotted_line_g");photo=Tree::Child(m,all,"presen_photo");
        native_controls={Tree::Child(m,all,"disp_photo_name"),Tree::Child(m,all,"btn_return_l"),Tree::Child(m,all,"btn_decide_g")};
        if(!photo || !empty || std::ranges::find(native_controls,0u)!=native_controls.end())return;
        auto& prompt=prompts.prompt;
        prompt.texture=prompt.Parts(m);
        if(previous!=page || !prompt.icon || !prompt.text) {
            prompt.icon=prompt.text=0;
            prompts.Templates(m,helper,page,"Confirm");
        }
        if(!prompt.icon || !prompt.text || !prompt.texture)return;
        const U32 dst=top+4+15*0x80+4*U32(to[15].size());
        const auto top_total=m.Read(top+0x844),bottom_total=m.Read(bottom+0x844);
        if(!m.Read(dst) || !top_total || !bottom_total)return;
        const unsigned index=unsigned(pos-from[0].begin());
        for(unsigned i=index+1;i<from[0].size();++i)m.Write(bottom+4+(i-1)*4,from[0][i]);
        m.Write(bottom+0x804,U32(from[0].size()-1));m.Write(bottom+0x844,*bottom_total-1);
        m.Write(dst,page);m.Write(top+0x804+15*4,U32(to[15].size()+1));m.Write(top+0x844,*top_total+1);
        panel=page;
        if(previous!=page || now<opened) {
            opened=now;picture_opened.reset();closing.reset();
        }
        // Phase zero precedes the native texture assignment. Keep only the
        // populated photo hidden until its native or HD presentation is known.
        const bool populated=(m.Read(photo+0xd4).value_or(0)&1)!=0;
        photo_pending=populated && ((m.Read(owner+0x48).value_or(0)&255)==0 ||
            PhotoCapture::loading_layout.load()==page);
        if(!photo_pending && !picture_opened)picture_opened=now;
        const int fade=fade_ms.load(),move=move_ms.load();
        if(closing) {
            const auto elapsed=now-*closing;
            const float fade_t=Fraction(elapsed,fade),move_t=Fraction(elapsed,move);
            if(confirmed) {
                movement=close_movement+Move(move_t);
                progress=close_alpha*Fade(1.f-fade_t);
                prompt_progress=close_prompt*Fade(1.f-fade_t);
            } else {
                movement=std::max(0.f,close_movement-move_t);
                progress=std::max(0.f,close_alpha-fade_t);
                prompt_progress=std::max(0.f,close_prompt-fade_t);
            }
        } else {
            const auto elapsed=now-picture_opened.value_or(now);
            progress=photo_pending?0.f:Fade(Fraction(elapsed,fade));
            movement=photo_pending?0.f:Move(Fraction(elapsed,move));
            prompt_progress=Fade(Fraction(now-opened,fade));
        }
    }
    template<class M> bool HideInstruction(M& m,U32 layout) const {
        return panel && layout==m.Read(0x6b36f8+0x2c).value_or(0) &&
            m.Read(layout+0x3f4)==0xff && LayoutNamed(m,layout,"MessageWindow");
    }
    template<class M> void Begin(M& m,U32 layout,bool wide=false) {
        frames.emplace_back();
        if(pass!=3 || layout!=panel)return;
        std::vector<Write> writes;
        for(U32 node:native_controls) {
            auto flags=m.Read(node+0xd4);
            if(!flags || !helper.Stage(m,writes,node+0xd4,*flags&~1u))return;
        }
        const float s=poses[Photo].scale.load();
        // Native bottom-screen photo center is (160,100). Scale around its
        // center, place it above the native dialogue box and apply the entrance rise.
        const NativeInventory::Hook::Affine pose{s,0,0,s,200.f-160.f*s+poses[Photo].x.load(),
            80.f-100.f*s+poses[Photo].y.load()+TravelPixels*(1.f-movement)};
        std::vector<U32> nodes;
        if(!helper.Transform(m,empty,writes,nodes,pose))return;
        const auto empty_nodes=nodes.size();
        auto photo_pose=pose;
        const bool hd_photo=wide && PhotoCapture::layout.load()==layout;
        if(hd_photo) {
            photo_pose.xx=s*16.f/15.f;
            photo_pose.tx+=160.f*(s-photo_pose.xx);
        }
        if(!helper.Transform(m,photo,writes,nodes,photo_pose))return;
        if(hd_photo && !helper.PhotoBorder(m,nodes,writes))return;
        for(std::size_t i=0;i<nodes.size();++i) {
            const U32 node=nodes[i];
            const float fade=i>=empty_nodes && photo_pending?0.f:progress;
            const auto alpha=m.Read(node+0x134);
            if(!alpha || !helper.Stage(m,writes,node+0x134,std::bit_cast<U32>(std::bit_cast<float>(*alpha)*fade)))return;
        }
        for(auto w:writes)m.Write(w.address,w.after);
        frames.back()=std::move(writes);
    }
    template<class M> U32 Root(M& m,U32 layout,U32 content,U32 sp,bool wide) {
        auto& p=prompts.prompt;
        if(pass!=3 || layout!=panel || frames.empty() || frames.back().empty()) {
            p.scratch.frames.emplace_back();return content;
        }
        p.panel=panel;p.pass=3;
        p.native_alpha=std::bit_cast<float>(m.Read(all+0x134).value_or(0))*prompt_progress;
        std::array<ButtonPose,2> rows{};
        for(unsigned i=0;i<2;++i)rows[i]={poses[i+1].x.load(),poses[i+1].y.load(),poses[i+1].scale.load()};
        OcarinaPrompt::PairPrompt pair{{true,0,0,1,1,18},content,{"Confirm","Return"},{112,128}};
        pair.row_poses=&rows;
        pair.fractional=true;
        pair.backdrop_opacity=dimness.load()/100.f;
        auto root=p.Root(m,layout,sp,wide,nullptr,&pair);
        return root==layout+8?content:root;
    }
    template<class M> U32 End(M& m) {
        U32 sp=prompts.prompt.End(m);
        if(!frames.empty()) {
            for(auto i=frames.back().rbegin();i!=frames.back().rend();++i)m.Write(i->address,i->before);
            frames.pop_back();
        }
        return sp;
    }
private:
    using Buckets=NativeInventory::Hook::Buckets;
};
}
