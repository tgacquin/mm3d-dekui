// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/hint_stone.h"
#include "mm3d/native_startup.h"
#include "mm3d/song_list.h"
#include "mm3d/widescreen.h"

// Draws the Sheikah Stone's bottom-screen menus on the top screen. Each menu keeps
// its native arrangement, so native D-pad navigation still matches what is shown.
namespace MM3D::HintMenu {
using namespace NativeInventory;
enum Part : unsigned { Menu, Text, Count };
inline constexpr std::array<const char*,Count> Labels{"Menu","Text box"};
// Menu: top-left corner. Text box: center. Both in 400x240 top-screen units.
// The back and page buttons are drawn to bleed off the native screen's left and
// bottom edges, so the default menu touches those edges of the 16:9 screen.
inline constexpr float WideMargin=(240.f*Widescreen::Aspect-400.f)*.5f;
inline float Margin() {return Widescreen::Active()?WideMargin:0.f;}
struct Options {
    std::array<GearMenu::Pose,Count> poses{{{-WideMargin,31.2f,.87f},{340,126,.6f}}};
};
inline std::array<GearMenu::AtomicPose,Count> poses;
inline void Apply(const Options& o) {
    for(unsigned i=0;i<Count;++i){poses[i].x=o.poses[i].x;poses[i].y=o.poses[i].y;poses[i].scale=o.poses[i].scale;}
}
// Relative to the plate's native width, so the box fits beside the menu.
constexpr float PlateWidth=.74f;
constexpr float RowX=6.f; // native resting x of every hint row

enum class Status : unsigned { Inactive, Routed, QueueRejected, LayoutRejected };
struct Hook {
    SongList::Hook helper;
    using Write=NativeInventory::Hook::Write;
    std::array<GearMenu::Pose,Count> frame{};
    U32 categories=0,hints=0,pass=~0u;
    U32 background=0,background_pass=0;
    bool covered=false; // the native bottom screen is faded to black
    float visibility=1; // the game's full-screen fade of the bottom screen
    bool visited=false; // a menu was shown since entering the stone
    float exit_visibility=1; // darkest level reached since the menu closed
    Status status=Status::Inactive;
    std::vector<U32> routed;
    std::vector<std::vector<Write>> frames;

    template<class M> static bool Owned(M& m,U32 layout) {
        for(const char* name:{"MenuHintMovie","MenuHintMovieHint","CursorHintMenu","HintPlate",
                              "CategoryPlate","HintUpdateIcon","HintCompIcon"})
            if(LayoutNamed(m,layout,name))return true;
        return false;
    }
    // Opacity of the native bottom screen's fade to black around a movie or picture.
    template<class M> float Cover(M& m) {
        const auto group=helper.Child(m,helper.Child(m,hints+8,"all"),"black_screen_g");
        const auto pane=helper.Child(m,group,"black_screen_pane");
        if(!pane||!(m.Read(group+0xd4).value_or(0)&m.Read(pane+0xd4).value_or(0)&1))return 0;
        const float alpha=std::min(std::bit_cast<float>(m.Read(group+0x134).value_or(0)),
                                   std::bit_cast<float>(m.Read(pane+0x134).value_or(0)));
        return std::isfinite(alpha)?std::clamp(alpha,0.f,1.f):0.f;
    }
    template<class M> bool FadeNodes(M& m,const std::vector<U32>& nodes,float opacity,std::vector<Write>& writes) {
        for(const U32 node:nodes) {
            const auto alpha=m.Read(node+0x134);if(!alpha)return false;
            if(!helper.helper.Stage(m,writes,node+0x134,std::bit_cast<U32>(std::bit_cast<float>(*alpha)*opacity)))return false;
        }
        return true;
    }
    // Entries come and go by sliding one native screen width (320) to the right.
    // That ends inside the wider screen, so lengthen the slide until a fully
    // displaced entry is past its edge. Resting entries stay put.
    template<class M> bool Stretch(M& m,U32 node,float slide,std::vector<Write>& writes) {
        if(!std::isfinite(slide)||slide<.5f)return true;
        const auto& p=frame[Menu];
        const float edge=400.f+Margin()+2.f;
        const float extra=slide/320.f*std::max(0.f,edge-(p.x+p.scale*320.f));
        std::vector<U32> seen;std::vector<Write> unused;
        if(!helper.helper.Transform(m,node,unused,seen,{1,0,0,1,0,0}))return false;
        for(auto& w:writes)
            if(w.address>=0xec&&std::find(seen.begin(),seen.end(),w.address-0xec)!=seen.end())
                w.after=std::bit_cast<U32>(std::bit_cast<float>(w.after)+extra);
        return true;
    }
    template<class M> bool StretchTiles(M& m,U32 layout,std::vector<Write>& writes) {
        struct Tile {const char *group,*child;float x;}; // native resting x
        constexpr std::array<Tile,11> tiles{{{"btn_3days_g",nullptr,0},{"btn_3days01_g",nullptr,0},{"btn_moon_g",nullptr,0},
            {"btn_swamp_g","btn_swamp_l",62},{"btn_swamp_t_g","btn_swamp_t_l",190},
            {"btn_mount_g","btn_mount_l",62},{"btn_mount_t_g","btn_mount_t_l",190},
            {"btn_sea_g","btn_sea_l",62},{"btn_sea_t_g","btn_sea_t_l",190},
            {"btn_valley_g","btn_valley_l",62},{"btn_valley_t_g","btn_valley_t_l",190}}};
        const auto all=helper.Child(m,layout+8,"all");
        for(const auto& tile:tiles) {
            const auto group=helper.Child(m,all,tile.group),node=tile.child?helper.Child(m,group,tile.child):group;
            if(!node)continue;
            const auto x=m.Read(node+0xec);
            if(!x||!Stretch(m,group,std::bit_cast<float>(*x)-tile.x,writes))return false;
        }
        return true;
    }
    // Game state 8 is JokerHintMovie: everything shown inside a Sheikah Stone.
    template<class M> static bool HintState(M& m) {
        const U32 ui=m.Read(0x72f5c0).value_or(0);if(!Pointer(ui,0x170))return false;
        const U32 game=m.Read(ui+0x16c).value_or(0);
        return Pointer(game,0x140)&&(m.Read(game+0x13c).value_or(0)>>8&255)==8;
    }
    template<class M> bool PrepareBackground(M& m,std::vector<Write>& writes) {
        // Fill the width and center the native 320x240 pattern below the title bar.
        const float margin=Margin(),scale=(400.f+2*margin)/320.f,opacity=(1-(hints?Cover(m):0.f))*visibility;
        std::vector<U32> seen;
        return helper.helper.Transform(m,background+8,writes,seen,
                   {scale,0,0,scale,-margin,133.f-120.f*scale})&&
               (opacity>=1||FadeNodes(m,seen,opacity,writes));
    }
    // Move the bottom screen's pattern behind everything the hint menu shows on top.
    template<class M> void RouteBackground(M& m,U32 manager) {
        background=0;
        if(!HintStone::restored.load()||!Pointer(manager,0x24))return;
        constexpr std::array<U32,3> passes{0,1,3};
        std::array<U32,5> queues{};std::array<NativeInventory::Hook::Buckets,5> buckets;
        for(unsigned i=0;i<5;++i) {
            const auto queue=m.Read(manager+8+4*(i<3?passes[i]:i+1));
            if(!queue||std::find(queues.begin(),queues.begin()+i,*queue)!=queues.begin()+i||
               !helper.helper.ReadQueue(m,*queue,buckets[i]))return;
            queues[i]=*queue;
        }
        U32 pattern=0;bool movie=false;
        for(auto& bucket:buckets[3])for(U32 layout:bucket)if(LayoutNamed(m,layout,"CommonBottomBg"))pattern=layout;
        for(auto& bucket:buckets[4])for(U32 layout:bucket)movie|=LayoutNamed(m,layout,"MenuHintMoviePlay");
        // The pictures' layout has a black base. Draw just above it while it shows,
        // otherwise just below the title bar and text box.
        struct Place {unsigned queue,bucket,index;};
        std::optional<Place> base,front;bool hint_screen=HintState(m);
        for(unsigned q=0;q<3;++q)for(unsigned b=0;b<16;++b)for(unsigned i=0;i<buckets[q][b].size();++i) {
            const U32 layout=buckets[q][b][i];
            if(layout==pattern)return;
            if(LayoutNamed(m,layout,"UpHintMenu")) {
                hint_screen=true;
                const auto all=helper.Child(m,layout+8,"all"),black=helper.Child(m,all,"black_screen_base00");
                if(black&&(m.Read(all+0xd4).value_or(0)&m.Read(black+0xd4).value_or(0)&1)&&
                   std::bit_cast<float>(m.Read(black+0x134).value_or(0))>0)base=Place{q,b,i+1};
            }
            if(!front&&(LayoutNamed(m,layout,"SubMenuTitle")||LayoutNamed(m,layout,"MessageWindow")))front=Place{q,b,i};
        }
        const bool menu=status==Status::Routed;
        if(menu)covered=hints&&Cover(m)>=.99f;
        else if(!hint_screen)covered=false;
        // The game drops its cover for the last frames inside the stone, after the
        // fade out. Once the menu has gone and the fade began, never brighten again.
        if(menu||!hint_screen){visited=menu;exit_visibility=1;}
        else if(visited) {
            if(visibility>exit_visibility)visibility=0;
            exit_visibility=visibility;
        }
        // The pattern fades in before the title bar and menu arrive, outlasts them
        // when leaving, and stays while the menus change places.
        const auto place=base?base:front?front:std::optional<Place>{{2,0,0}};
        if(!pattern||movie||covered||(!menu&&!hint_screen))return;
        auto& target=buckets[place->queue][place->bucket];if(target.size()>=32)return;
        background=pattern;std::vector<Write> probe;
        if(!PrepareBackground(m,probe)){background=0;return;}
        for(auto& bucket:buckets[3])std::erase(bucket,pattern);
        target.insert(target.begin()+place->index,pattern);
        for(unsigned q:{place->queue,3u})WriteQueue(m,queues[q],buckets[q]);
        background_pass=passes[place->queue];
    }
    template<class M> static void WriteQueue(M& m,U32 queue,const NativeInventory::Hook::Buckets& buckets) {
        U32 total=0;
        for(unsigned p=0;p<16;++p) {
            const auto& bucket=buckets[p];
            for(unsigned i=0;i<bucket.size();++i)m.Write(queue+4+p*0x80+i*4,bucket[i]);
            m.Write(queue+0x804+p*4,static_cast<U32>(bucket.size()));total+=static_cast<U32>(bucket.size());
        }
        m.Write(queue+0x844,total);
    }
    template<class M> bool PrepareMenu(M& m,U32 layout,std::vector<Write>& writes) {
        const float cover=hints?Cover(m):0.f;
        // That black screen hid only the bottom screen. Here it would hide the movie.
        if(cover>=.99f)return helper.Hide(m,layout+8,writes);
        const auto& p=frame[Menu];std::vector<U32> seen;
        if(!helper.helper.Transform(m,layout+8,writes,seen,{p.scale,0,0,p.scale,p.x,p.y}))return false;
        // Fade the menu itself instead of drawing the bottom screen's black covers.
        const float opacity=(1-cover)*visibility;
        if(opacity<1&&!FadeNodes(m,seen,opacity,writes))return false;
        if(layout==categories)return StretchTiles(m,layout,writes);
        if(layout!=hints)return true;
        const auto all=helper.Child(m,layout+8,"all");if(!all)return false;
        if(cover>0)
            if(const auto black=helper.Child(m,all,"black_screen_g");!black||!helper.Hide(m,black,writes))return false;
        // The neighboring pages wait just outside the native 240-line screen.
        // Scaling would reveal them, so drop rows the native screen would clip.
        for(const char* name:{"page_top_g","page_middle_g","page_under_g"}) {
            const auto page=helper.Child(m,all,name);if(!page)return false;
            const auto list=m.Read(page+0x14),count=m.Read(page+0x18);
            if(!list||!count||*count>16||!Pointer(*list,*count*4))return false;
            for(unsigned i=0;i<*count;++i) {
                const auto row=m.Read(*list+4*i);if(!row||!Pointer(*row,0x140))return false;
                const auto bits=m.Read(*row+0xfc);if(!bits)return false;
                const float y=std::bit_cast<float>(*bits);
                if(y>=239.f||y<=-39.f){if(!helper.Hide(m,*row,writes))return false;continue;}
                const auto world=m.Read(*row+0xec);
                if(!world||!Stretch(m,*row,std::bit_cast<float>(*world)-RowX,writes))return false;
            }
        }
        return true;
    }
    template<class M> void Pass(M& m,U32 manager,U32 screen) {
        pass=screen;if(screen!=4)return;
        visibility=HintStone::restored.load()?NativeStartup::BottomVisibility(m):1.f;
        RouteMenus(m,manager);
        if(status==Status::Routed||status==Status::Inactive)RouteBackground(m,manager);
        else background=0;
    }
    template<class M> void RouteMenus(M& m,U32 manager) {
        categories=hints=0;routed.clear();status=Status::Inactive;
        if(!HintStone::restored.load()||!Pointer(manager,0x24))return;
        const auto bottom=m.Read(manager+28),top=m.Read(manager+20);
        NativeInventory::Hook::Buckets from,to;
        if(!bottom||!top||*bottom==*top||!helper.helper.ReadQueue(m,*bottom,from))return;
        std::vector<U32> moved;
        U32 map=0,list=0;
        for(auto& bucket:from)for(auto layout:bucket) {
            if(!Owned(m,layout)||std::find(moved.begin(),moved.end(),layout)!=moved.end())continue;
            moved.push_back(layout);
            if(LayoutNamed(m,layout,"MenuHintMovie"))map=layout;
            if(LayoutNamed(m,layout,"MenuHintMovieHint"))list=layout;
        }
        if(!map&&!list)return;
        status=Status::QueueRejected;
        if(!helper.helper.ReadQueue(m,*top,to)||to[15].size()+moved.size()>32)return;
        for(auto& bucket:to)for(auto layout:bucket)
            if(std::find(moved.begin(),moved.end(),layout)!=moved.end())return;
        for(unsigned i=0;i<Count;++i) {
            frame[i]={poses[i].x.load(),poses[i].y.load(),poses[i].scale.load()};
            if(!std::isfinite(frame[i].x)||!std::isfinite(frame[i].y)||!std::isfinite(frame[i].scale)||
               frame[i].scale<.1f||frame[i].scale>2.f)return;
        }
        if(!Widescreen::Active()){frame[Menu].x+=WideMargin;frame[Text].x-=6.f;} // 400 units wide
        categories=map;hints=list;
        // Check every tree before changing either queue.
        for(auto layout:moved) {
            std::vector<Write> probe;
            if(!PrepareMenu(m,layout,probe)){categories=hints=0;status=Status::LayoutRejected;return;}
        }
        for(auto& bucket:from)std::erase_if(bucket,[&](U32 layout){
            return std::find(moved.begin(),moved.end(),layout)!=moved.end();});
        to[15].insert(to[15].end(),moved.begin(),moved.end());
        WriteQueue(m,*bottom,from);WriteQueue(m,*top,to);
        routed=std::move(moved);status=Status::Routed;
    }
    // Offset which centers the shared text box beside the current menu.
    template<class M> std::optional<GearMenu::Pose> TextPose(M& m,U32 layout) {
        if(status!=Status::Routed||!LayoutNamed(m,layout,"MessageWindow"))return {};
        // The window is positioned by its root; its inner groups are centered on zero.
        const U32 root=layout+8;
        auto x=m.Read(root+0x8c),y=m.Read(root+0x90);
        if(!x.value_or(0)&&!y.value_or(0)){x=m.Read(root+0x3c);y=m.Read(root+0x40);}
        if(!x||!y)return {};
        const float px=std::bit_cast<float>(*x),py=std::bit_cast<float>(*y);
        if(!std::isfinite(px)||!std::isfinite(py))return {};
        const auto& p=frame[Text];
        return GearMenu::Pose{p.x-px,p.y-py,p.scale};
    }
    template<class M> void Begin(M& m,U32 layout) {
        frames.emplace_back();
        std::vector<Write> writes;
        if(background&&layout==background&&pass==background_pass){if(!PrepareBackground(m,writes))return;}
        else if(status!=Status::Routed||pass!=3||std::find(routed.begin(),routed.end(),layout)==routed.end()||
                !PrepareMenu(m,layout,writes))return;
        for(auto w:writes)m.Write(w.address,w.after);
        frames.back()=std::move(writes);
    }
    template<class M> void End(M& m) {
        if(frames.empty())return;
        for(auto i=frames.back().rbegin();i!=frames.back().rend();++i)m.Write(i->address,i->before);
        frames.pop_back();
    }
};
}
