// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/gear_menu.h"
#include "mm3d/region.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/textbox_indicator.h"
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <algorithm>
#include <optional>
#include <vector>
#include <cstdint>
namespace MM3D::DialogueScale {
using U32=std::uint32_t;
inline std::atomic<bool> fractional_text{false};
inline std::atomic<float> scale{1.f};
inline std::atomic<float> y_offset{0.f};
inline std::atomic<float> background_width{1.f};
inline std::atomic<float> indicator_x{0.f};
inline std::atomic<float> indicator_y{0.f};
inline std::atomic<float> item_scale{1.f}, item_x{0.f}, item_y{0.f};
constexpr U32 Before=0x161c9c,After=0x161ca4,BeforeSVC=0xfffffa,AfterSVC=0xfffffb;
constexpr U32 Advance=0x1d86f8,AdvanceSVC=0xfffaf0;
constexpr U32 NextPage=0x615218,NextPageSVC=0xfffaf1;
// The glyph writer stores S17 (1.0) in the corner-snap component for both
// faces and shadows. Color and spacing use separate descriptor components.
constexpr U32 GlyphSnap=0x144edc,GlyphSnapWord=0xedc78a34,GlyphSnapSVC=0xfffaf2;
constexpr U32 PromptSpriteSnap=0x1451f8,PromptSpriteWord=0xed870a34,PromptSpriteSVC=0xfffaf3;
// File plates draw their glyphs outside the gameplay message window.
inline bool FractionalFileGlyph(bool active) {
    return active && fractional_text.load(std::memory_order_relaxed) &&
           Region::active_title.load(std::memory_order_relaxed) == Region::Japan;
}
template<class Memory> bool GameplayGlyph(Memory& m,U32 pane) {
    const auto window=m.Read(0x6b3724);
    if(!window || *window<0x100000 || *window>0x3ffffb00 || (*window&3) ||
       pane<0x100000 || pane>0x3ffffec0 || (pane&3))return false;
    const auto geometry=m.Read(*window+0x364);
    return geometry && *geometry && m.Read(pane+0x28)==geometry;
}
inline U32 Instruction(U32 pc,U32 word) {
    if(pc==PromptSpriteSnap && word==PromptSpriteWord)return 0xef000000|PromptSpriteSVC;
    if(pc==GlyphSnap && word==GlyphSnapWord)return 0xef000000|GlyphSnapSVC;
    if(pc==NextPage && word==0xe1a00004) return 0xef000000|NextPageSVC;
    if(pc==Advance && word==0xe3a01000) return 0xef000000|AdvanceSVC;
    if(pc==Before && word==0xe2840008) return 0xef000000|BeforeSVC;
    if(pc==After && word==0xe28dd008) return 0xef000000|AfterSVC;
    return word;
}
template<class Memory> bool CodeMatches(Memory& m,U32 pc=Before) {
    // The native end-of-page callback already incremented the index and checked
    // it against the page count. This branch prepares another page of the same message.
    if(pc==PromptSpriteSnap)return m.Read(0x144f3c)==0xe1a06002 &&
        m.Read(0x1451f0)==0x1d9f0a11 && m.Read(0x1451f4)==0x0d9f0a11 &&
        m.Read(PromptSpriteSnap)==PromptSpriteWord && m.Read(PromptSpriteSnap+4)==0xeb0053c8 &&
        m.Read(0x14523c)==0x3f800000 && m.Read(0x145240)==0;
    if(pc==GlyphSnap)return m.Read(0x144cc4)==0xe1a06002 && m.Read(0x144dc4)==0xeddf8a56 &&
        m.Read(0x144f24)==0x3f800000 && m.Read(GlyphSnap)==GlyphSnapWord &&
        m.Read(GlyphSnap+4)==0xe28110c4 && m.Read(GlyphSnap+12)==0xeb00548d;
    if(pc==NextPage) return m.Read(NextPage-16)==0xe1520001 && m.Read(NextPage-12)==0xe4042404 &&
        m.Read(NextPage-8)==0xaa00000b && m.Read(NextPage-4)==0xe59413f4 &&
        m.Read(NextPage)==0xe1a00004 && m.Read(NextPage+4)==0xebeeefea;
    if(pc==Advance) return m.Read(Advance-12)==0xe12fff31 && m.Read(Advance-8)==0xe3500000 &&
        m.Read(Advance-4)==0x0a000013 && m.Read(Advance)==0xe3a01000 && m.Read(Advance+4)==0xe3a00001;
    return m.Read(Before)==std::optional<U32>(0xe2840008) &&
        m.Read(0x161ca0)==std::optional<U32>(0xeb0060ed) &&
        m.Read(After)==std::optional<U32>(0xe28dd008) &&
        m.Read(0x161ca8)==std::optional<U32>(0xecbd8b02);
}
template<class Memory> bool Name(Memory& m,U32 at,const char* expected) {
    if(at<0x100000 || at>0x3fffffc0) return false;
    for(unsigned i=0;i<48;++i) {
        auto word=m.Read((at+i)&~3u);if(!word) return false;
        const char c=char((*word>>(((at+i)&3)*8))&255);
        if(c!=expected[i]) return false;
        if(!c) return true;
    }
    return false;
}
struct Hook {
    struct Frame { U32 layout,widget=0,x=0,y=0,position_x=0,position_y=0,defaults=0,plate=0,plate_x=0,plate_flags=0,plate_defaults=0; TextboxIndicator::Draw indicator; };
    std::vector<Frame> frames;
    TextboxIndicator::State advance;
    std::vector<TextboxIndicator::RenderEdits> indicator_draws;
    template<class Memory> U32 Find(Memory& m,U32 node,const char* target,std::array<U32,64>& seen,unsigned& used,unsigned depth=0) {
        if(depth>32 || node<0x100000 || node>0x3ffffe00 || used>=seen.size()) return 0;
        for(unsigned i=0;i<used;++i) if(seen[i]==node) return 0;
        seen[used++]=node;
        auto name=m.Read(node+0x10);
        if(name && Name(m,*name,target)) return node;
        auto count=m.Read(node+0x18),list=m.Read(node+0x14);
        if(!count || !list || *count>32 || *list<0x100000 || *list>0x3ffffff0) return 0;
        for(U32 i=0;i<*count;++i) {
            auto child=m.Read(*list+i*4);
            if(child) { const U32 found=Find(m,*child,target,seen,used,depth+1); if(found) return found; }
        }
        return 0;
    }
    template<class Memory> void Begin(Memory& m,U32 layout,bool item_description=false,bool gear_description=false,const GearMenu::Pose* description_pose=nullptr,std::int64_t now=0) {
        const bool inventory_description=item_description || gear_description;
        item_description=inventory_description || description_pose!=nullptr;
        frames.push_back({layout}); auto& frame=frames.back();
        if(layout<0x100000 || layout>0x3ffffd00) return;
        auto cl=m.Read(layout+4);if(!cl || *cl<0x100000 || *cl>0x3fffffc0) return;
        auto name=m.Read(*cl+0x18);if(!name || !Name(m,*name,"MessageWindow")) return;
        // root_widget is embedded at +8; its only child is the composition's all group.
        const U32 root=layout+8;
        if(m.Read(root+0x18)!=std::optional<U32>(1)) return;
        auto list=m.Read(root+0x14);if(!list || *list<0x100000 || *list>0x3ffffff0) return;
        auto group=m.Read(*list);if(!group || *group<0x100000 || *group>0x3ffffe00) return;
        auto group_name=m.Read(*group+0x10);
        if(!group_name || !Name(m,*group_name,"all") || m.Read(*group+8)!=std::optional<U32>(root) ||
           m.Read(*group+0x18)!=std::optional<U32>(3)) return;
        auto x=m.Read(*group+0x98),y=m.Read(*group+0x9c),position_y=m.Read(*group+0x90),position_x=m.Read(*group+0x8c);
        auto flags=m.Read(*group+0xd4),defaults=m.Read(*group+0xd8);
        if(!x || !y || !position_y || !position_x || !flags || !defaults) return;
        const float sx=std::bit_cast<float>(*x),sy=std::bit_cast<float>(*y);
        const float configured=description_pose?description_pose->scale:item_description?item_scale.load():
            scale.load()*HudAdjustments::textbox_scale.load();
        if(!std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(configured)) return;
        const float py=std::bit_cast<float>(*position_y);
        const float offset=description_pose?description_pose->y:item_description?item_y.load():
            y_offset.load()+HudAdjustments::textbox_y.load();
        const float px=std::bit_cast<float>(*position_x),offset_x=description_pose?description_pose->x:item_description?item_x.load():0.f;
        if(!std::isfinite(py) || !std::isfinite(offset) || !std::isfinite(px) || !std::isfinite(offset_x)) return;
        const float translated_y=py+offset;
        const float translated_x=px+offset_x;
        const float factor=configured,nx=sx*factor,ny=sy*factor;
        frame.widget=*group;frame.x=*x;frame.y=*y;frame.defaults=*defaults;frame.position_y=*position_y;
        frame.position_x=*position_x;
        // The shared `all` group has front, text, and plate children. Stretch only
        // the plate branch so glyphs and wrapping retain their native geometry.
        const float configured_width=background_width.load();
        const float width=(std::isfinite(configured_width)?std::max(configured_width,.0001f):1.f);
        auto children=m.Read(*group+0x14);
        if(children && *children>=0x100000 && *children<=0x3ffffff0) {
            for(U32 i=0;i<3;++i) {
                auto child=m.Read(*children+i*4);
                if(!child || *child<0x100000 || *child>0x3ffffe00) continue;
                auto child_name=m.Read(*child+0x10);
                if(!child_name || !Name(m,*child_name,"plate")) continue;
                auto px=m.Read(*child+0x98),pf=m.Read(*child+0xd4),pd=m.Read(*child+0xd8);
                if(!px || !pf || !pd) break;
                const float psx=std::bit_cast<float>(*px);
                if(!std::isfinite(psx)) break;
                frame.plate=*child;frame.plate_x=*px;frame.plate_flags=*pf;frame.plate_defaults=*pd;
                const float npx=psx*width;
                m.Write(*child+0x98,std::bit_cast<U32>(npx));
                m.Write(*child+0xd4,*pf|0x800u);
                m.Write(*child+0xd8,(*pd&~0x800u)|(npx==1.f?0x800u:0));
                break;
            }
        }
        // Locate the native advance indicator by name; this is separate from
        // branchArrow, which is used for choice selection.
        std::array<U32,64> seen{}; unsigned used=0;
        const U32 indicator=Find(m,root,"waitIcon",seen,used);
        if(indicator && (inventory_description || !description_pose)) {
            used=0;
            const U32 artwork=Find(m,indicator,"e_waitIcon",seen,used);
            // Changing the selected item replaces the whole description. Only a
            // page advance within that description should replay its outgoing icon.
            if(inventory_description && advance.layout==layout && m.Read(layout+0x3f4)!=advance.message)
                advance={};
            advance.Prepare(m,frame.indicator,layout,indicator,artwork,now,indicator_x.load(),indicator_y.load(),
                            frame.plate,std::bit_cast<float>(frame.plate_x));
        }
        // old_pos is the render pose, already copied and animated by LayoutBase::calc.
        // Apply scale and an additive Y offset after native animation; wrapping stays native.
        m.Write(*group+0x90,std::bit_cast<U32>(translated_y));
        m.Write(*group+0x8c,std::bit_cast<U32>(translated_x));
        m.Write(*group+0x98,std::bit_cast<U32>(nx));m.Write(*group+0x9c,std::bit_cast<U32>(ny));
        m.Write(*group+0xd4,*flags|0x1b00);
        m.Write(*group+0xd8,(*defaults&~0x1b00u)|(translated_x==0.f?0x100u:0)|(translated_y==0.f?0x200u:0)|(nx==1.f?0x800u:0)|(ny==1.f?0x1000u:0));
    }
    template<class Memory> void End(Memory& m,U32 layout) {
        if(frames.empty()) return;
        const auto frame=frames.back();frames.pop_back();
        if(frame.layout!=layout || !frame.widget) return;
        m.Write(frame.widget+0x98,frame.x);m.Write(frame.widget+0x9c,frame.y);
        m.Write(frame.widget+0x90,frame.position_y);
        m.Write(frame.widget+0x8c,frame.position_x);
        m.Write(frame.widget+0xd8,frame.defaults);
        if(frame.plate) {
            m.Write(frame.plate+0x98,frame.plate_x);
            m.Write(frame.plate+0xd4,frame.plate_flags);
            m.Write(frame.plate+0xd8,frame.plate_defaults);
        }
        frame.indicator.Restore(m);
    }
};
}
