#include "mm3d/notebook_portrait.h"
#include "mm3d/notebook_popups.h"
#include "mm3d/cursor_interpolation.h"
#include "mm3d/shop_cursor.h"
// Focused guest-memory checks: clang++ -std=c++20 -Isrc tools/mm3d/native_inventory_check.cpp -o /tmp/inventory-check
#include <cassert>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include "mm3d/native_inventory.h"
#include "mm3d/minimap_parchment.h"
#include "mm3d/camera_live.h"
#include "mm3d/camera_distance.h"
#include "mm3d/item_preview.h"
#include "mm3d/native_notebook.h"
#include "mm3d/native_file_select.h"
#include "mm3d/native_menu_rate.h"
#include "mm3d/file_select_input.h"
#include "mm3d/game_controls.h"
#include "mm3d/file_select_prompt.h"
#include "mm3d/show_pictograph.h"
#include "mm3d/ocarina_prompt.h"
#include "mm3d/items_map_prompt.h"
#include "mm3d/menu_help.h"
#include "mm3d/menu_tabs.h"
#include "mm3d/menu_sound.h"
#include "mm3d/cpu_interpolation_capture.h"
#include "mm3d/world_map_prompt.h"
#include "mm3d/magic_border.h"
#include "mm3d/minigame_hud.h"
#include "mm3d/song_list.h"
#include "mm3d/double_time.h"
#include "mm3d/song_reset.h"
#include "mm3d/hud_buttons.h"
#include "mm3d/hud_item_background.h"
#include "mm3d/item_numbers.h"
#include "mm3d/pause_icon_focus.h"
#include "mm3d/pause_cursor_layers.h"
#include "mm3d/widescreen_probe.h"
#include "mm3d/banners.h"
#include "mm3d/song_effect.h"
#include "mm3d/dungeon_map.h"
#include "mm3d/inventory_shadow.h"
#include "mm3d/submenu_header.h"
#include "mm3d/message_layout.h"
#include "mm3d/native_item_present.h"
#include "mm3d/inventory_navigation.h"
#include "mm3d/native_startup.h"
using namespace MM3D::NativeInventory;
struct Memory {
    std::unordered_map<U32,U32> words;
    U32 next=0x1000000;
    U32 outline_sheet=0;
    bool HasNameOutline(U32 at) const {return at && at==outline_sheet;}
    std::optional<U32> Read(U32 p) { auto i=words.find(p);return i==words.end()?std::nullopt:std::optional<U32>(i->second); }
    void Write(U32 p,U32 v) { assert(words.contains(p));words[p]=v; }
    U32 Alloc(U32 size) { U32 p=next;next+=(size+3)&~3u;for(U32 i=p;i<next;i+=4)words[i]=0;return p; }
    U32 String(const char* s) {
        const auto n=std::char_traits<char>::length(s)+1;U32 p=Alloc(n);
        for(unsigned i=0;i<n;++i) words[p+(i&~3u)]|=U32(static_cast<unsigned char>(s[i]))<<((i&3)*8);
        return p;
    }
    void WidgetAt(U32 p,const char* name,float px=0,float py=0) {
        words[p+0x10]=String(name);words[p+0x24]=0xffff;words[p+0xd4]=15;
        for(U32 i=0;i<3;++i) words[p+0xe0+i*16+i*4]=std::bit_cast<U32>(1.f);
        words[p+0xec]=std::bit_cast<U32>(px);words[p+0xfc]=std::bit_cast<U32>(py);
    }
    U32 Widget(const char* name,float px=0,float py=0) { auto p=Alloc(0x140);WidgetAt(p,name,px,py);return p; }
    U32 Layout(const char* name,float px=0,float py=0,U32 size=0x200) {
        auto p=Alloc(size),resource=Alloc(0x20);words[p+4]=resource;words[resource+0x18]=String(name);
        WidgetAt(p+8,"root",px,py);
        words[p+0x44]=std::bit_cast<U32>(px);words[p+0x48]=std::bit_cast<U32>(py);return p;
    }
    void Children(U32 p,const std::vector<U32>& nodes) {
        auto list=Alloc(nodes.size()*4);words[p+0x14]=list;words[p+0x18]=nodes.size();
        for(unsigned i=0;i<nodes.size();++i) words[list+i*4]=nodes[i];
    }
    U32 Brown(U32 layout) {
        auto all=Widget("all"),left=Widget("common_bottom_bg_pane0"),right=Widget("common_bottom_bg_pane1");
        Children(layout+8,{all});Children(all,{left,right});
        for(U32 node:{left,right})for(U32 off:{0x128u,0x12cu,0x130u,0x134u})words[node+off]=std::bit_cast<U32>(1.f);
        return right;
    }
    void Queue(U32 p,const std::vector<U32>& nodes) {
        for(unsigned i=0;i<nodes.size();++i)words[p+4+0x80+i*4]=nodes[i];
        words[p+0x808]=nodes.size();words[p+0x844]=nodes.size();
    }
};
void PauseIconChecks() {
    namespace F=MM3D::PauseIconFocus;
    namespace R=MM3D::NativeMenuRate;
    const auto old_scene=R::scene.load();const float old_time=F::seconds.load();
    for(auto scene:{R::Scene::Items,R::Scene::Masks,R::Scene::Gear}) {
        Memory m;Hook inv;F::Hook focus;
        const bool gear=scene==R::Scene::Gear;
        R::scene=scene;F::seconds=.1f;
        const U32 page=m.Alloc(0x200),button=m.Layout("ItemIconButton"),icon=m.Layout("ItemIcon");
        m.words[0x72f5c4]=page;m.words[button+0x1c0]=icon;
        const U32 all=m.Widget("all"),sprite=m.Widget("item_icon"),pane=m.Widget("item_icon_pane",51,80);
        const U32 geo=m.Alloc(0x7c);m.words[pane+0x28]=geo;m.words[geo+4]=6;
        const auto set=[&](U32 addr,float v){m.words[addr]=std::bit_cast<U32>(v);};
        set(geo+0x14,-21);set(geo+0x18,-21);set(geo+0x20,42);set(geo+0x24,42);
        m.Children(icon+8,{all});m.Children(all,{sprite});m.Children(sprite,{pane});
        if(gear) {
            inv.gear_page=page;inv.panel=m.Layout("MenuCollect");
            m.words[page+0x194]=2;m.words[page+0x134]=button;
        } else {
            inv.inventory_owner=page;inv.icons[0]=button;inv.panel=m.Layout(scene==R::Scene::Masks?"MenuMask":"MenuItem");
            inv.grid_columns=scene==R::Scene::Masks?6:5;
            m.words[page+0x9c]=2u<<24;
            set(pane+0xe0,1.2f);set(pane+0xf4,1.2f);
        }
        const auto draw=[&](int time,float expected,bool panel_draw=false) {
            const auto before=m.words;inv.frames.emplace_back();
            focus.Draw(m,inv,gear||panel_draw?inv.panel:button,time);
            assert(std::abs(std::bit_cast<float>(m.words.at(pane+0xe0))-expected)<.0001f);
            assert(m.words.at(pane+0xec)==before.at(pane+0xec));
            inv.End(m);assert(m.words==before);
        };
        const float growth=gear?8.f/42:.2f;
        if(gear)m.words[page+0x194]=1;else m.words[page+0x9c]=1u<<24;
        draw(0,1+growth,true);
        if(gear)m.words[page+0x194]=2;else m.words[page+0x9c]=2u<<24;
        draw(50000,1+growth);draw(100000,1+growth);
        if(gear)m.words[page+0x194]=2|(1<<8);
        else m.words[page+0x18]=1;
        set(pane+0xe0,1);set(pane+0xf4,1);
        draw(100000,1+growth);draw(150000,1+growth*.5f);
        if(gear)m.words[page+0x194]=2;
        else m.words[page+0x18]=0;
        draw(150000,1+growth*.5f);draw(200000,1+growth*.75f);
        draw(0,1+growth);F::seconds=0;draw(100000,1);
    }
    R::scene=old_scene;F::seconds=old_time;
}
void PauseTabSwitchFocusChecks() {
    namespace F=MM3D::PauseIconFocus;
    namespace R=MM3D::NativeMenuRate;
    const auto previous_scene=R::scene.load();
    const float previous_duration=F::seconds.exchange(.1f);
    Memory m;
    Hook inv;
    F::Hook focus;
    for(bool masks:{true,false}) {
        const auto current=masks?R::Scene::Masks:R::Scene::Items;
        const U32 page=m.Alloc(0x200);
        const unsigned columns=masks?6:5;
        m.Write(page+0xc0,m.Layout(masks?"MenuMask":"MenuItem"));
        for(unsigned i=0;i<columns*4;++i)
            m.Write(page+0xd0+4*i,m.Layout("ItemIconButton"));
        for(unsigned i=0;i<4;++i)
            m.Write(page+0x2c+4*i,m.Layout("ItemIconButton"));
        inv.Capture(m,page);
        assert(inv.inventory_owner==page);
        m.words[0x72f5c4]=page;
        for(unsigned row=0;row<4;++row) for(unsigned col:{0u,1u,columns}) {
            const unsigned selected=col==columns?24+row:row*columns+col;
            m.Write(page+0x18,(row<<8)|col);
            m.Write(page+0x9c,1u<<24);
            R::scene=masks?R::Scene::Items:R::Scene::Masks;
            inv.frames.emplace_back();
            focus.Draw(m,inv,inv.panel,0);
            assert(focus.selected==selected);
            m.Write(page+0x9c,2u<<24);
            R::scene=current;
            focus.Draw(m,inv,selected<24?inv.icons[selected]:inv.bar_icons[row],16000);
            for(unsigned i=0;i<F::Hook::Slots;++i)
                assert(focus.transitions[i].Amount(16000,.1f)==float(i==selected));
            inv.End(m);
        }
    }
    R::scene=previous_scene;
    F::seconds=previous_duration;
}
void EquipFlashChecks() {
    namespace Rate=MM3D::NativeMenuRate;
    const auto saved=Rate::scene.load();
    Memory m;Hook hook;
    const U32 button=m.Layout("ItemIconButton"),icon=m.Layout("ItemIcon"),all=m.Widget("all");
    const U32 effect=m.Widget("effect_icon"),pane=m.Widget("effect_icon_pane",78,44);
    m.Children(icon+8,{all});m.Children(all,{effect});m.Children(effect,{pane});
    const U32 player=m.Alloc(0x18),clip=m.Alloc(0x18),tracks=m.Alloc(12);
    m.words[icon+0x1b0]=player;m.words[button+0x1c0]=icon;
    m.words[icon+0x1c4]=m.words[player+12]=clip;m.words[player+8]=1;
    m.words[clip+12]=8;m.words[clip+16]=tracks;m.words[clip+20]=3;
    const auto set=[&](U32 at,float v){m.words[at]=std::bit_cast<U32>(v);};
    const auto get=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
    const std::array<unsigned,3> props{3,4,18};
    const auto value=[](unsigned prop,float frame) {
        return prop==18?std::max(0.f,std::min({frame*.5f,1.f,(8.f-frame)/3})):
                        1.f+std::min(frame,5.f)*.1f;
    };
    for(unsigned n=0;n<3;++n) {
        const U32 wrapper=m.Alloc(8),data=m.Alloc(48);
        m.words[tracks+4*n]=wrapper;m.words[wrapper+4]=data;m.words[data]=7|(props[n]<<16);
        m.words[data+4]=2u<<16;m.words[data+8]=8;
        for(unsigned i=0;i<=8;++i)set(data+12+4*i,value(props[n],i));
    }
    hook.inventory_page=true;hook.bar_icons[2]=button;
    set(all+0x134,.75f);set(pane+0xd0,.8f);
    for(auto scene:{Rate::Scene::Items,Rate::Scene::Masks,Rate::Scene::Gear}) {
        Rate::scene=scene;
        for(int hz:{30,60,120})for(int tick=0;tick<=8*hz/30;++tick) {
            const float t=tick*30.f/hz,k=std::floor(t);
            set(player+16,t);set(pane+0xe0,2*value(3,k));set(pane+0xf4,3*value(4,k));
            set(effect+0x134,.75f*value(18,k));set(pane+0x134,get(effect+0x134)*.8f);
            const auto before=m.words;
            hook.Begin(m,button);
            const float sample=Rate::Inventory(scene)?t:k;
            assert(std::abs(get(pane+0xe0)-2*value(3,sample))<.00001f);
            assert(std::abs(get(pane+0xf4)-3*value(4,sample))<.00001f);
            assert(std::abs(get(effect+0x134)-.75f*value(18,sample))<.00001f);
            assert(std::abs(get(pane+0x134)-.6f*value(18,sample))<.00001f);
            assert(get(pane+0xec)==78 && get(pane+0xfc)==44);
            hook.End(m);assert(m.words==before);
        }
    }
    Rate::scene=saved;
}
void EmptyButtonOpacityChecks() {
    constexpr const char* groups[]{"icon_item_x_g","icon_item_y_g","icon_item_1_g","icon_item_2_g"};
    constexpr const char* bases[]{"icon_x_base","icon_y_base","icon_1_base","icon_2_base"};
    constexpr const char* items[]{"icon_x_btn","icon_y_btn","icon_c_btn01","icon_c_btn03"};
    constexpr const char* labels[]{"disp_x_pane","disp_y_pane","disp_1_pane","disp_2_pane"};
    constexpr float disabled=128.f/255.f;
    Memory m;
    MM3D::HudItemBackground::Hook hook;
    const auto layout=m.Layout("HudItemIconSet"),all=m.Widget("all");
    m.Children(layout+8,{all});
    std::vector<U32> slots;
    std::array<U32,4> circles{},glyphs{};
    for(unsigned i=0;i<4;++i) {
        const auto slot=m.Widget(groups[i]),base=m.Widget(bases[i]),embedded=m.Layout("ItemIconBase");
        slots.push_back(slot);
        circles[i]=m.Widget("bb00_ybtn");
        glyphs[i]=m.Widget(labels[i]);
        m.Children(slot,{m.Widget(items[i]),glyphs[i],base});
        m.words[base+0x20]=embedded;
        m.Children(embedded+8,{circles[i]});
    }
    m.Children(all,slots);
    for(unsigned empty=0;empty<4;++empty)for(float fade:{0.f,.375f,1.f}) {
        // Y, X, I, II. Zero is a real item ID.
        m.words[0x775328]=empty==1?0xff000000u:0;
        m.words[0x77532c]=empty==0?0xffu:empty==2?0xff00u:empty==3?0xff0000u:0;
        const auto alpha=[&](U32 pane,float value){m.words[pane+0x134]=std::bit_cast<U32>(value);};
        alpha(all,fade);
        const unsigned blocked=(empty+1)%4;
        for(unsigned i=0;i<4;++i) {
            const float value=i==blocked?fade*disabled:fade;
            alpha(slots[i],value);alpha(glyphs[i],value);alpha(circles[i],value);
        }
        const auto before=m.words;
        hook.Root(m,layout,layout+8,0);
        hook.Root(m,layout,layout+8,0); // nested layout should not compound the fade
        for(unsigned i=0;i<4;++i)for(auto node:{slots[i],glyphs[i],circles[i]}) {
            const float expected=(i==empty||i==blocked)?fade*disabled:fade;
            assert(std::abs(std::bit_cast<float>(*m.Read(node+0x134))-expected)<.00001f);
        }
        hook.scratch.End(m);hook.scratch.End(m);assert(m.words==before);
    }
}
void ItemLabelOrderChecks() {
    namespace H=MM3D::HudAdjustments;
    Memory m;MM3D::HudItemBackground::Hook hook;
    const auto layout=m.Layout("HudItemIconSet"),all=m.Widget("all");
    m.Children(layout+8,{all});
    const auto group=m.Widget("icon_item_2_g"),item=m.Widget("icon_c_btn03");
    const auto glyph=m.Widget("disp_2_pane"),base=m.Widget("icon_2_base");
    m.Children(all,{group});m.Children(group,{item,glyph,base});
    m.words[glyph+0x10c]=std::bit_cast<U32>(-3.f);
    const auto before=m.words;const auto list=m.words.at(group+0x14);
    const bool original=H::mirror_item_buttons.load();
    for(bool mirror:{false,true}) {
        H::mirror_item_buttons=mirror;
        hook.Root(m,layout,layout+8,0);
        assert(m.words.at(list)==glyph && m.words.at(list+4)==item && m.words.at(list+8)==base);
        assert(std::bit_cast<float>(m.words.at(glyph+0x10c))==3.f);
        hook.scratch.End(m);assert(before==m.words);
    }
    H::mirror_item_buttons=original;
}
void ItemNumberChecks() {
    using namespace MM3D;
    CounterFont::Ammo defaults;
    const auto saved=CounterFont::GetAmmo();
    const bool fonts=HDFont::enabled.exchange(true);
    defaults.hud_spacing=-4.7f;
    for (unsigned screen=0; screen<8; ++screen) {
        Memory m;
        ItemNumbers::Hook hook;
        const bool gear=screen==2;
        const bool b_button=screen==7, embedded=screen>=3 && !b_button, masks=screen>=5;
        const bool menu=screen!=0 && !b_button;
        const U32 layout=m.Layout(b_button?"Hud":embedded?(masks?"MenuMask":"MenuItem"):
                                  gear?"MenuCollect":screen?"ItemIconButton":"Hud2");
        const U32 all=m.Widget("all"), group=m.Widget(gear?"left_base_g":"icon_number");
        if (gear) {m.Children(layout+8,{all});m.Children(all,{group});}
        else {
            const U32 icon=m.Layout("ItemIcon"), instance=m.Widget(b_button?"a_action_icon_l":"item_icon_l");
            m.words[instance+0x20]=icon;
            const U32 icon_all=m.Widget("all");
            m.Children(icon+8,{icon_all});m.Children(icon_all,{group});
            if (b_button) {
                const U32 buttons=m.Widget("action_button_g"), b=m.Widget("b_action_button");
                const U32 action=m.Layout("BActionIcon"), item=m.Widget("a_action_icon");
                m.Children(layout+8,{all});m.Children(all,{buttons});m.Children(buttons,{b});
                m.words[b+0x20]=action;m.Children(action+8,{item});m.Children(item,{instance});
            } else if (embedded) {
                const U32 slot=m.Widget("slot"), button=m.Layout("ItemIconButton");
                m.Children(button+8,{instance});m.words[slot+0x20]=button;
                m.Children(layout+8,{all});
                if (screen%2) {
                    const U32 grid=m.Widget(masks?"mask_set_pos_g":"item_set_pos_g");
                    m.Children(all,{grid});m.Children(grid,{slot});
                } else {
                    const U32 strip=m.Widget("right_item_set_l"), bar=m.Layout("ItemIconSet2");
                    m.Children(all,{strip});m.words[strip+0x20]=bar;m.Children(bar+8,{slot});
                }
            } else if (screen) m.Children(layout+8,{instance});
            else {
                const U32 buttons=m.Widget("item_button_g");
                m.Children(layout+8,{all});m.Children(all,{buttons});m.Children(buttons,{instance});
            }
        }
        const U32 ten=m.Widget(gear?"f_tickets_rank10":"rank_ten");
        const U32 one=m.Widget(gear?"f_tickets_rank1":"rank_a");
        const U32 a=m.Widget(gear?"f_tickets_rank10_pane":"rank_ten_pane",50,70);
        const U32 b=m.Widget(gear?"f_tickets_rank1_pane":"rank_a_pane",59,70);
        m.Children(group,{ten,one});m.Children(ten,{a});m.Children(one,{b});
        for(U32 pane:{a,b}) {
            const U32 geo=m.Alloc(0x7c);m.words[pane+0x28]=geo;m.words[geo+4]=6;
            m.words[pane+0x12c]=std::bit_cast<U32>(1.f); // green at capacity
            m.words[pane+0x134]=std::bit_cast<U32>(.5f);
            m.words[geo+0x30]=std::bit_cast<U32>(11.f/128);
            m.words[geo+0x34]=std::bit_cast<U32>(12.f/128);
        }
        const auto f=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
        for(bool pair:{false,true}) {
            m.words[ten+0xd4]=pair?15:14;
            const auto& style=defaults;CounterFont::Apply(style);
            const auto before=m.words;const auto pose=menu?style.menu:style.hud;
            const bool overrides=HDFont::custom_overrides.exchange(true);
            hook.Begin(m,layout,screen==1,true);
            assert(m.words==before);
            hook.scratch.End(m);
            HDFont::custom_overrides=false;
            hook.Begin(m,layout,screen==1,true);
            assert(m.words!=before);
            hook.scratch.End(m);
            HDFont::custom_overrides=overrides;
            hook.Begin(m,layout,screen==1);
            assert(m.words.at(one+0x18)==1);
            assert(std::abs(f(b+0xec)+11*pose.scale-(70+pose.x))<.0001f);
            if(pair)assert(std::abs(f(b+0xec)-f(a+0xec)-(12+(menu?style.spacing:style.hud_spacing))*pose.scale)<.0001f);
            else assert(f(a+0xe0)==1);
            assert(f(b+0x134)==.5f && f(b+0x128)==0 && f(b+0x12c)==1);
            assert(m.words.at(ten+0x18)==1);
            hook.scratch.End(m);assert(m.words==before);
        }
        for (bool enable_pass : {false, true}) {
            auto style = defaults;
            style.fishing_pass_enabled = enable_pass;
            style.enabled = !enable_pass;
            CounterFont::Apply(style);
            const auto before = m.words;
            hook.Begin(m, layout, screen == 1);
            assert((m.words != before) == (gear ? enable_pass : !enable_pass));
            hook.scratch.End(m);
            assert(m.words == before);
        }
        m.words[one+0xd4]=m.words[ten+0xd4]=14;
        const auto before=m.words;
        hook.Begin(m,layout,screen==1);assert(m.words==before);
        hook.scratch.End(m);
    }
    HDFont::enabled=fonts;CounterFont::Apply(saved);
}
void OpeningLayerChecks() {
    for(std::string_view name:{"MenuItem","MenuMask","MenuCollect"}) {
        Memory m;Hook inv;
        const U32 page=m.Alloc(0x200),panel=m.Layout(name.data()),cursor=m.Layout("CursorItemCollect");
        const U32 all=m.Widget("all"),grid=m.Widget(name=="MenuMask"?"mask_set_pos_g":"item_set_pos_g");
        std::array<U32,4> frames{};
        unsigned i=0;
        for(auto label:{"set_frame3_g","set_frame2_g","set_frame1_g","set_frame0_g"})frames[i++]=m.Widget(label);
        m.Children(panel+8,{all});m.Children(all,{frames[0],frames[1],frames[2],frames[3],grid});
        inv.panel=panel;inv.gear=name=="MenuCollect";inv.inventory_page=!inv.gear;
        inv.inventory_owner=page;inv.cursors[0]=cursor;inv.pass=3;m.words[0x72f5c4]=page;
        for(U32 phase:{1u,2u}) {
            m.Write(page+0x9c,phase<<24);
            for(U32 layout:{panel,cursor}) {
                const auto before=m.words;inv.frames.emplace_back();
                MM3D::PauseCursorLayers::OrderEquippedFrames(m,inv,layout);
                if(phase==1 && !inv.gear && layout==panel) {
                    const U32 list=*m.Read(all+0x14);
                    assert(m.Read(list)==grid);
                    for(unsigned j=0;j<4;++j)assert(m.Read(list+4*(j+1))==frames[j]);
                } else assert(m.words==before);
                inv.End(m);assert(m.words==before);
            }
        }
    }
}

void NotebookEventCardFocusChecks() {
    namespace N=MM3D::NativeNotebook;
    using MM3D::NotebookPortrait::IsCell;
    for(int row=0;row<5;++row) {
        for(int col=0;col<16;++col) {
            assert(IsCell(32.f*col,346.f+32*row+.001f,32,32)==(row>0 || col>=8));
        }
    }
    assert(!IsCell(32,377,32,32) && !IsCell(33,378,32,32) && !IsCell(32,378,16,32));
    Memory m;N::Hook notebook;
    const U32 up=m.Layout("UpQuestlist"),row=m.Layout("QuestPlate"),all=m.Widget("all");
    const U32 category=m.Widget("category_color_sheet_g"),title=m.Widget("e_quest_title_g");
    const U32 small=m.Widget("quest_plate_default"),large=m.Widget("quest_plate_selected");
    const U32 normal_face=m.Widget("quest_plate_def_pane"),selected_face=m.Widget("quest_plate_sel_pane");
    const U32 seal=m.Widget("char_seal"),portrait=m.Widget("char_seal_pane");
    m.Children(row+8,{all});m.Children(all,{small,large,title,category,seal});m.Children(seal,{portrait});
    m.Children(small,{normal_face});m.Children(large,{selected_face});
    const auto geometry=[&](U32 face,float left,float width) {
        const U32 geo=m.Alloc(0x7c);m.words[face+0x28]=geo;
        m.words[geo+0x14]=std::bit_cast<U32>(left);m.words[geo+0x20]=std::bit_cast<U32>(width);
    };
    geometry(normal_face,-146,316);geometry(selected_face,-170,344);
    const auto atlas=[&](U32 pane,float u,float du) {
        const U32 geo=m.words.at(pane+0x28);
        m.Write(geo+4,6);m.Write(geo+0x28,std::bit_cast<U32>(u/512));m.Write(geo+0x30,std::bit_cast<U32>(du/512));
    };
    atlas(normal_face,0,316);atlas(selected_face,0,344);
    const U32 cursor=m.Layout("CursorQuestPlate"),cursor_all=m.Widget("all");
    const U32 base=m.Widget("cursor_quest_base_g"),pulse=m.Widget("cursor_quest_anim_g");
    m.Children(cursor+8,{cursor_all});m.Children(cursor_all,{base,pulse});
    m.words[pulse+0x134]=std::bit_cast<U32>(.4f);
    std::array<std::array<U32,3>,2> strips{};
    for(unsigned i=0;i<strips.size();++i) {
        for(unsigned j=0;j<3;++j) {
            const auto name=std::string(i?"cursor_quest_anim00_pane0":"cursor_quest_pane0")+char('0'+j);
            strips[i][j]=m.Widget(name.c_str());
        }
        m.Children(i?pulse:base,{strips[i][0],strips[i][1],strips[i][2]});
        geometry(strips[i][0],-176,32);atlas(strips[i][0],448,32);
        geometry(strips[i][1],-144,292);
    }
    notebook.list.resize(14);notebook.list[0]=up;notebook.list[1]=row;notebook.list.back()=cursor;
    const U32 lettering=m.Widget("e_quest_title_pane");
    const U32 scrolling_copy=m.Widget("e_quest_title_pane");
    m.Write(lettering+4,row);
    m.Write(scrolling_copy+4,row);
    assert(notebook.EventCardGlyph(m,lettering) && notebook.EventCardGlyph(m,scrolling_copy));
    m.Write(scrolling_copy+4,cursor);
    assert(!notebook.EventCardGlyph(m,scrolling_copy));
    notebook.schedule=true;
    assert(!notebook.EventCardGlyph(m,lettering));
    notebook.schedule=false;
    notebook.pass=2;notebook.active=true;notebook.frame[0]={0,0,1};m.words[row+0x178]=5;
    const auto old_sampling=MM3D::HudSampling::active.load();
    for(auto mode:{MM3D::HudSampling::Mode::Nearest,MM3D::HudSampling::Mode::Linear,MM3D::HudSampling::Mode::GameDefault}) {
        MM3D::HudSampling::active=mode;
        const float inset=mode==MM3D::HudSampling::Mode::Nearest?0.f:.5f;
        for(auto layout:{row,cursor}) {
            const auto before=m.words;notebook.Begin(m,layout);
            const auto check=[&](U32 pane,float start,float width) {
                const U32 geo=m.words.at(pane+0x28);
                assert(std::bit_cast<float>(m.words.at(geo+0x28))*512==start+inset);
                assert(std::bit_cast<float>(m.words.at(geo+0x30))*512==width-inset);
            };
            if(layout==row){check(normal_face,0,316);check(selected_face,0,344);}
            else for(auto strip:strips)check(strip[0],448,32);
            notebook.End(m);assert(before==m.words);
        }
    }
    MM3D::HudSampling::active=old_sampling;
    const float old=N::event_focus_seconds.exchange(.1f);
    const auto step=[&](bool selected,int time,float amount) {
        m.words[large+0xd4]=selected?15:14;
        m.words[portrait+0xec]=std::bit_cast<U32>(selected?167.f:170.f);
        ++notebook.event_pass;notebook.TrackEventCards(m,time);
        assert(std::abs(notebook.event_cards[0].amount-amount)<.0001f);
        const auto before=m.words;
        notebook.Begin(m,row);
        const U32 face=selected?selected_face:normal_face;
        const float scale=std::bit_cast<float>(m.words[face+0xe0]);
        const float x=std::bit_cast<float>(m.words[face+0xec]);
        assert(std::abs(scale*(selected?344.f:316.f)-std::lerp(316.f,344.f,amount))<.001f);
        assert(std::abs(x+scale*(selected?-170.f:-146.f)-std::lerp(-146.f,-170.f,amount))<.001f);
        const float portrait_x=std::bit_cast<float>(m.words.at(portrait+0xec));
        assert(std::abs(portrait_x-(170.f-3.f*amount))<.001f);
        assert(m.words[category+0xe0]==before.at(category+0xe0));
        assert(m.words[category+0xec]==before.at(category+0xec));
        notebook.End(m);assert(m.words==before);
        // Both cursor layers must have the same moving seams as the card at
        // every list scale, including after changing direction mid-transition.
        notebook.frame[0]={17,5,.75f};
        notebook.Begin(m,cursor);
        for(const auto& strip:strips) {
            const auto x=[&](unsigned part,float local) {
                return std::bit_cast<float>(m.words[strip[part]+0xec])+
                       local*std::bit_cast<float>(m.words[strip[part]+0xe0]);
            };
            const float rest=selected?1.f-amount:0.f;
            assert(std::abs(x(0,-144)-(17+.75f*(-144+24*rest)))<.001f);
            assert(std::abs(x(1,-144)-x(0,-144))<.001f);
            assert(std::abs(x(2,148)-(17+.75f*(148-4*rest)))<.001f);
            assert(std::abs(x(1,148)-x(2,148))<.001f);
            assert(std::abs(x(0,-144)-x(0,-176)-24.f)<.001f);
        }
        assert(m.words[pulse+0x134]==before.at(pulse+0x134));
        notebook.End(m);assert(m.words==before);
        notebook.frame[0]={0,0,1};
    };
    step(true,0,1);step(false,20000,1);step(false,70000,.5f);
    step(true,70000,.5f);step(true,120000,.75f);
    m.words[row+0x178]=7;step(false,130000,0); // Recycled for a different event.
    step(true,150000,0);step(true,250000,1);
    N::event_focus_seconds=old;
}
void ScheduleMotionChecks() {
    namespace S=MM3D::ScheduleRows;
    Memory m;S::Hook h;const U32 owner=m.Alloc(0x800),up=m.Layout("UpSchedule"),panel=m.Layout("MenuSchedule");
    const U32 frame=m.Layout("CursorScheFrame",0,339),pointer=m.Layout("CursorPointer",0,359);
    m.Write(owner+0x38,up);m.Write(owner+0x44,panel);m.Write(owner+0x508,frame);m.Write(owner+0x514,pointer);
    h.owner=owner;h.layout=up;h.total=12;
    const auto bits=[](float v){return std::bit_cast<U32>(v);};
    const auto f=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
    std::array<U32,8> rows{},portraits{},stamps{};
    for(unsigned i=0;i<8;++i) {
        rows[i]=m.Widget("slot",0,59+40*i);m.Write(owner+0x4d8+4*i,rows[i]);
        const U32 g=m.Alloc(0x7c);m.Write(rows[i]+0x28,g);m.Write(g+4,6);m.Write(g+0x24,bits(40));
        m.Write(g+0x34,bits(.25f));m.Write(rows[i]+0x120,bits(1));m.Write(rows[i]+0x134,bits(1));
        const U32 seal=m.Widget("char_seal",21,79+40*i),face=m.Widget("face",21,79+40*i);
        const U32 artwork=m.Layout("portrait"),geo=m.Alloc(0x7c);
        m.Children(rows[i],{seal});m.Write(seal+0x20,artwork);m.Children(artwork+8,{face});
        m.Write(face+0x28,geo);m.Write(geo+4,6);m.Write(geo+0x24,bits(32));m.Write(geo+0x18,bits(-16));
        m.Write(face+0x134,bits(.8f));portraits[i]=face;
        stamps[i]=m.Widget("stamp",33,89+40*i);
        const U32 stamp_geo=m.Alloc(0x7c);
        m.Write(stamp_geo+4,6);m.Write(stamp_geo+0x18,bits(-6));m.Write(stamp_geo+0x24,bits(12));
        m.Write(owner+0x570+4*i,stamps[i]);m.Write(stamps[i]+0x28,stamp_geo);m.Write(stamps[i]+0x134,bits(.75f));
    }
    S::smooth_scroll=true;S::scroll_seconds=.1f;
    m.Write(owner+0x10,7u<<8);h.TrackScroll(m,panel,1,0);assert(!h.scroll.offset);
    h.scroll.BeforeBind(m,owner,up,0,1,12);assert(h.scroll.leaving.size()==1);
    h.first=1;m.Write(owner+0x10,8u<<8);h.TrackScroll(m,panel,2,10000);assert(h.scroll.offset==1);
    const auto fade=[&](unsigned entering,float expected) {
        const auto before=m.words;std::vector<Hook::Write> writes;h.Slide(m,up,writes);
        for(unsigned i=0;i<portraits.size();++i) {
            const bool at_pinned_edge=h.scroll.offset>0?i==6:i==1;
            const float amount=i==entering?expected/.8f:(at_pinned_edge?1.f-std::abs(h.scroll.offset):1.f);
            assert(std::abs(f(portraits[i]+0x134)-.8f*amount)<.0001f);
            const float stamp_fraction=at_pinned_edge && h.scroll.offset==.5f?0.f:amount;
            assert(std::abs(f(stamps[i]+0x134)-.75f*std::min(stamp_fraction,amount))<.0001f);
            assert(f(rows[i]+0x134)==1.f);
        }
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
        assert(before==m.words);
    };
    fade(7,0.f);
    h.TrackScroll(m,panel,3,60000);assert(h.scroll.offset==.5f);
    fade(7,.6f);
    for(U32 submitted:{up,pointer,frame}) {
        const auto before=m.words;std::vector<Hook::Write> writes;h.Slide(m,submitted,writes);
        if(submitted==up) {
            assert(f(rows[2]+0xfc)==159.f && f(rows[7]+0xf4)==1.f && f(rows[7]+0x120)==1.f);
            assert(f(rows[6]+0xfc)+40*f(rows[6]+0xf4)==339.f);
            assert(f(rows[7]+0xfc)+40*f(rows[7]+0xf4)==379.f);
        } else assert(m.words.at(submitted+8+0xfc)==before.at(submitted+8+0xfc));
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
        assert(before==m.words);
    }
    const auto sp=(m.Alloc(0x6000)+0x6000)&~7u;const auto before=m.words;
    MM3D::NotebookPrompt::Hook scratch;scratch.frames.emplace_back();
    const auto root=h.scroll.DrawEdge(m,scratch.frames.back(),up+8,sp,h.focus);assert(root!=up+8);
    const auto list=m.words.at(root+0x14);
    const auto stamp=m.words.at(list+4),outgoing=m.words.at(list+8);
    assert(f(stamp+0x134)==.375f);
    assert(f(outgoing+0xfc)==59.f && f(outgoing+0xf4)==.5f && f(outgoing+0x124)==.125f);
    assert(scratch.End(m)==sp && before==m.words);
    h.first=0;m.Write(owner+0x10,7u<<8);h.TrackScroll(m,panel,4,60000);
    assert(h.scroll.offset==-.5f);
    h.scroll.window.selection=h.first;
    fade(0,0.f);
    {
        const auto original=m.words;std::vector<Hook::Write> writes;h.Slide(m,up,writes);
        assert(f(rows[0]+0xfc)==59.f && f(rows[0]+0xf4)==1.f && f(rows[0]+0x120)==1.f);
        assert(f(rows[1]+0xfc)==99.f && f(rows[1]+0xf4)==.5f);
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
        assert(original==m.words);
    }
    h.TrackScroll(m,panel,5,160000);assert(!h.scroll.offset && h.scroll.leaving.empty());
    m.Write(owner+0x10,(7u<<8)|3);h.TrackScroll(m,panel,6,165000);assert(!h.scroll.offset);
    S::smooth_scroll=false;h.first=1;h.TrackScroll(m,panel,7,170000);assert(!h.scroll.offset);
    S::smooth_scroll=true;S::scroll_seconds=0;h.TrackScroll(m,panel,8,175000);assert(!h.scroll.offset);
    S::scroll_seconds=.1f;h.TrackScroll(m,panel,9,180000);
    // The pending first row may commit after the selection has already advanced.
    h.first=2;h.TrackScroll(m,panel,10,185000);assert(h.scroll.offset==1.f);
    S::enlarge_selected=true;
    for(bool moving:{true,false}) {
        if(!moving){S::smooth_scroll=false;h.TrackScroll(m,panel,11,190000);}
        for(U32 day:{0u,1u}) {
            m.Write(owner+0x10,(7u<<8)|day);
            for(U32 submitted:{up,frame,pointer}) {
                const auto before=m.words;std::vector<Hook::Write> writes;h.Slide(m,submitted,writes);
                if(submitted==up) {
                    assert(f(rows[5]+0xf4)==1.125f && f(rows[5]+0xe0)==1.f);
                    assert(f(portraits[5]+0xe0)==1.125f && f(portraits[5]+0xf4)==1.125f);
                    assert(f(portraits[5]+0xec)==21 && f(portraits[5]+0xfc)==281.5f+(moving?40:0));
                    assert(f(rows[4]+0xfc)==219+(moving?40:0) && f(rows[6]+0xfc)==304+(moving?40:0));
                } else {
                    assert(f(submitted+8+0xf4)==1.125f && f(submitted+8+0xe0)==(day==0?1.125f:1.f));
                }
                for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
                assert(before==m.words);
            }
        }
    }
    // The native alarm is a separate widget. Its day/time X and pulsing
    // alpha survive scrolling and a signed row above the window can slide out.
    const U32 marker=m.Widget("chat_seal",96,0),glow=m.Widget("chat_seal_pane",96,0),geo=m.Alloc(0x7c);
    m.Children(marker,{glow});m.Write(owner+0x5b0,marker);m.Write(glow+0x28,geo);
    m.Write(geo+4,6);m.Write(geo+0x18,bits(-12));m.Write(geo+0x24,bits(24));m.Write(glow+0x134,bits(.6f));
    S::smooth_scroll=true;
    h.first=2;h.scroll.window.layout=up;h.scroll.window.first=2;h.scroll.window.selection=7;
    const auto alarm=[&](int row,float offset,float expected_y,bool visible) {
        const float native_y=79.f+row*40;
        m.Write(marker+0xfc,bits(native_y));m.Write(glow+0xfc,bits(native_y));
        assert(h.PlaceAlarm(owner,h.first,h.first+row,true));
        h.scroll.offset=offset;
        const auto before=m.words;std::vector<Hook::Write> writes;
        h.DrawAlarm(m,up,true,writes);
        const bool shown=(m.words.at(marker+0xd4)&m.words.at(glow+0xd4)&1)!=0;
        assert(shown==visible && (!shown || std::abs(f(glow+0xfc)-expected_y)<.001f));
        assert(f(glow+0xec)==96 && f(glow+0x134)==.6f);
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
        assert(before==m.words);
    };
    alarm(5,.5f,301.5f,true);alarm(6,-.5f,304.f,true);
    S::enlarge_selected=false;
    alarm(2,.5f,179.f,true);alarm(2,-.5f,139.f,true);
    alarm(8,0,0,false);alarm(-1,0,0,false);
    alarm(-1,.5f,65.f,true);alarm(8,-.5f,373.f,true);
    assert(!h.PlaceAlarm(owner,h.first,h.first-1,false));
    // A barely visible outgoing stamp at either edge must fade even after
    // its timed entrance has finished. The selected cursor remains opaque.
    S::enlarge_selected=false;h.first=1;h.scroll.window.first=1;
    for(bool top:{false,true}) {
        h.scroll.window.selection=top?2:7;
        h.scroll.offset=top?-.975f:.975f;
        const unsigned row=top?0:7;
        const auto original=m.words;std::vector<Hook::Write> writes;
        h.Slide(m,up,writes);
        assert(f(stamps[row]+0x134)<=.75f*.025f+.0001f);
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
        assert(original==m.words);
    }
    // Compare the actual Schedule drawing with Event Notes' focus curve,
    // including an interrupted reversal and a zero-duration edit.
    S::enlarge_selected=true;S::smooth_scroll=false;
    h.first=0;h.total=4;h.scroll={};
    MM3D::NativeNotebook::EventCardFocus event[2];
    std::uint64_t pass=0;
    const auto focus=[&](unsigned selection,int time,float duration) {
        ++pass;m.Write(owner+0x10,selection<<8);
        h.focus.Track(up,h.total,selection,pass,time,duration);
        for(unsigned i=0;i<2;++i)event[i].Update(rows[i],i,i==selection,pass,time,duration);
        const auto original=m.words;std::vector<Hook::Write> writes;h.Slide(m,up,writes);
        for(unsigned i=0;i<2;++i) {
            const float scale=1.f+S::SelectedGrowth*event[i].amount;
            assert(std::abs(f(rows[i]+0xf4)-scale)<.00001f);
            assert(std::abs(f(portraits[i]+0xe0)-scale)<.00001f);
        }
        assert(std::abs(f(rows[1]+0xfc)-99.f-5.f*event[0].amount)<.0001f);
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
        assert(original==m.words);
        writes.clear();h.Slide(m,frame,writes);
        assert(std::abs(f(frame+8+0xf4)-(1+S::SelectedGrowth*event[selection].amount))<.00001f);
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
        assert(original==m.words);
    };
    focus(0,0,.2f);focus(1,10000,.2f);focus(1,60000,.2f);
    focus(0,60000,.2f);focus(0,160000,.2f);focus(0,260000,.2f);focus(1,270000,0.f);
    S::enlarge_selected=false;S::smooth_scroll=true;
}
void BannerClockMotionChecks() {
    namespace H=MM3D::SubmenuHeader;
    Memory m;H::ClockMotion motion;Hook draw;
    const auto path=[&](U32 root,std::initializer_list<const char*> names) {
        for(const char* name:names){const U32 child=m.Widget(name);m.Children(root,{child});root=child;}return root;
    };
    const U32 header=m.Layout("SubMenuTitle"),grid=m.Layout("UpSchedule"),detail=m.Layout("MenuSchedule");
    const U32 pane=path(header+8,{"all","time_g","icon_noon_night","icon_noon_night_pane"});
    const U32 geo=m.Alloc(0x7c);m.Write(pane+0x28,geo);m.Write(geo+4,6);
    const auto bits=[](float v){return std::bit_cast<U32>(v);};
    m.Write(pane+0xec,bits(10));m.Write(pane+0xfc,bits(20));m.Write(geo+0x14,bits(-12));
    m.Write(geo+0x20,bits(24));m.Write(geo+0x24,bits(24));m.Write(geo+0x28,bits(400.f/512));
    m.Write(geo+0x30,bits(24.f/512));m.Write(geo+0x34,bits(24.f/128));
    H::ConfigureClock({true,true,15.f,4.f,6.f});
    const auto check=[&](U32 layout,std::int64_t now,float degrees) {
        const auto before=m.words;draw.frames.emplace_back();motion.Draw(m,draw,layout,now);
        const auto f=[&](U32 off){return std::bit_cast<float>(m.words.at(pane+off));};
        const float angle=degrees*.01745329252f;
        assert(std::abs(f(0xf0)-std::sin(angle))<.0001f && std::abs(f(0xe0)-std::cos(angle))<.0001f);
        const bool moon=f(0x118)!=0,filtered=m.words.at(geo+0x2c)!=0;
        const float ratio=filtered?24.f/23.f:1.f;
        const float x=(moon?.75f:0.f)*ratio,y=12.f+(moon?2.f:1.f)*ratio;
        assert(std::abs(f(0xec)+x*f(0xe0)+y*f(0xe4)-(10+x))<.001f);
        assert(std::abs(f(0xfc)+x*f(0xf0)+y*f(0xf4)-(20+y))<.001f);
        draw.End(m);assert(before==m.words);
    };
    check(header,0,0);check(header,1000000,90);check(grid,1000000,0);check(detail,1000000,0);
    m.Write(geo+0x28,bits(400.5f/512));m.Write(geo+0x2c,bits(.5f/128));
    m.Write(geo+0x30,bits(23.f/512));m.Write(geo+0x34,bits(23.f/128));
    check(header,2000000,180);check(header,3000000,270);check(header,4000000,0);
    m.Write(pane+0x118,bits(24.f/512));
    check(header,1000000,0);check(header,2500000,4);check(header,4000000,0);
    check(header,5500000,-4);check(header,7000000,0);
    const U32 hud=m.Layout("Hud");
    const U32 group=path(hud+8,{"all","timer_g","game_timer_g","disp_time_g","switch_disp_g"});
    const U32 icon=m.Widget("icon_sun_moon"),digits=m.Widget("digits");
    m.Children(group,{icon,digits});
    const U32 sprite=path(icon,{"icon_sun_moon_pane"});
    const U32 quad=m.Alloc(0x38);
    m.Write(sprite+0x28,quad);m.Write(quad+4,6);
    m.Write(quad+0x14,bits(84));m.Write(quad+0x18,bits(216));
    m.Write(quad+0x20,bits(13));m.Write(quad+0x24,bits(13));
    m.Write(quad+0x28,bits(72.f/512));m.Write(quad+0x2c,bits(40.f/256));
    m.Write(quad+0x30,bits(13.f/512));m.Write(quad+0x34,bits(13.f/256));
    m.Write(sprite+0xe0,bits(.8f));m.Write(sprite+0xf4,bits(.8f));
    m.Write(sprite+0xec,bits(-15));m.Write(sprite+0xfc,bits(8));
    const auto check_hud=[&](std::int64_t now,float degrees,float dx=0.f,float dy=0.f) {
        const auto before=m.words;draw.frames.emplace_back();motion.Draw(m,draw,hud,now);
        const auto f=[&](U32 offset){return std::bit_cast<float>(m.words.at(sprite+offset));};
        const float angle=degrees*.01745329252f;
        assert(std::abs(f(0xf0)-.8f*std::sin(angle))<.0001f && std::abs(f(0xe0)-.8f*std::cos(angle))<.0001f);
        const float x=90.5f+dx,y=222.5f+dy;
        assert(std::abs(f(0xec)+x*f(0xe0)+y*f(0xe4)-(-15+x*.8f))<.001f);
        assert(std::abs(f(0xfc)+x*f(0xf0)+y*f(0xf4)-(8+y*.8f))<.001f);
        for(const auto& w:draw.frames.back())assert(w.address>=sprite+0xe0 && w.address<=sprite+0xfc);
        draw.End(m);assert(before==m.words);
    };
    check_hud(0,0);check_hud(1000000,0);
    H::editor_sun_angle=1.570796327f;
    check_hud(2000000,90);
    m.Write(sprite+0x124,bits(16.f/256));
    check_hud(3000000,0); // Picking the sun at night leaves a disabled moon still.
    m.Write(sprite+0x124,bits(0));
    H::editor_sun_angle=-1.f;
    check_hud(4000000,0);
    MM3D::HudAdjustments::animate_clock=true;
    check_hud(5000000,0);check(header,8500000,4);check_hud(6000000,90);
    MM3D::HudAdjustments::sun_pivot_x=-.45f;
    MM3D::HudAdjustments::sun_pivot_y=.25f;
    check_hud(7000000,180,-.45f,.25f);
    m.Write(sprite+0x124,bits(16.f/256));
    check_hud(6000000,0);check_hud(7500000,4);check_hud(10500000,-4);
    MM3D::HudAdjustments::animate_clock=false;
    check_hud(11000000,0);
    MM3D::HudAdjustments::sun_pivot_x=0;MM3D::HudAdjustments::sun_pivot_y=0;
    // The song changes angular speed mid-turn on both clocks.
    MM3D::HudAdjustments::animate_clock=true;
    m.Write(sprite+0x124,bits(0));m.Write(pane+0x118,bits(0));
    m.words[MM3D::FastTime::ExtraTimeSpeed]=0;
    check_hud(0,0);check(header,0,0);
    check_hud(1000000,90);check(header,1000000,90);
    m.Write(MM3D::FastTime::ExtraTimeSpeed,0xffffffffu);
    check_hud(2000000,135);check(header,2000000,135);
    m.Write(MM3D::FastTime::ExtraTimeSpeed,0);
    check_hud(3000000,225);check(header,3000000,225);
    // A six-second moon cycle now takes twelve seconds, with the same tilt.
    m.Write(sprite+0x124,bits(16.f/256));m.Write(pane+0x118,bits(24.f/512));
    m.Write(MM3D::FastTime::ExtraTimeSpeed,0xffffffffu);
    check_hud(3000000,0);check(header,3000000,0);
    check_hud(6000000,4);check(header,6000000,4);
    check_hud(12000000,-4);check(header,12000000,-4);
    m.Write(MM3D::FastTime::ExtraTimeSpeed,0);
    check_hud(13500000,0);check(header,13500000,0);
    MM3D::HudAdjustments::animate_clock=false;
    H::ConfigureClock({});check(header,8500000,0);
}
void NotebookEventScrollChecks() {
    namespace R=MM3D::NotebookRows;
    Memory m;MM3D::NativeNotebook::Hook notebook;
    const U32 owner=m.Alloc(0x800),up=m.Layout("UpQuestlist"),cursor=m.Layout("CursorQuestPlate",212,165);
    const U32 entries=m.Alloc(28),arrow=m.Widget("direct_down",400,150);
    m.Write(owner+0x34,up);m.Write(owner+0x68,entries);m.Write(owner+0x70,14u<<24);
    notebook.list={up};notebook.notebook_owner=owner;notebook.active=true;
    auto& rows=notebook.row_window;rows.layout=up;rows.observed_owner=owner;rows.full_nine=true;
    constexpr std::array<unsigned,9> order{7,5,3,1,0,2,4,6,8};
    std::vector<U32> children{arrow};
    std::array<U32,9> colors{};
    for(unsigned i=0;i<order.size();++i) {
        const U32 slot=m.Widget("slot",212,51+i*38),row=m.Layout(i==2?"QuestCategoryPlate":"QuestPlate",212,51+i*38);
        rows.anchors[i]=slot;m.Write(owner+0x138+4*order[i],slot);m.Write(slot+0x20,row);
        const U32 geo=m.Alloc(0x7c);m.Write(row+8+0x28,geo);m.Write(geo+4,6);m.Write(row+8+0x134,std::bit_cast<U32>(1.f));
        if(i!=2) {
            const U32 sheet=m.Widget(R::EventColorPane,212,51+i*38),geometry=m.Alloc(0x7c);
            m.Write(sheet+0x28,geometry);m.Write(geometry+4,4);m.Write(sheet+0x134,std::bit_cast<U32>(.8f));
            m.Write(geometry+0x18,std::bit_cast<U32>(-19.f));m.Write(geometry+0x24,std::bit_cast<U32>(38.f));
            m.Write(geometry+0x3c,std::bit_cast<U32>(i?.7f:.25f));m.Children(row+8,{sheet});colors[i]=sheet;
            m.Write(row+0x154,m.words.at(row+8+0x14));m.Write(row+0x158,1);
        }
        children.push_back(slot);notebook.list.push_back(row);
    }
    notebook.list.push_back(cursor);m.Children(up+8,children);
    const bool enabled=R::smooth_scroll.exchange(true),expanded=R::enabled.exchange(true);
    const float duration=R::scroll_seconds.exchange(.1f);
    const auto state=[&](int first,int selected){m.Write(owner+0x254,(selected<<8)|(first&255));};
    const auto track=[&](int time,float expected) {
        ++notebook.event_pass;notebook.TrackEventScroll(m,time);
        assert(std::abs(rows.scroll.offset-expected)<.0001f);
    };
    const auto draw=[&](U32 layout,U32 node,float expected) {
        std::vector<Hook::Write> writes;const auto before=m.words;
        notebook.frames.emplace_back();notebook.SlideEventRows(m,layout,writes);
        assert(std::abs(std::bit_cast<float>(m.words[node+0xfc])-expected)<.001f);
        assert(m.words[arrow+0xfc]==before.at(arrow+0xfc));
        for(auto sheet:colors)if(sheet)assert(m.words[sheet+0x134]==before.at(sheet+0x134));
        notebook.frames.back()=std::move(writes);notebook.End(m);assert(m.words==before);
    };
    state(-2,1);track(0,0);state(-1,2);track(10000,0); // Padding, same visible rows.
    state(0,4);track(20000,0);state(1,5);
    rows.scroll.BeforeBind(m,owner,{},{});assert(rows.scroll.leaving.size()==1);
    track(30000,1);track(80000,.5f);
    draw(cursor,cursor+8,184);draw(up,rows.anchors[0],70);draw(notebook.list[1],notebook.list[1]+8,70);
    MM3D::NotebookPrompt::Hook scratch;scratch.frames.emplace_back();
    const U32 stack=m.Alloc(0x10000)+0xc000;
    const auto before=m.words;
    const U32 root=rows.scroll.DrawLeaving(m,scratch.frames.back(),up+8,stack);
    assert(root!=up+8);
    const U32 ghost=m.words[m.words[root+0x14]+4];
    assert(std::bit_cast<float>(m.words[ghost+0xfc])==32.f);
    assert(std::bit_cast<float>(m.words[ghost+0x134])==.5f);
    const U32 backing=m.words[m.words[root+0x14]+8];
    assert(std::bit_cast<float>(m.words[backing+0x134])==.8f);
    assert(std::bit_cast<float>(m.words[m.words[backing+0x28]+0x3c])==.25f);
    const float backing_y=std::bit_cast<float>(m.words[backing+0xfc]);
    const float backing_sy=std::bit_cast<float>(m.words[backing+0xf4]);
    assert(std::abs(backing_y+19.f*backing_sy-51.f)<.0001f);
    scratch.End(m);assert(before==m.words);
    notebook.pass=2;
    for(float scale:{.625f,.7f,1.15f}) {
        notebook.frame[0]={8,3.75f,scale};
        const auto original=m.words;
        notebook.Begin(m,up);
        const auto read=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
        const auto edge=[&](U32 sheet,float side){return read(sheet+0xfc)+side*19.f*read(sheet+0xf4);};
        const float shared=edge(colors[0],1.f);
        assert(std::abs(shared-edge(colors[1],-1.f))<.0001f && std::abs(shared-std::round(shared))<.0001f);
        const U32 wrapper=notebook.PromptRoot(m,up,stack);
        assert(wrapper!=up+8);
        const U32 departing=m.words.at(m.words.at(wrapper+0x14)+8);
        assert(std::abs(edge(departing,1.f)-edge(colors[0],-1.f))<.0001f);
        assert(notebook.prompt_hook.End(m)==stack);
        notebook.End(m);assert(m.words==original);
        notebook.Begin(m,notebook.list[1]);
        assert(std::abs(edge(colors[0],1.f)-shared)<.0001f);
        notebook.End(m);assert(m.words==original);
    }
    state(3,7);track(80000,2.5f);track(130000,1.25f); // Held down past a heading.
    state(2,6);track(130000,.25f);track(230000,0); // Reverse mid-slide.
    state(3,7);track(240000,1);R::smooth_scroll=false;track(250000,0);
    R::smooth_scroll=true;track(260000,0);R::scroll_seconds=0;state(4,8);track(270000,0);
    R::scroll_seconds=.1f;state(1,5);track(280000,0);
    state(2,6);++notebook.event_pass;track(290000,0); // Reopening starts settled.
    R::enabled=false;state(0,4);track(300000,0);
    state(1,5);track(310000,1);track(360000,.5f);draw(cursor,cursor+8,184);
    R::scroll_seconds=duration;R::smooth_scroll=enabled;R::enabled=expanded;
}
void NotebookCloseStartChecks() {
    namespace R=MM3D::NotebookRows;
    Memory m;const U32 clip=m.Alloc(0x18);
    assert(R::Instruction(R::CloseStartPC,R::CloseStartWord)==(0xef000000u|R::CloseStartSVC));
    for(bool fast:{false,true}) {
        R::immediate_event_exit=fast;
        for(std::string_view name:{"out_up_questlist_anim","in_up_questlist_anim","out_update_anim"}) {
            m.Write(clip+8,m.String(name.data()));
            const float start=std::bit_cast<float>(R::CloseStartFrame(m,clip,0));
            assert(start==(fast && name=="out_up_questlist_anim"?2.f:0.f));
            assert(R::CloseStartFrame(m,clip,std::bit_cast<U32>(1.f))==std::bit_cast<U32>(1.f));
            if(name=="out_up_questlist_anim") {
                const R::Hook::RowTransition exit{false,start+.5f};
                assert((exit.Offset(0,10,300.f)<0)==fast && exit.Offset(9,10,300.f)==0.f);
            }
        }
    }
    R::immediate_event_exit=false;
}

void OpeningCursorChecks() {
    for(bool masks:{false,true}) {
        Memory m;Hook hook;
        const U32 page=m.Alloc(0x200),cursor=m.Layout("CursorItemCollect",212,51);
        hook.inventory_owner=page;hook.panel=m.Layout(masks?"MenuMask":"MenuItem");
        hook.cursors[0]=cursor;hook.frame_bar=true;
        // The moving panel has its button layouts attached at local origins.
        // Check both the last grid column and the equipped strip in this state.
        const unsigned columns=masks?6:5;
        hook.grid_columns=columns;
        m.Write(page+0x9c,1u<<24);m.Write(page+0x18,0x300+columns-1);
        assert(hook.GridCursor(m,cursor) && hook.BarSlot(m,cursor)==-1);
        m.Write(page+0x18,0x200+columns);
        assert(!hook.GridCursor(m,cursor) && hook.BarSlot(m,cursor)==2);
        m.Write(page+0x9c,2u<<24);
        assert(!hook.GridCursor(m,cursor) && hook.BarSlot(m,cursor)==-1);
    }
    assert(Instruction(OpeningCursorPC,0xea000005u)==(0xef000000u|OpeningCursorSVC));
    assert(Instruction(OpeningCursorPC+4,0xea000005u)==0xea000005u);
    assert(Instruction(OpeningCursorPC,0xea000006u)==0xea000006u);
    for(auto [caller,refresh]:std::array<std::pair<U32,U32>,4>{{
        {0x59e754,0x59e234},{0x59f964,0x59f32c},{0x59e730,0},{0,0}}}) {
        Memory m;
        std::array<U32,16> regs{};
        for(unsigned i=0;i<regs.size();++i)regs[i]=0x107000+i*4;
        if(caller)m.words[regs[13]+20]=caller;
        auto expected=regs;
        expected[15]=refresh?refresh:0x5c265c;
        if(refresh){expected[0]=regs[4];expected[14]=0x5c2650;}
        const auto words=m.words;
        ShowOpeningCursors(m,regs);
        assert(regs==expected && m.words==words);
    }
}
void PauseAtlasSeamChecks() {
    namespace H=MM3D::HudSampling;
    namespace N=MM3D::NativeMenuRate;
    Memory m;
    Hook hook;
    const auto old_filter=H::active.load();
    const auto old_scene=N::scene.load();
    auto cell=[&](U32 node,std::array<float,4> uv) {
        U32 geo=m.Alloc(0x38);
        m.words[node+0x28]=geo;
        m.words[geo+4]=6;
        for(unsigned i=0;i<4;++i)m.words[geo+0x28+i*4]=std::bit_cast<U32>(uv[i]);
        return geo;
    };
    auto uv=[&](U32 geo,unsigned i){return std::bit_cast<float>(m.words.at(geo+0x28+i*4));};
    for(bool masks:{false,true}) {
        auto layout=m.Layout(masks?"MenuMask":"MenuItem"),all=m.Widget("all");
        auto group=m.Widget(masks?"mask_panel_g":"item_panel_g");
        auto left=m.Widget(masks?"mask_panel_pane00":"item_panel_pane00");
        auto right=m.Widget(masks?"mask_panel_pane01":"item_panel_pane01");
        auto attach=m.Widget("right_item_set_l"),strip=m.Layout("ItemIconSet2"),strip_all=m.Widget("all");
        m.Children(layout+8,{all});m.Children(all,{group,attach});m.Children(group,{left,right});
        m.words[attach+0x20]=strip;m.Children(strip+8,{strip_all});
        auto top=m.Widget("panel_base_r0"),bottom=m.Widget("panel_base_r1"),icon=m.Widget("disp_1_pane");
        m.Children(strip_all,{top,bottom,icon});
        const float join=masks?128:124;
        auto lg=cell(left,{0,0,join/256,200.f/256});
        auto rg=cell(right,{join/256,0,-(masks?126.f:124.f)/256,200.f/256});
        const std::array<float,4> rect{.25f,0,-.25f,120.f/128};
        auto tg=cell(top,rect),bg=cell(bottom,rect),ig=cell(icon,rect);
        const auto before=m.words;
        N::scene=masks?N::Scene::Masks:N::Scene::Items;
        for(auto mode:{H::Mode::Nearest,H::Mode::GameDefault}) {
            H::active=mode;hook.Begin(m,layout);assert(m.words==before);hook.End(m);
        }
        H::active=H::Mode::Linear;hook.Begin(m,layout);
        assert(uv(lg,0)+uv(lg,2)==(join-.5f)/256 && uv(rg,0)==(join-.5f)/256);
        for(auto g:{tg,bg})assert(uv(g,1)==.5f/128 && uv(g,1)+uv(g,3)==119.5f/128);
        assert(uv(ig,1)==0);
        const auto drawing=m.words;
        hook.Begin(m,strip);hook.End(m);assert(m.words==drawing);
        hook.End(m);assert(m.words==before);
        N::scene=N::Scene::Other;hook.Begin(m,layout);assert(m.words==before);hook.End(m);
    }
    auto layout=m.Layout("SubMenuTitle"),all=m.Widget("all"),clock=m.Widget("time_g");
    auto day=m.Widget("title_day"),label=m.Widget("title_day_pane"),sun=m.Widget("icon_noon_night");
    auto face=m.Widget("icon_noon_night_pane"),cap=m.Widget("bb00"),body=m.Widget("bb01");
    const auto banner=m.Widget("menu_title_base");
    m.Children(layout+8,{all});m.Children(all,{clock,banner});m.Children(clock,{day,sun,cap,body});
    const auto banner_geo=cell(banner,{0,0,400.f/512,32.f/128});
    m.Children(day,{label});m.Children(sun,{face});
    auto lg=cell(label,{0,0,42.f/128,.75f}),fg=cell(face,{400.f/512,0,24.f/512,24.f/128});
    auto cg=cell(cap,{440.f/512,24.f/128,8.f/512,28.f/128});
    auto bg=cell(body,{445.f/512,24.f/128,0,28.f/128});
    N::scene=N::Scene::Other; // Song of Double Time draws the same header outside pause.
    for(float offset:{0.f,42.f/128,84.f/128}) {
        m.words[label+0x118]=std::bit_cast<U32>(offset);
        const auto before=m.words;
        hook.Begin(m,layout);
        assert(uv(banner_geo,1)+uv(banner_geo,3)==31.5f/128);
        assert(uv(lg,0)==.5f/128 && uv(lg,0)+uv(lg,2)==41.5f/128);
        assert(m.words[label+0x118]==std::bit_cast<U32>(offset));
        assert(uv(fg,1)+uv(fg,3)==23.5f/128);
        assert(uv(cg,0)+uv(cg,2)==447.5f/512 && uv(bg,0)==445.5f/512 && uv(bg,2)==0);
        assert(uv(cg,1)+uv(cg,3)==51.5f/128 && uv(bg,1)+uv(bg,3)==51.5f/128);
        hook.End(m);assert(m.words==before);
    }
    const U32 summary=m.Layout("UpPlateDetail"),widgets=m.Alloc(12);
    m.words[summary+0x154]=widgets;m.words[summary+0x158]=3;
    const U32 heart=m.Widget("heart_kakera_pane"),sun_icon=m.Widget("noon_night_pane"),note=m.Widget("song_of_time_pane");
    m.words[widgets]=heart;m.words[widgets+4]=sun_icon;m.words[widgets+8]=note;
    const U32 heart_geo=cell(heart,{168.f/512,136.f/256,42.f/512,40.f/256});
    const U32 sun_geo=cell(sun_icon,{184.f/512,112.f/256,18.f/512,18.f/256});
    const U32 note_geo=cell(note,{96.f/512,196.f/256,16.f/512,std::nextafter(16.f/256,1.f)});
    for(U32 g:{heart_geo,sun_geo,note_geo}){
        m.words[g+0x20]=std::bit_cast<U32>(uv(g,2)*512);
        m.words[g+0x24]=std::bit_cast<U32>(std::round(uv(g,3)*256));
    }
    N::scene=N::Scene::FileSelect;
    for(auto mode:{H::Mode::Nearest,H::Mode::Linear}) {
        H::active=mode;
        m.words[heart+0x118]=std::bit_cast<U32>(42.f/512);
        const auto before=m.words;
        hook.Begin(m,summary);
        if(mode==H::Mode::Linear) {
            assert(uv(heart_geo,0)+uv(heart_geo,2)==209.5f/512);
            assert(uv(sun_geo,0)==184.5f/512 && uv(note_geo,1)+uv(note_geo,3)==211.5f/256);
            assert(m.words[heart+0x118]==before.at(heart+0x118));
        } else assert(m.words==before);
        hook.End(m);assert(m.words==before);
    }
    const U32 panel=m.Layout("MenuSchedule"),root=m.Widget("all");
    const U32 popup=m.Widget("popup_window00_g"),box=m.Widget("popup_window00");
    const U32 edge=m.Widget("popup_win00_pane02"),group=m.Widget("sche_base_anim");
    const U32 link=m.Widget("sche_base_anim_base"),base=m.Layout("ScheBaseBottom");
    const U32 days=m.Widget("all"),day_one=m.Widget("sche_base0"),line=m.Widget("sb0_pane00_line");
    m.Children(panel+8,{root});m.Children(root,{group,popup});
    m.Children(popup,{box});m.Children(box,{edge});
    m.Children(group,{link});m.words[link+0x20]=base;m.Children(base+8,{days});
    m.Children(days,{day_one});m.Children(day_one,{line});
    const U32 edge_geo=cell(edge,{452.f/512,72.f/256,20.f/512,120.f/256});
    const U32 line_geo=cell(line,{120.f/512,96.f/256,8.f/512,67.f/256});
    N::scene=N::Scene::Notebook;
    for(auto mode:{H::Mode::Nearest,H::Mode::Linear}) {
        H::active=mode;
        const auto before=m.words;
        hook.Begin(m,panel);
        if(mode==H::Mode::Linear) {
            assert(uv(edge_geo,0)+uv(edge_geo,2)==471.5f/512);
            assert(uv(line_geo,0)+uv(line_geo,2)==127.5f/512);
        } else assert(m.words==before);
        hook.End(m);assert(m.words==before);
    }
    const U32 song=m.Layout("LapTimeSong");
    m.Children(song+8,{root});
    std::array<U32,6> slices{};
    std::vector<U32> panes;
    for(unsigned i=0;i<slices.size();++i) {
        const auto pane=m.Widget(("popup_window00_pane0"+std::to_string(i)).c_str());
        panes.push_back(pane);
        slices[i]=cell(pane,{(i%3==0?432.f:452.f)/512,(i<3?72.f:148.f)/256,
                              (i%3==1?0.f:20.f)/512,44.f/256});
    }
    m.Children(box,panes);N::scene=N::Scene::Other;
    for(auto mode:{H::Mode::Nearest,H::Mode::Linear,H::Mode::GameDefault}) {
        H::active=mode;const auto before=m.words;
        hook.Begin(m,song);
        if(mode==H::Mode::Nearest)assert(m.words==before);
        else for(unsigned i=0;i<slices.size();++i) {
            assert(uv(slices[i],0)==(i%3==0?432.5f:452.5f)/512);
            assert(uv(slices[i],1)==(i<3?72.5f:148.5f)/256);
            assert(uv(slices[i],2)==(i%3==1?0.f:19.f)/512 && uv(slices[i],3)==43.f/256);
        }
        hook.End(m);assert(m.words==before);
    }
    const U32 file=m.Layout("FileSelect"),message=m.Widget("message_g"),frame=m.Widget("bb_message_g");
    m.Children(file+8,{root});m.Children(root,{message});m.Children(message,{frame});
    panes.clear();
    for(unsigned i=0;i<3;++i) {
        const auto pane=m.Widget(("bb_message_pane0"+std::to_string(i)).c_str());
        panes.push_back(pane);
        slices[i]=cell(pane,{(i==0?360.f:392.f)/512,144.f/256,(i==1?0.f:32.f)/512,40.f/256});
    }
    m.Children(frame,panes);
    for(auto mode:{H::Mode::Nearest,H::Mode::Linear,H::Mode::GameDefault}) {
        H::active=mode;const auto before=m.words;
        hook.Begin(m,file);
        if(mode==H::Mode::Nearest)assert(m.words==before);
        else for(unsigned i=0;i<3;++i) {
            assert(uv(slices[i],0)==(i==0?360.5f:392.5f)/512);
            assert(uv(slices[i],2)==(i==1?0.f:31.f)/512);
            assert(uv(slices[i],1)==144.5f/256 && uv(slices[i],3)==39.f/256);
        }
        hook.End(m);assert(m.words==before);
    }
    H::active=old_filter;N::scene=old_scene;
}
void NativeMenuRateChecks(const char* binary) {
    namespace N = MM3D::NativeMenuRate;
    namespace C = MM3D::CameraMidpoint;
    struct MenuMemory : Memory {
        std::optional<U32> Read32OrNullopt(U32 address) { return Read(address); }
        U32 Read32(U32 address) { return words.at(address); }
        void Write32(U32 address, U32 value) { words[address] = value; }
        std::uint8_t Read8(U32 address) { return words.at(address & ~3u) >> ((address & 3) * 8); }
        void Write8(U32 address, std::uint8_t value) {
            auto& word=words.at(address & ~3u);
            const unsigned shift=(address & 3)*8;
            word=(word & ~(255u<<shift)) | (U32(value)<<shift);
        }
        std::uint16_t Read16(U32 address) { return words.at(address & ~3u) >> ((address & 2) * 8); }
        void Write16(U32 address, std::uint16_t value) {
            auto& word = words[address & ~3u];
            unsigned shift = (address & 2) * 8;
            word = (word & ~(0xffffu << shift)) | (U32(value) << shift);
        }
    } m;
    {
        namespace K=MM3D::NameKeyboard;
        namespace R=MM3D::Region;
        const auto saved_title=R::active_title.exchange(R::Japan);
        const bool ready=K::ready.exchange(true);
        constexpr U32 owner=0x14100000, config=owner+0x1000, buffer=owner+0x2000;
        assert(K::Open(owner,0));
        auto& kb=K::keyboard;
        auto& v=kb.view;
        assert(v.japanese && v.Kana() && std::u16string_view(v.name.data())==u"リンク");
        v.from_file_list=false;
        for(unsigned page=0;page<3;++page) {
            assert(v.japan_page==page && v.Count()<=K::MaxKeys);
            std::array<bool,K::MaxKeys> seen{};
            seen[v.focus]=true;
            for(unsigned n=0;n<v.Count();++n)
                for(unsigned i=0;i<v.Count();++i) if(seen[i])
                    for(unsigned dir:{0x10,0x20,0x40,0x80}) {
                        v.focus=i;
                        kb.Navigate(dir);
                        assert(v.focus<v.Count());
                        seen[v.focus]=true;
                    }
            for(unsigned i=0;i<v.Count();++i) assert(seen[i]==(i!=page));
            kb.Tick(0x100,0,1.f/60);
        }
        while(v.length) kb.Tick(2,0,1.f/60);
        const auto press=[&](K::Command cmd,char32_t ch=0) {
            for(unsigned i=0;i<v.Count();++i) if(v.At(i).command==cmd && v.At(i).glyph==ch) {
                v.focus=i;kb.Activate();return;
            }
            assert(false);
        };
        using enum K::Command;
        press(Voice);
        assert(!v.CanSave());
        press(Glyph,U'か');press(Voice);
        press(Glyph,U'つ');press(Small);
        press(Glyph,U'は');press(HalfVoice);
        v.focus=1;kb.Activate();
        press(Glyph,U'ウ');press(Voice);
        press(Glyph,U'ハ');press(Voice);press(HalfVoice);
        press(Glyph,U'ー');
        kb.Tick(0x100,0,1.f/60);
        press(Shift);press(Glyph,U'A');
        kb.Tick(0x200,0,1.f/60);
        press(Glyph,U'ヤ');press(Small);press(Space);
        assert(v.length==8 && std::u16string_view(v.name.data())==u"がっぱヴパーAャ");
        press(Okay);
        assert(kb.phase==K::Keyboard::Submit);
        kb.phase=K::Keyboard::AwaitApplet;
        MenuMemory input;
        input.words[owner+0x5c0]=input.words[owner+0x5d8]=0;
        input.words[buffer]=input.words[buffer+16]=0;
        assert(K::FinishApplet(input,std::array<U32,5>{0,config,buffer,18,owner}));
        assert(input.Read16(config+0x148)==8);
        for(unsigned i=0;i<=8;++i) assert(input.Read16(buffer+2*i)==v.name[i]);
        K::Reset();
        R::active_title=R::USA;
        assert(K::Open(owner,0) && !v.japanese && std::u16string_view(v.name.data())==u"Link");
        K::Reset();K::ready=ready;R::active_title=saved_title;
    }
    if (binary) {
        std::ifstream file(binary, std::ios::binary);
        struct Binary {
            std::ifstream& file;
            U32 changed_pc = 0;
            std::optional<U32> Read32OrNullopt(U32 pc) {
                U32 word;
                file.seekg(pc - 0x100000);
                if (!file.read(reinterpret_cast<char*>(&word), sizeof(word))) return {};
                return pc == changed_pc ? word ^ 1 : word;
            }
        } image{file};
        // Both native page open handlers call the same routine that writes
        // VBlank divisor 1. Its paired exit writes 2 to the same address.
        assert(image.Read32OrNullopt(0x59e750) == 0xeb008f6b);
        assert(image.Read32OrNullopt(0x59f960) == 0xeb008ae7);
        assert(image.Read32OrNullopt(0x5c2664) == 0xe59f2024);
        assert(image.Read32OrNullopt(0x5c2668) == 0xe3a01001);
        assert(image.Read32OrNullopt(0x5c2670) == 0xe5821000);
        assert(image.Read32OrNullopt(0x5c2690) == 0x6a3a14);
        assert(image.Read32OrNullopt(0x5c2474) == 0xe59f2030);
        assert(image.Read32OrNullopt(0x5c2478) == 0xe3a01002);
        assert(image.Read32OrNullopt(0x5c2480) == 0xe5821000);
        assert(image.Read32OrNullopt(0x5c24ac) == 0x6a3a14);
        assert(N::Matches(image));
        for(auto edit:MM3D::OptionsMenu::DetailEdits) {
            assert(image.Read32OrNullopt(edit.pc)==edit.original);
            assert(MM3D::OptionsMenu::Instruction(edit.pc,edit.original)==edit.replacement);
        }
        for (const auto& site : N::Sites) {
            image.changed_pc = site.pc;
            assert(!N::Matches(image));
        }
    }
    constexpr U32 menu = 0x8000000, actor = 0x8010000, timer = 0x8020000;
    constexpr U32 track = actor + 0x400, overlay = actor + 0x800;
    m.words[0x72f5c4] = menu;
    {
        namespace G=MM3D::GameControls;
        constexpr U32 base=0x7781d8;
        for(U32 a=base+0x51c;a<=base+0x52c;a+=4)m.words[a]=0x01010101;
        m.words[0x5a35f4]=m.words[0x5a3b00]=base;
        m.Write8(base+0x521,0); // Old file disabled Circle Pad Pro.
        m.words[menu]=0x63a550;
        G::Configure({0,3,2,0,0});
        auto before=m.words;G::Update(m);assert(m.words==before);
        m.words[menu]=0x639e44;G::Update(m);
        assert(m.Read8(base+0x521)==1 && m.Read8(base+0x52e)==1);
        for(unsigned i=0;i<G::Fields.size();++i)assert(m.Read8(base+G::Fields[i].offset)==G::overrides[i]);
        G::Configure(G::Defaults);G::Update(m);
        for(unsigned i=0;i<G::Fields.size();++i)assert(m.Read8(base+G::Fields[i].offset)==G::Defaults[i]);
    }
    m.words[actor + 0x220] = track;
    m.words[actor + 0x228] = overlay;
    m.words[actor + 0x224] = actor + 0xc00;
    for (auto handle : {track, overlay, actor + 0xc00}) m.words[handle] = 0x63bf00;
    m.words[menu + 0x1c] = 2;
    const bool replay = C::enabled.exchange(true);
    const bool pairs = C::present_60.exchange(true);
    m.words[menu]=0x63a3bc;
    m.words[0x63a3dc]=0x5b475c;
    m.words[0x5b4774]=0xed958a5c;
    for(unsigned rate:{30u,60u,75u,120u}) {
        N::target_hz=rate;
        std::array<U32,16> r{};
        std::array<U32,32> fp{};
        r[0]=menu;
        N::Execute(N::Deadline,m,r,fp);
        assert(N::Active() && N::TargetHz()==rate && !C::ReplayEnabled() && !C::PresentPairs());
        r[0]=menu;
        N::Execute(N::Timestep,m,r,fp);
        assert(std::bit_cast<float>(m.words[menu+0x170])==1.f/rate);
        unsigned ticks=0;
        for(unsigned i=0;i<rate;++i){N::Execute(N::AuxiliaryUpdate,m,r,fp);ticks+=r[8];}
        assert(ticks==30);
        N::Execute(N::RepeatThresholds,m,r,fp);
        assert(r[0]==(64*rate+15)/30 && r[3]==(320*rate+15)/30);
    }
    for (unsigned rate : {60u, 75u, 120u}) {
        N::target_hz = rate;
        std::array<U32, 16> r{};
        std::array<U32, 32> fp{};
        auto execute = [&](N::Site site) { N::Execute(site, m, r, fp); };
        m.words[menu]=N::ShowPictographVtable;
        r[0]=menu;execute(N::Deadline);
        assert(N::Active() && N::TargetHz()==rate && !C::PresentPairs() && r[0]==1);
        unsigned background_ticks=0;
        for(unsigned frame=0;frame<rate;++frame) {
            execute(N::PictographLayout);
            assert(std::bit_cast<float>(fp[16])==1.f/rate);
            execute(N::AuxiliaryUpdate);background_ticks+=r[8];
        }
        assert(background_ticks==30);
        m.words[menu]=0;r[0]=menu;execute(N::Deadline);execute(N::PictographLayout);
        assert(!N::Active() && std::bit_cast<float>(fp[16])==1.f/30);
        for (U32 vtable : {0x63a330u, 0x63a550u}) {
            m.words[menu] = vtable;
            r[0] = menu;
            execute(N::Deadline);
            assert(r[0] == 1 && !C::ReplayEnabled() && !C::PresentPairs());
            assert(N::RefreshMultiplier() == rate / 60);
            r[0] = menu;
            execute(N::Timestep);
            execute(N::StartupLayout);
            execute(N::FileLayout);
            execute(N::SharedLayout);
            assert(std::bit_cast<float>(m.words.at(menu + 0x170)) == 1.f / rate);
            assert(fp[16] == fp[18] && fp[0] == fp[16] && fp[0] == m.words.at(menu + 0x170));
            // Only the sprite-sheet player embedded in a popup receives whole
            // 30 Hz ticks. Other embedded layouts keep the fractional menu time.
            constexpr U32 popup = actor + 0x2000, widget = popup + 0x400;
            m.words[widget + 4] = popup;
            m.words[popup] = N::PopupVtable;
            m.words[N::ThrobberVtable + 0x10] = 0x161bfc;
            m.words[N::PopupVtable + 0x10] = 0x5ffb30;
            r[4]=popup;fp[19]=fp[18];
            for(unsigned phase=0;phase<=7;++phase) {
                m.words[popup+0x174]=phase<<8;
                execute(N::PopupLayout);
                const float speed=vtable==0x63a550 && phase>=1 && phase<=3?2.f:1.f;
                assert(std::bit_cast<float>(fp[0])==speed/rate);
            }
            unsigned icon_ticks = 0;
            for (unsigned frame = 0; frame < rate; ++frame) {
                if (frame) execute(N::FileLayout);
                r[4] = widget;
                r[1] = N::ThrobberVtable;
                fp[0] = fp[18];
                execute(N::EmbeddedLayoutUpdate);
                assert(r[12] == 0x161bfc);
                if (vtable == 0x63a550) {
                    assert(fp[0] == 0 || fp[0] == std::bit_cast<U32>(1.f / 30));
                    icon_ticks += fp[0] != 0;
                    assert(icon_ticks == (frame + 1) * 30 / rate);
                } else assert(fp[0] == fp[18]);
                fp[0] = 0; // matrix refresh with the player paused
                execute(N::EmbeddedLayoutUpdate);
                assert(fp[0] == 0);
                r[1] = N::PopupVtable;
                fp[0] = fp[18];
                execute(N::EmbeddedLayoutUpdate);
                assert(fp[0] == fp[18] && r[12] == 0x5ffb30);
            }
            if(vtable==0x63a550) {
                namespace K=MM3D::NameKeyboard;
                // Back can interrupt the keyboard's entrance. Start from its current
                // position, clear it to the right, then settle the stones top to bottom.
                for(float progress:{.25f,.5f,1.f}) {
                    K::Keyboard keyboard;
                    auto& view=keyboard.view;
                    view.from_file_list=true;
                    view.entrance_time=K::View::StonesGone+progress*K::View::KeyboardDuration;
                    const float start=view.OffsetX({},400);
                    K::View offscreen;
                    offscreen.from_file_list=true;
                    const float travel=offscreen.OffsetX({},400);
                    keyboard.Tick(2,0,1.f/rate);
                    assert(view.OffsetX({},400)==start);
                    const float half=view.KeyboardReturnDuration()*.5f;
                    keyboard.Tick(0,0,half);
                    assert(std::abs(view.OffsetX({},400)-std::lerp(start,travel,.875f))<.001f);
                    keyboard.Tick(0,0,half);
                    assert(view.fade==0 && view.StoneExit(0,2)==1);
                    keyboard.Tick(0,0,K::View::StoneDuration*.5f);
                    assert(std::abs(view.StoneExit(0,2)-.125f)<.0001f);
                    assert(view.StoneExit(0,2)<view.StoneExit(1,2) && view.StoneExit(2,2)==1);
                }
                // A settled OK exit covers the same distance as the entrance at every tick.
                K::View entering,leaving;
                entering.from_file_list=leaving.from_file_list=true;
                leaving.entrance_time=K::View::StonesGone+K::View::KeyboardDuration;
                leaving.saving=true;
                for(auto pose:{K::Pose{},K::Pose{180,5,1.7f}}) {
                    entering.entrance_time=K::View::StonesGone;
                    const float start=entering.OffsetX(pose,240.f*16/9);
                    for(unsigned tick=0;tick<=rate/5;++tick) {
                        leaving.submit_time=float(tick)/rate;
                        entering.entrance_time=K::View::StonesGone+leaving.submit_time;
                        assert(std::abs(entering.OffsetX(pose,240.f*16/9)-start-
                                        leaving.OffsetX(pose,240.f*16/9))<.002f);
                    }
                }
                r[4]=menu;r[5]=actor;
                for(auto site:{N::StartFilePanel,N::StartFileDetail}) {
                    const bool panel=site==N::StartFilePanel;
                    m.words[menu+(panel?8:0x4e0)]=track;
                    r[15]=N::Sites[site].pc+4;
                    execute(site);assert(r[0]==track && r[15]==N::Sites[site].pc+4);
                    N::Execute(site,m,r,fp,true);assert(r[15]==(panel?0x5b8324:0x5b8350));
                }
                m.words[menu+0x5c8]=1;m.words[menu+0x5d8]=0x10001; // Only the middle stone is empty.
                r[15]=N::Sites[N::EmptyFile].pc+4;
                execute(N::EmptyFile);
                assert(r[15]==N::Sites[N::EmptyFile].pc+4 && fp[0]==fp[16]);
                K::ready=true;
                m.words[0x5b8d74]=0x010007a7;
                execute(N::EmptyFile);
                assert(r[15]==0x5b8b80 && r[0]==0x010007a7);
                m.words[menu+0x30]=overlay;
                const auto input=[&](U32 press=0,U32 repeat=0) {
                    m.words[actor+0x34]=press;m.words[actor+0x8c]=repeat;
                    r[15]=N::Sites[N::FileInput].pc+4;
                    execute(N::FileInput);
                    return K::Snapshot();
                };
                // Replay the duplicate callback while the previous WIN_OPEN is still audible.
                {
                    namespace S=MM3D::MenuSound;
                    namespace R=MM3D::Region;
                    const auto title=R::active_title.load();
                    const auto saved=K::keyboard;
                    Memory sound;
                    constexpr U32 sp=0x9001000;
                    const auto repeat=[&](U32 id,U32 callback,U32 caller) {
                        sound.words[sp+12]=callback;
                        sound.words[sp+0x4c]=caller;
                        sound.words[S::Request]=0x12345601;
                        sound.words[S::Request+4]=id;
                        S::Store(sound,0,S::Request,0,sp);
                        return sound.words.at(S::Request)==0x12345601;
                    };
                    for(auto region:{R::USA,R::Europe,R::Japan}) {
                        R::active_title=region;
                        assert(K::Open(menu,1));
                        K::keyboard.view.from_file_list=false;
                        for(U32 key:{0x100,0x200,0x100,0x200}) {
                            const auto tab=input(key);
                            assert((tab.japanese ? tab.japan_page : unsigned(tab.accented))==(key==0x100));
                            assert(r[15]==N::FilePlayEffect && r[0]==0x0100076c);
                            assert(repeat(r[0],0x198234,r[14]));
                            assert(!repeat(r[0],0x198234,0x5bf674)); // Other menu open.
                            assert(!repeat(r[0],0x198230,r[14]));
                        }
                        input(1);
                        assert(r[0]==0x010007a6 && !repeat(r[0],0x198234,r[14]));
                    }
                    K::keyboard=saved;
                    R::active_title=title;
                }
                for(unsigned i=0;i<rate/5;++i)input(1);
                auto v=K::Snapshot();
                assert(v.fade==0 && v.FilePromptOpacity()==0 && v.StoneExit(0,2)>v.StoneExit(1,2) && v.length==4);
                for(unsigned i=0;i<rate/3;++i)input();
                v=K::Snapshot();
                assert(v.StoneExit(2,2)==1 && v.SlideIn()>0 && v.SlideIn()<1);
                for(unsigned i=0;i<rate/5;++i)input();
                v=K::Snapshot();
                assert(v.Opacity()==1 && v.At(v.focus).glyph=='a');
                assert(v.CanSave() && v.length==4 && std::u16string_view(v.name.data())==u"Link");
                for(unsigned i=0;i<4;++i)input(2);
                assert(!K::Snapshot().CanSave());
                input();assert(r[15]==0x5bbb50 && m.words[overlay+0x200]==actor);
                v=input(0x10000000);assert(v.At(v.focus).glyph=='b');
                const auto played=[&](U32 cue){return r[15]==N::FilePlayEffect && r[14]==0x5bbb50 && r[0]==cue;};
                assert(played(0x010007a5));
                v=input(0,0x20);assert(v.At(v.focus).glyph=='a' && played(0x010007a5));
                input(1);assert(played(0x010007a6));
                input();assert(r[15]==0x5bbb50);
                v=input(0x10);assert(v.At(v.focus).glyph=='b' && played(0x010007a5));
                v=input(0x20);assert(v.At(v.focus).glyph=='a');
                input(1);assert(played(0x010007a6));
                v=input(0x200);assert(v.accented && v.At(v.focus).glyph==U'à' && played(0x0100076c));
                input(1);input(1);
                assert(std::u16string_view(K::Snapshot().name.data())==u"aaàà");
                input(2);
                assert(std::u16string_view(K::Snapshot().name.data())==u"aaà");
                v=input(0x100);assert(!v.accented && played(0x0100076c));
                for(unsigned i=0;i<4;++i)v=input(0x80);
                assert(v.At(v.focus).command==K::Command::Caps);
                v=input(1);assert(v.letter_case==K::Case::Caps);
                v=input(0x10);assert(v.At(v.focus).command==K::Command::Shift);
                v=input(1);assert(v.letter_case==K::Case::Shift && v.At(28).glyph=='!');
                v=input(0x10);assert(v.At(v.focus).command==K::Command::Okay);
                // The native handler opens Saving and requests its decide sound
                // in this input tick, while the keyboard starts sliding left.
                v=input(1);
                assert(v.fade==1 && v.OffsetX({},400)<0 && v.popup_alpha>0 && v.popup_alpha<1 &&
                       v.saving && r[15]==N::FileNameHandler && r[0]==menu &&
                       r[1]==r[7] && r[14]==0x5bbb50);
                assert(m.words[menu+0x5c0]==1 && m.words[menu+0x5c8]==0);
                // The game's handler expects a D1Click1 result with a terminated UTF-16 name.
                const U32 config=menu+0x2000, buffer=menu+0x3000;
                r[1]=config;r[2]=buffer;r[3]=0x1000;
                for(unsigned i=0;i<5;++i)m.words[buffer+i*4]=0xaaaaaaaau;
                r[15]=N::Sites[N::FileNameApplet].pc+4;execute(N::FileNameApplet);
                assert(r[0]==1 && r[15]==r[14] && m.Read32(config+0x138)==2 &&
                       m.Read32(config+0x144)==0 && m.Read16(config+0x148)==3);
                assert(m.Read16(buffer)==u'a' && m.Read16(buffer+2)==u'a' &&
                       m.Read16(buffer+4)==u'à' && m.Read16(buffer+6)==0);
                execute(N::FileNameApplet);assert(r[15]==0x5d000c); // One-shot, normal fallback.
                for(U32 states:{0x0400u,0x0404u}) {
                    m.words[menu+0x5bc]=states;
                    v=input();
                    assert(v.saving==(states!=0) && r[15]==N::Sites[N::FileInput].pc+4 && r[0]==overlay);
                }
                for(unsigned i=0;i<rate;++i)input();
                assert(K::Snapshot().popup_alpha==1 && K::Snapshot().fade==0 && K::Snapshot().button_alpha==0);
                r[15]=N::Sites[N::FileSaveComplete].pc+4;
                execute(N::FileSaveComplete);
                assert(r[0]==overlay && r[15]==N::Sites[N::FileSaveComplete].pc+4);
                m.words[menu+0x5d8]=0x10101;
                execute(N::FileSaveComplete);
                assert(r[14]==0x5b8150 && r[15]==0x5b6e50 && r[0]==menu && r[1]==r[6]);
                for(unsigned i=0;i<rate/5 && r[15]!=0x5ff794;++i)input(1);
                assert(r[15]==0x5ff794 && r[0]==overlay && K::Snapshot().popup_alpha==0);
                m.words[overlay+0x174]=0x070b;
                m.words[menu+0x2c]=menu+0x400; m.words[menu+0x5d0]=0;
                input();assert(r[15]==0x133af4 && r[1]==13);
                input();assert(r[15]==0x5b78cc && r[1]==1);
                m.words[menu+0x5c8]=1; // FocusSlot guest call.
                input();assert(r[15]==0x5b8964);
                execute(N::FileBrowse);assert(r[15]==0x5b8e24 && r[6]==menu+0x5d8);
                input();assert(r[15]==0x5bbb50); // Closing modal still owns input.
                m.words[overlay+0x174]=11;
                input();assert(r[15]==0x5b8964);
                execute(N::FileBrowse);assert(r[15]==0x5b8a58 && r[8]==1 && r[7]==0);
                r[14]=0x5bbb50;
                execute(N::FileDecideSound);assert(r[15]==r[14]); // Automatic stone entrance.
                r[14]=0x5bb9b4;
                execute(N::FileDecideSound);assert(r[15]==N::FilePlayEffect); // Manual selection.
                m.words[menu+0x5bc]=0x0104;
                v=input();assert(v.entering_detail && r[15]==N::Sites[N::FileInput].pc+4);
                m.words[menu+0x5bc]=0x0101;
                for(unsigned i=0;i<rate/5+1;++i) v=input();
                assert(!v.saving && v.button_alpha==1);
                input(2);assert(r[15]==N::Sites[N::FileInput].pc+4); // Ordinary B handler.
                m.words[menu+0x5d8]=0x10001;
                m.words[menu+0x5c8]=1;
                execute(N::EmptyFile);
                for(unsigned i=0;i<rate;++i)input();
                // Both tab activation and the shoulder shortcuts dispatch the same cue.
                v=input(0x40);assert(v.At(v.focus).command==K::Command::Accents);
                v=input(1);assert(v.accented && played(0x0100076c));
                input();assert(r[15]==0x5bbb50);
                for(unsigned i=0;i<4;++i){v=input(2);assert(played(0x010007a6) && v.FilePromptOpacity()==0);}
                v=input(2);assert(played(0x010007a8) && v.fade==1);
                assert(v.FilePromptOpacity()>0 && v.FilePromptOpacity()<1);
                float x=v.OffsetX({},400);
                std::array<float,3> previous{1,1,1};
                while(K::keyboard.owner) {
                    v=input(1,0x10);assert(r[15]==0x5bbb50 && v.length==0);
                    if(v.fade>0) {
                        assert(v.OffsetX({},400)>=x && v.StoneExit(2,2)==1);
                        x=v.OffsetX({},400);
                    }
                    for(unsigned i=0;i<3;++i) {
                        const float t=v.StoneExit(i,2);assert(t<=previous[i]);previous[i]=t;
                    }
                }
                assert(x>300 && v.fade==0 && m.Read32(menu+0x5c8)==1);
                K::ready=false;
            }
            execute(N::ButtonRepeat);
            assert(r[0] == (rate + 15) / 30 && r[1] == 1);
            constexpr U32 ring = 0x9000000, stack = ring + 0x1000, pad = stack + 0x100;
            r[4] = pad;
            r[5] = pad + 4;
            r[13] = stack;
            m.words[r[5]] = pad + 8;
            m.words[pad + 12] = ring;
            m.words[stack + 20] = 0;
            m.words[stack + 16] = 10;
            m.words[stack + 12] = 6;
            m.words[pad] = 0;
            execute(N::MenuPad);
            assert(r[0] == 0);
            // During the wrap, Down was pressed and released between polls.
            m.words[ring + 8] = 10;
            m.words[ring + 12] = 0;
            m.words[stack + 16] = 20;
            m.words[stack + 12] = 1;
            m.words[ring + 0x2c + 7 * 16] = 0x80;
            m.words[ring + 0x2c] = 0x10000000;
            m.words[ring + 0x2c + 16] = 0;
            execute(N::MenuPad);
            assert(r[0] == 0x80);
            execute(N::MenuPad);
            assert(r[0] == 0);
            m.words[stack + 12] = 2;
            m.words[ring + 0x2c + 2 * 16] = 0;
            m.words[pad] = 1;
            execute(N::MenuPad);
            assert(r[0] == 1);
            if (vtable == 0x63a330) {
                r[0] = 2;
                r[1] = menu;
                r[6] = actor;
                m.words[menu + 8] = 0x3f1a4c;
                unsigned cues = 0;
                for (unsigned tick = 0; tick < rate; ++tick) {
                    m.words[actor + 0x138] = tick;
                    execute(N::TitleScript);
                    cues += r[2] == m.words.at(menu + 8);
                }
                assert(cues == 30);

                // The title scene's 451..497 white transition is an immediate
                // draw. Every refresh needs one submission, including the first
                // and last, while the script advances only on its authored ticks.
                constexpr U32 context = timer + 0x200, cue = timer + 0x500;
                m.Write16(cue + 2, 451);
                m.Write16(cue + 4, 497);
                for (U32 kind : {14u, 15u, 1u}) {
                    m.Write16(cue, kind);
                    U32 script_frame = 449;
                    for (unsigned frame = 0; frame < 2 * rate; ++frame) {
                        const bool tick = frame * 30 % rate < 30;
                        m.words[actor + 0x138] = frame;
                        r[0] = 2;
                        r[1] = menu;
                        r[4] = context;
                        r[6] = actor;
                        r[15] = N::Sites[N::TitleScript].pc + 4;
                        execute(N::TitleScript);
                        if (tick) {
                            assert(r[2] == 0x3f1a4c);
                            m.Write16(context + 0x20, ++script_frame);
                            r[0] = actor;
                            r[1] = context;
                            r[2] = cue;
                            execute(N::TitleTransition);
                            assert(r[15] == N::CutsceneTransition &&
                                   r[14] == N::Sites[N::TitleTransition].pc + 4);
                        } else if (kind >= 14 && script_frame >= 451 && script_frame <= 497) {
                            assert(r[15] == N::CutsceneTransition && r[14] == 0x174394 &&
                                   r[0] == actor && r[1] == context && r[2] == cue);
                            // Skipping out of the active script must drop the fade immediately.
                            r[0] = 0;
                            r[1] = menu;
                            r[15] = N::Sites[N::TitleScript].pc + 4;
                            execute(N::TitleScript);
                            assert(r[15] == N::Sites[N::TitleScript].pc + 4);
                        } else {
                            assert(r[15] == N::Sites[N::TitleScript].pc + 4);
                        }
                    }
                    assert(script_frame == 509);
                }
                r[4] = actor;
                execute(N::LogoTracks);
                assert(r[0] == track);
                for (auto handle : {track, overlay, actor + 0xc00})
                    assert(std::bit_cast<float>(m.words.at(handle + 0x14)) == 30.f / rate);
                r[12] = timer;
                r[10] = 30;
                r[2] = 20;
                execute(N::InitialPulse);
                execute(N::InitialDebounce);
                assert(m.words[timer] == (rate << 16) + 20 * rate / 30);
                execute(N::ResetPulse);
                execute(N::SkipDebounce);
                assert(r[1] == rate && r[12] == 20 * rate / 30);
            }
        }
        // Press Back from file select. The two spinning background actors get
        // fresh angles each refresh, while their native cue dispatch stays at 30 Hz.
        m.words[menu] = 0x63a330;
        r[0] = menu;
        execute(N::Deadline);
        constexpr U32 game = 0x8100000;
        r[5] = r[7] = game;
        const std::array<U32, 2> spinners{actor, actor + 0x1000};
        for (U32 spinner : spinners) {
            m.words[spinner + 0x140] = 0x41d9d0;
            m.Write16(spinner + 0x32, 64000);
            m.Write16(spinner + 0xc2, 1500);
        }
        unsigned dispatches = 0;
        for (unsigned frame = 0; frame < rate * 2; ++frame) {
            m.words[game + 0x138] = frame;
            for (U32 spinner : spinners) {
                r[4] = spinner;
                execute(N::TitleActor);
                if (r[2] == 0x41d9d0) {
                    ++dispatches;
                    if (frame < rate) { // disable the rotation cue for the second second
                        r[1] = m.Read16(spinner + 0x32) + 400;
                        r[0] = m.Read16(spinner + 0xc2) + 400;
                        execute(N::TitleSpin);
                        m.Write16(spinner + 0xc2, r[0]);
                    }
                } else {
                    assert(r[2] == 0x3c5b8c);
                }
                const unsigned angle = std::min(frame + 1, rate) * 12000 / rate;
                assert(m.Read16(spinner + 0x32) == std::uint16_t(64000 + angle));
                assert(m.Read16(spinner + 0xc2) == 1500 + angle);
            }
        }
        assert(dispatches == 2 * 2 * 30);
        // The same page in replay mode takes one full simulation step per
        // source frame. No 60/75/120 Hz script gating or fractional spin.
        N::replay_title = true;
        r[0] = menu;
        execute(N::Deadline);
        assert(N::scene == N::Scene::PressStart && r[0] == 2 && !N::Active());
        assert(C::ReplayEnabled() && C::PresentPairs() && N::RefreshMultiplier() == 1);
        execute(N::StartupLayout);
        assert(std::bit_cast<float>(fp[16]) == 1.f / 30);
        r[4] = actor;
        execute(N::LogoTracks);
        assert(std::bit_cast<float>(m.words.at(track + 0x14)) == 1.f);
        for (unsigned tick = 0; tick < 30; ++tick) {
            m.words[game + 0x138] = tick;
            r[6] = r[7] = game;
            r[0] = 2;
            r[1] = menu;
            execute(N::TitleScript);
            assert(r[2] == m.words.at(menu + 8));
            execute(N::TitleActor);
            assert(r[2] == 0x41d9d0);
        }
        m.words[menu] = 0x63a550;
        r[0] = menu;
        execute(N::Deadline);
        assert(N::Active() && !C::ReplayEnabled() && !C::PresentPairs() && r[0] == 1);
        N::replay_title = false;
        m.words[menu] = 0;
        r[0] = menu;
        execute(N::Deadline);
        assert(r[0] == 2 && N::RefreshMultiplier() == 1 && C::ReplayEnabled() && C::PresentPairs());
        fp[16] = std::bit_cast<U32>(1.f / 30);
        r[0] = menu;
        execute(N::Timestep);
        assert(m.words.at(menu + 0x170) == fp[16]);
    }
    std::array<U32, 16> regs{};
    std::array<U32, 32> fp{};
    auto run = [&](N::Site site) { N::Execute(site, m, regs, fp); };
    auto enter = [&](U32 vtable) {
        m.words[menu] = vtable;
        regs[0] = menu;
        run(N::Deadline);
    };
    for (unsigned rate : {30u, 48u, 60u, 73u, 90u, 120u}) {
        N::target_hz = rate;
        for (U32 vtable : {0x639ec4u, 0x639f74u}) {
            enter(vtable);
            assert(regs[0] == 1 && N::TargetHz() == rate && N::PauseLayout(N::scene));
            assert(!C::ReplayEnabled() && !C::PresentPairs());
            regs[0] = menu;
            run(N::Timestep);
            assert(std::bit_cast<float>(m.words.at(menu + 0x170)) == 1.f / rate);
            // The inventory pad can receive a new direction on consecutive
            // native polls, even during the three intermediate 120 Hz ticks.
            constexpr U32 ring = 0x9100000, pad = ring + 0x100, stack = pad + 0x100;
            regs[4] = pad;
            regs[5] = pad + 4;
            regs[13] = stack;
            m.words[pad + 4] = pad + 8;
            m.words[pad + 12] = ring;
            m.words[stack + 16] = m.words[stack + 20] = 0;
            m.words[stack + 12] = m.words[pad] = 0;
            run(N::MenuPad);
            for (unsigned poll = 1; poll <= 4; ++poll) {
                const U32 direction = (poll & 1) ? 0x10 : 0x40;
                m.words[stack + 12] = poll;
                m.words[ring + 0x2c + poll * 16] = direction;
                run(N::MenuPad);
                assert(regs[0] == direction);
            }
            // Both pages use the same flight and one-pixel native snap.
            for (float speed : {N::MinEquipSpeed, 1.f, N::DefaultEquipSpeed, N::MaxEquipSpeed}) {
                N::equip_speed = speed;
                run(N::EquipEase);
                const float retain = 1.f - std::bit_cast<float>(fp[5]);
                float distance = 96.f;
                unsigned steps = 0;
                while (distance >= 1.f) {
                    distance *= retain;
                    ++steps;
                    assert(steps <= rate);
                    const double expected = 96.0 * std::pow(.75, 60.0 * steps * speed / rate);
                    assert(std::abs(distance - expected) < .0001);
                }
                const double crossing = std::log(1.0 / 96) / std::log(.75) * rate / (60 * speed);
                assert(steps == unsigned(std::ceil(crossing)));
                if (rate == 60 && speed == 1.f) assert(retain == .75f && steps + 1 == 17);
            }
            N::equip_speed = N::DefaultEquipSpeed;
            regs[1] = 0xffff;
            run(N::RepeatThresholds);
            assert(regs[0] == (64 * rate + 15) / 30 && regs[3] == (320 * rate + 15) / 30);
            regs[4] = menu;
            regs[5] = regs[7] = actor;
            U32 count = 60, angle = 0, auxiliary_ticks = 0;
            for (unsigned frame = 1; frame <= rate; ++frame) {
                regs[0] = count;
                run(vtable == 0x639ec4 ? N::ItemCountdown : N::MaskCountdown);
                count = regs[0];
                assert(count == 60 - frame * 60 / rate);
                regs[0] = angle;
                run(N::PreviewTick);
                angle = std::uint16_t(regs[0]);
                for (auto site : {N::PreviewAngle, N::PreviewPartAngle, N::PreviewTilt}) {
                    const unsigned reg = site == N::PreviewTilt ? 1 : 0;
                    fp[reg] = angle;
                    run(site);
                    assert(std::abs(std::bit_cast<float>(fp[reg]) - frame * 60.f / rate) < 5e-6f);
                }
                run(N::AuxiliaryUpdate);
                auxiliary_ticks += regs[8];
            }
            assert(count == 0 && auxiliary_ticks == 30 && angle == 60);
            // Both pages can start a single-tick countdown, including at
            // a 30 FPS target where the next update covers two native ticks.
            regs[0] = 1;
            for (unsigned i = 0; i < (rate + 59) / 60; ++i)
                run(vtable == 0x639ec4 ? N::ItemCountdown : N::MaskCountdown);
            assert(regs[0] == 0);
        }
    }

    MM3D::InterpolationRate::display_hz = 119.88f;
    MM3D::InterpolationRate::match_display = true;
    N::target_hz = 30;
    C::enabled = C::present_60 = false; // Original mode still runs the menu natively.
    enter(0x639ec4);
    assert(N::TargetHz() == 120 && N::Active());
    regs[0] = 0;
    regs[5] = regs[6] = actor;
    regs[7] = 0;
    run(N::PreviewTick);
    run(N::PreviewReset);
    assert(m.Read16(actor + 0x5a) == 0);
    fp[0] = 0;
    regs[7] = actor;
    run(N::PreviewAngle);
    assert(fp[0] == 0);
    enter(0x63a270);
    assert(N::TargetHz() == 120 && N::Active());
    MM3D::InterpolationRate::match_display = false;
    MM3D::InterpolationRate::display_hz = 60;
    constexpr U32 gear_pad = 0x8104000;
    for (unsigned input_rate : {30u, 48u, 60u, 73u, 90u, 120u}) {
        enter(0x639f74);
        N::target_hz = input_rate;
        enter(0x63a270);
        const unsigned hz = std::max(60u, input_rate);
        assert(N::Active() && N::TargetHz() == hz && regs[0] == 1);
        unsigned polls = 0, whole_angle = 0, auxiliary_ticks = 0;
        regs[5] = regs[7] = actor;
        for (unsigned frame = 1; frame <= hz; ++frame) {
            regs[0] = gear_pad;
            m.words[gear_pad + 0x34] = m.words[gear_pad + 0x8c] = 0x40;
            m.Write16(gear_pad + 0x1e, 1);
            run(N::PollControls);
            if (regs[15] == 0x107254) {
                ++polls;
                assert(m.words[gear_pad + 0x34] == 0x40 && m.Read16(gear_pad + 0x1e) == 1);
            } else {
                assert(regs[15] == regs[14] && !m.words[gear_pad + 0x34] &&
                       !m.words[gear_pad + 0x8c] && !m.Read16(gear_pad + 0x1e));
            }
            run(N::GearLayout);
            assert(std::bit_cast<float>(fp[16]) == 1.f / hz);
            run(N::GearCloseLayout);
            assert(std::bit_cast<float>(fp[16]) == 1.f / hz);
            regs[0] = whole_angle;
            run(N::PreviewTick);
            whole_angle = regs[0];
            for (auto site : {N::PreviewAngle, N::PreviewPartAngle, N::PreviewTilt}) {
                const unsigned reg = site == N::PreviewTilt ? 1 : 0;
                fp[reg] = whole_angle;
                run(site);
                assert(std::abs(std::bit_cast<float>(fp[reg]) - frame * 30.f / hz) < 3e-6f);
            }
            run(N::AuxiliaryUpdate);
            auxiliary_ticks += regs[8];
        }
        assert(polls == input_rate && whole_angle == 30 && auxiliary_ticks == 30);
    }
    for (U32 map_flags : {0u, 0x100u, 0x10000u}) {
        for (unsigned target : {30u, 48u, 60u, 73u, 90u, 120u}) {
            enter(0x63a270);
            m.words[menu + 0x78c] = map_flags;
            N::target_hz = target;
            enter(0x639de4);
            const unsigned hz = std::max(60u, target);
            assert(N::scene == (map_flags == 0x10000 ? N::Scene::WarpMap : N::Scene::Map));
            assert(regs[0] == 1 && N::TargetHz() == hz);
            C::enabled = C::present_60 = true;
            assert(!C::ReplayEnabled() && !C::PresentPairs());
            C::enabled = C::present_60 = false;
            assert(N::Active() && N::TargetHz() == hz);
            unsigned aux = 0, window_wait = 0, fade = 0, hold = 0, floor = 30;
            float distance = 0, floor_x = 0, floor_y = 0;
            regs[4] = menu;
            m.words[menu + 0x40] = std::bit_cast<U32>(-2.f);
            for (unsigned i = 1; i <= hz; ++i) {
                run(N::PollControls);
                assert(regs[15] == 0x107254);
                run(N::AuxiliaryUpdate);
                aux += regs[8];
                run(N::MapLayout);
                run(N::MapCloseLayout);
                assert(std::bit_cast<float>(fp[18]) == 1.f/hz && fp[18] == fp[16]);
                run(N::MapStickX);
                distance += std::bit_cast<float>(fp[0]);
                assert(std::abs(distance - i*240.f/hz) < .0004f);
                regs[0] = window_wait;
                run(N::MapMessageWait);
                window_wait = regs[0];
                assert(window_wait == 30*i/hz);
                regs[0] = hold;
                run(N::MapTouchHold);
                hold = std::min(regs[0], 8u);
                assert(hold == std::min(30*i/hz, 8u));
                regs[0] = fade;
                run(N::MapFadeIn);
                fade = regs[0];
                fp[0] = fade;
                run(N::MapFadeValue);
                assert(std::abs(std::bit_cast<float>(fp[0]) - std::min(i*30.f/hz,5.f)) < 1e-5f);
                regs[0] = floor;
                fp[1] = std::bit_cast<U32>(1.f);
                run(N::MapFloorTick);
                floor = regs[0];
                floor_x += std::bit_cast<float>(fp[1]);
                run(N::MapFloorY);
                floor_y += std::bit_cast<float>(fp[1]);
                assert(floor == 30-i*30/hz);
            }
            assert(aux == 30 && std::abs(floor_x-30.f) < .0001f && std::abs(floor_y+60.f) < .0002f);
            regs[1] = 0xffff;
            run(N::RepeatThresholds);
            assert(regs[0] == (64*hz+15)/30 && regs[3] == (320*hz+15)/30);
            for (unsigned i = 1; fade && i <= hz; ++i) {
                regs[0] = fade;
                run(N::MapFadeOut);
                fade = regs[0];
                assert(fade == unsigned(std::max(0,5-int(i*30/hz))));
            }
            assert(!fade);
            if (N::scene == N::Scene::WarpMap) {
                C::enabled = C::present_60 = true;
                enter(0);
                assert(!N::Active() && regs[0] == 2 && C::ReplayEnabled() && C::PresentPairs());
                fp[16] = std::bit_cast<U32>(1.f / 30);
                regs[0] = menu;
                run(N::Timestep);
                assert(m.words.at(menu + 0x170) == fp[16] && std::bit_cast<float>(fp[16]) == 1.f / 30);
                C::enabled = C::present_60 = false;
            }
        }
    }
    N::target_hz = 30;
    MM3D::InterpolationRate::match_display = true;
    MM3D::InterpolationRate::display_hz = 119.88f;
    assert(N::TargetHz() == 120);
    MM3D::InterpolationRate::match_display = false;
    MM3D::InterpolationRate::display_hz = 60;
    // The native menu deadline and layout timestep return to gameplay on exit.
    m.words.erase(menu + 0x78c);
    assert(N::Current(m) == N::Scene::Other);
    for (U32 vtable : {0x639de4u, 0u}) {
        enter(vtable);
        assert(!N::Active() && regs[0] == 2 && !N::PauseLayout(N::scene));
        run(N::GearLayout);
        assert(std::bit_cast<float>(fp[16]) == 1.f/30);
        run(N::GearCloseLayout);
        assert(std::bit_cast<float>(fp[16]) == 1.f/30);
        run(N::PollControls);
        assert(regs[14] == N::Sites[N::PollControls].pc+4 && regs[15] == 0x107254);
        regs[0] = 10;
        run(N::PreviewTick);
        assert(regs[0] == 11);
        fp[0] = 0xffffffffu;
        run(N::PreviewAngle);
        assert(std::bit_cast<float>(fp[0]) == -1.f);
        run(N::EquipEase);
        assert(std::bit_cast<float>(fp[5]) == .25f);
        regs[8] = 7;
        run(N::AuxiliaryUpdate);
        assert(regs[8] == 7 && fp[0] == regs[0]);
        run(N::ItemCountdown);
        assert(regs[0] == 10);
        regs[1] = 0xffff;
        regs[3] = 5;
        run(N::RepeatThresholds);
        assert(regs[3] == 320 && regs[0] == 10);
    }
    N::target_hz = 60;
    C::enabled = replay;
    C::present_60 = pairs;
}
void SmallGameplayMapChecks(){
    namespace N=MM3D::NativeMinimap;
    Memory m;N::Hook hook;constexpr U32 state=0x6890f4,mode=0x7786f8;
    auto header=m.Alloc(0x20);m.words[0x36e2a0]=0x7781d8;m.words[state]=header;
    const auto game=m.Alloc(0xf0d8),actor=m.Alloc(0x30),room=m.Alloc(0x728);
    m.words[game+0x20dc]=actor;m.words[header]=room;m.words[header+4]=1;
    m.words[header+0x10]=std::bit_cast<U32>(1.f);
    m.words[actor+0x24]=std::bit_cast<U32>(40.f);m.words[actor+0x2c]=std::bit_cast<U32>(30.f);
    m.words[state+0x54]=0;m.words[state+0x5c]=0;
    m.words[state+0x50]=160|(180u<<16); // zoomed mode's stale player anchor
    m.words[0x727970+0x834]=0x01123456; // large markers plus unrelated packed bytes
    m.words[header+0xc]=0xfff60014; // center20,-10
    m.words[state+0x20]=std::bit_cast<U32>(.5f);
    for(unsigned zoom_mode:{1u,2u,3u})for(float rotation:{0.f,.75f,-1.5f}){
        m.words[mode]=(zoom_mode<<24)|0x123456;
        m.words[state+0x28]=std::bit_cast<U32>(rotation);
        m.words[state+0x1c]=std::bit_cast<U32>(2.f);m.words[state+0x2c]=std::bit_cast<U32>(42.f);m.words[state+0x30]=std::bit_cast<U32>(73.f);
        auto before=m.words;hook.SmallGameplayMap(m,game);
        assert(m.words[mode]==0x03123456&&m.words[state+0x1c]==m.words[state+0x20]);
        assert(std::bit_cast<float>(m.words[state+0x28])==0.f);
        assert(std::bit_cast<float>(m.words[state+0x2c])==20&&std::bit_cast<float>(m.words[state+0x30])==-10);
        assert(m.words[state+0x50]==(170u|(140u<<16))); // player projected onto overview
        assert(m.words[0x727970+0x834]==0x00123456); // small icons, neighboring fields preserved
        hook.RestoreZoom(m);assert(m.words==before);
    }
    m.words[actor+0x24]=std::bit_cast<U32>(40.5f);
    m.words[actor+0x2c]=std::bit_cast<U32>(30.75f);
    hook.SmallGameplayMap(m,game);
    MM3D::DungeonMap::Hook radar;
    for (bool rotated : {false,true}) {
        std::array<U32,8> fp{};
        const unsigned xr=rotated?2:6;
        fp[xr]=std::bit_cast<U32>(170.f); fp[5]=std::bit_cast<U32>(140.f);
        radar.RestorePlayerMarker(1,rotated?0x59c8d4:0x59ca04,fp,rotated,hook.player_xy);
        assert(std::bit_cast<float>(fp[xr])==170.25f && std::bit_cast<float>(fp[5])==140.375f);
    }
    hook.RestoreZoom(m); assert(!hook.player_xy);
    m.words[actor+0x24]=std::bit_cast<U32>(40.f);m.words[actor+0x2c]=std::bit_cast<U32>(30.f);
    // Fixed-room marker and special-scene position scaling follow native rules.
    m.words[mode]=0x02123456;m.words[room]=8|(60u<<16);m.words[room+4]=10;
    auto saved=m.words;hook.SmallGameplayMap(m,game);
    assert(m.words[state+0x50]==(180u|(130u<<16)));hook.RestoreZoom(m);assert(m.words==saved);
    m.words[room]=0;m.words[game+0xf0d4]=0x00010000;
    saved=m.words;hook.SmallGameplayMap(m,game);
    assert(m.words[state+0x50]==(350u|(275u<<16)));hook.RestoreZoom(m);assert(m.words==saved);
    m.words[game+0xf0d4]=0;
    m.words.erase(state+0x28);auto incomplete=m.words;hook.SmallGameplayMap(m,game);assert(m.words==incomplete&&hook.zoom_restore.empty());
    m.words[state+0x28]=std::bit_cast<U32>(.75f);
    m.words[mode]=0x00123456;auto before=m.words;hook.SmallGameplayMap(m,game);assert(m.words==before&&hook.zoom_restore.empty());
    m.words[mode]=0x01123456;m.words.erase(state+0x30);before=m.words;hook.SmallGameplayMap(m,game);assert(m.words==before&&hook.zoom_restore.empty());
}
void FlipPeakChecks(){
    namespace H=MM3D::HudButtons;
    Memory m;H::Hook hook;auto all=m.Widget("action_button_g");std::vector<U32> icons,nodes;
    for(const char* name:{"a_action_button","b_action_button"}){
        auto icon=m.Widget(name),layout=m.Layout("Action"),text=m.Widget("a_action_text",100,60);
        icons.push_back(icon);nodes.push_back(text);m.words[icon+0x20]=layout;m.Children(layout+8,{text});
        m.words[text+0x48]=std::bit_cast<U32>(1.2f);m.words[text+0x4c]=std::bit_cast<U32>(1.1f);
        m.words[text+0xe0]=std::bit_cast<U32>(2.4f);m.words[text+0xf4]=std::bit_cast<U32>(1.1f);
    }
    m.Children(all,icons);const auto before=m.words;
    for(float peak:{1.f,1.1f,1.2f}){
        H::flip_peak=peak;hook.frames.emplace_back();hook.AdjustPulse(m,all);
        for(auto n:nodes){assert(std::abs(std::bit_cast<float>(*m.Read(n+0xe0))-2*peak)<.0001f);
            assert(std::abs(std::bit_cast<float>(*m.Read(n+0xf4))-(1+(peak-1)*.5f))<.0001f);
            assert(std::bit_cast<float>(*m.Read(n+0xec))==100);}
        hook.End(m);assert(m.words==before);
    }
    H::Apply(H::Options{});
}
void MirroredItemBackgroundChecks(){
    namespace B=MM3D::HudItemBackground;
    namespace H=MM3D::HudAdjustments;
    for(float scale:{.5f,1.f,2.f}) {
        Memory m;B::Hook hook;
        auto layout=m.Layout("HudItemIconSet"),all=m.Widget("all");m.Children(layout+8,{all});
        const char* groups[]{"icon_item_x_g","icon_item_y_g","icon_item_1_g","icon_item_2_g"};
        const char* bases[]{"icon_x_base","icon_y_base","icon_1_base","icon_2_base"};
        std::vector<U32> nodes;std::array<U32,4> owners{},panes{},geometries{};
        const auto f=[&](U32 at,float v){m.words[at]=std::bit_cast<U32>(v);};
        const auto read=[&](U32 at){return std::bit_cast<float>(*m.Read(at));};
        for(unsigned i=0;i<4;++i) {
            auto group=m.Widget(groups[i]),base=m.Widget(bases[i]),embedded=m.Layout("ItemIconBase");
            auto pane=m.Widget("bb00_ybtn",350+i*19,55+i*11),geo=m.Alloc(0x7c);
            nodes.push_back(group);m.Children(group,{base});m.words[base+0x20]=embedded;
            m.Children(embedded+8,{pane});m.words[pane+0x28]=geo;m.words[geo+4]=6;
            owners[i]=embedded+8;panes[i]=pane;geometries[i]=geo;
            // Actual Restoration atlas rectangle, arbitrary native tint/fade
            // and world transform after HUD positioning/scaling.
            f(geo+0x14,-19);f(geo+0x18,-19);f(geo+0x20,38);f(geo+0x24,38);
            f(geo+0x28,48.f/512);f(geo+0x2c,0);f(geo+0x30,38.f/512);f(geo+0x34,38.f/256);
            m.words[geo+0x10]=0x12345000;f(pane+0xe0,scale);f(pane+0xf4,scale);
            f(pane+0xe4,.25f);f(pane+0xf0,-.25f);f(pane+0x128,.6f);f(pane+0x134,.4f);
        }
        m.Children(all,nodes);
        auto hud=m.Layout("Hud2"),hudall=m.Widget("all"),group=m.Widget("item_button_g"),set=m.Widget("item_icon_set");
        m.Children(hud+8,{hudall});m.Children(hudall,{group});m.Children(group,{set});m.words[set+0x20]=layout;
        // The real B button may share the atlas and geometry. It must retain
        // the full rectangle even while all four item instances are mirrored.
        auto actions=m.Layout("Hud"),actual_b=m.Widget("b_action_button");
        m.Children(actions+8,{actual_b});m.words[actual_b+0x28]=geometries[0];
        const auto sp=m.Alloc(0x5000)+0x5000;const auto original=m.words;
        H::Options defaults;defaults.mirror_item_buttons=false;H::Apply(defaults);
        assert(hook.Root(m,layout,layout+8,sp)==layout+8&&m.words==original);
        assert(hook.scratch.End(m)==0&&m.words==original);
        H::mirror_item_buttons=true;
        assert(hook.Root(m,actions,actions+8,sp)==actions+8&&m.words==original);hook.scratch.End(m);
        for(U32 target:{layout,hud}) {
            const auto root=hook.Root(m,target,target+8,sp);assert(root!=target+8);
            for(unsigned i=0;i<4;++i) {
                assert(*m.Read(owners[i]+0x18)==2);
                const auto list=*m.Read(owners[i]+0x14);
                for(unsigned half=0;half<2;++half) {
                    const auto pane=*m.Read(list+4*half),geo=*m.Read(pane+0x28);
                    for(U32 offset:{0xe0u,0xe4u,0xecu,0xf0u,0xf4u,0xfcu,0xd4u,0x128u,0x134u})
                        assert(*m.Read(pane+offset)==original.at(panes[i]+offset));
                    assert(read(geo+0x18)==-19.f+half*19&&read(geo+0x24)==19);
                    assert(read(geo+0x14)==-19&&read(geo+0x20)==38);
                    assert(read(geo+0x2c)==(half?19.f:38.f)/256);
                    assert(read(geo+0x34)==(half?19.f:-19.f)/256);
                    for(U32 offset:{0x10u,0x28u,0x30u})
                        assert(*m.Read(geo+offset)==original.at(geometries[i]+offset));
                }
                // Source geometry and overlaid letters/items never change.
                for(U32 offset=0;offset<0x7c;offset+=4)
                    assert(*m.Read(geometries[i]+offset)==original.at(geometries[i]+offset));
            }
            auto rendered=m.words;
            assert(hook.Root(m,layout,layout+8,root)==layout+8&&m.words==rendered);
            assert(hook.scratch.End(m)==0&&m.words==rendered);
            assert(hook.scratch.End(m)==sp&&m.words==original);
        }
        // Reject incomplete layouts or unavailable stack space without any
        // partial replacement, even if the earlier three buttons were valid.
        m.words[geometries[3]+4]=3;auto bad=m.words;
        assert(hook.Root(m,layout,layout+8,sp)==layout+8&&m.words==bad);hook.scratch.End(m);
        m.words=original;
        m.words.erase(sp-4);bad=m.words;
        assert(hook.Root(m,layout,layout+8,sp)==layout+8&&m.words==bad);hook.scratch.End(m);
        m.words=original;
        H::mirror_item_buttons=false;
        assert(hook.Root(m,layout,layout+8,sp)==layout+8&&m.words==original);hook.scratch.End(m);
    }
    H::Apply({});
}
void HudButtonChecks(){
    namespace H=MM3D::HudButtons;
    Memory m;H::Hook hook;H::Options o;o.buttons[1]={12,-5,1};o.scale=2;
    assert(!H::LoadSlot(o,0));H::SaveSlot(o,0);o.buttons[1]={30,20,1};o.scale=.5f;H::SaveSlot(o,1);
    assert(H::LoadSlot(o,0)&&o.buttons[1].x==12&&o.scale==2);
    H::Apply(o);
    auto layout=m.Layout("HudItemIconSet"),all=m.Widget("all");m.Children(layout+8,{all});
    std::vector<U32> groups;std::array<U32,4> icons{};std::array<std::array<U32,3>,4> contents{};
    const char* names[]{"icon_item_1_g","icon_item_x_g","icon_item_y_g","icon_item_2_g"};
    const char* bases[]{"btn_corner01_g","btn_x_g","btn_y_g","btn_corner03_g"};
    for(unsigned i=0;i<4;++i){icons[i]=m.Widget(names[i],300+i*10,20);groups.push_back(icons[i]);groups.push_back(m.Widget(bases[i]));}
    for(unsigned i=0;i<4;++i) {
        unsigned c=0;for(const char* name:{"letter","item","count"}) {
            contents[i][c]=m.Widget(name,301+i*10+c,21+c);++c;
        }
        m.Children(icons[i],{contents[i][0],contents[i][1],contents[i][2]});
    }
    m.Children(all,groups);auto original=m.words;
    hook.Begin(m,layout);assert(std::bit_cast<float>(*m.Read(icons[1]+0xec))==322);
    assert(std::bit_cast<float>(*m.Read(icons[1]+0xfc))==15);
    assert(std::bit_cast<float>(*m.Read(icons[1]+0xe0))==2);
    assert(*m.Read(icons[0]+0xec)==original.at(icons[0]+0xec));
    assert(std::bit_cast<float>(*m.Read(icons[0]+0xfc))==68);
    assert(std::bit_cast<float>(*m.Read(icons[3]+0xfc))==68);
    assert(std::bit_cast<float>(*m.Read(icons[0]+0xe0))==2);
    auto transformed=m.words;hook.Begin(m,layout);assert(m.words==transformed);hook.End(m);
    hook.End(m);assert(m.words==original);
    auto hud=m.Layout("Hud2"),hudall=m.Widget("all"),buttons=m.Widget("item_button_g"),set=m.Widget("item_icon_set");
    m.Children(hud+8,{hudall});m.Children(hudall,{buttons});m.Children(buttons,{set});m.words[set+0x20]=layout;
    original=m.words;hook.Begin(m,hud);assert(std::bit_cast<float>(*m.Read(icons[1]+0xec))==322);hook.End(m);assert(m.words==original);
    auto actions=m.Layout("Hud"),action_all=m.Widget("all"),action_group=m.Widget("action_button_g");
    auto a=m.Widget("a_action_button",360,30),b=m.Widget("b_action_button",340,50);
    m.Children(actions+8,{action_all});m.Children(action_all,{action_group});m.Children(action_group,{a,b});
    o.buttons[0]={-15,12,1};o.buttons[3]={-20,18,1};H::Apply(o);original=m.words;
    hook.Begin(m,actions);assert(std::bit_cast<float>(*m.Read(a+0xec))==345);
    assert(std::bit_cast<float>(*m.Read(b+0xfc))==68);
    assert(std::bit_cast<float>(*m.Read(a+0xe0))==2&&std::bit_cast<float>(*m.Read(b+0xe0))==2);
    hook.End(m);assert(m.words==original);
    o.diamond={true,200,100,30,35};H::SaveSlot(o,2);o.diamond.spacing=0;
    assert(H::LoadSlot(o,2)&&o.diamond.spacing==30&&o.diamond.rotation==35);
    for(float gap:{0.f,30.f})for(float angle:{0.f,35.f,90.f}){
        o.diamond.spacing=gap;o.diamond.rotation=angle;H::Apply(o);original=m.words;
        hook.Begin(m,layout);
        std::array<std::array<float,2>,4> xy{};
        for(unsigned i=0;i<4;++i){xy[i]={std::bit_cast<float>(*m.Read(icons[i]+0xec)),std::bit_cast<float>(*m.Read(icons[i]+0xfc))};
            assert(std::abs(std::hypot(xy[i][0]-200,xy[i][1]-100)-gap)<.001f);}
        assert(std::abs(std::hypot(xy[0][0]-xy[2][0],xy[0][1]-xy[2][1])-2*gap)<.001f);
        hook.End(m);assert(m.words==original);
    }
    // Both individual layouts and saved diamond layouts exchange complete
    // groups without changing stored coordinates, native data, or X/Y/A/B.
    o.buttons[4]={13,17,1};o.buttons[5]={-23,37,1};
    for(bool diamond:{false,true})for(bool clicks:{false,true,false}) {
        o.diamond.enabled=diamond;o.diamond.spacing=31;o.diamond.rotation=25;
        H::SaveSlot(o,1);const auto saved=o.presets[1];H::Apply(o);
        MM3D::StickControls::Configure(clicks);original=m.words;
        hook.Begin(m,layout);
        for(unsigned n:{0u,3u}) {
            const unsigned index=n==0?4:5,slot=MM3D::StickControls::ItemLayoutIndex(index,4);
            const unsigned source=slot==4?0:3;
            const auto target=diamond?H::DiamondPoint(slot,o.diamond):
                std::array<float,2>{300.f+source*10+o.buttons[slot].x,20+o.buttons[slot].y};
            assert(std::abs(std::bit_cast<float>(*m.Read(icons[n]+0xec))-target[0])<.001f);
            assert(std::abs(std::bit_cast<float>(*m.Read(icons[n]+0xfc))-target[1])<.001f);
            for(unsigned c=0;c<3;++c) {
                assert(std::abs(std::bit_cast<float>(*m.Read(contents[n][c]+0xec))-(target[0]+(1+c)*o.scale))<.001f);
                assert(std::abs(std::bit_cast<float>(*m.Read(contents[n][c]+0xfc))-(target[1]+(1+c)*o.scale))<.001f);
            }
        }
        hook.End(m);assert(m.words==original);
        assert(H::LoadSlot(o,1)&&o.buttons[4].x==saved[4].x&&o.buttons[5].y==saved[5].y);
    }
    MM3D::StickControls::Configure(false);H::Apply(H::Options{});
}
void FullscreenEffectsChecks(){
    namespace W=MM3D::WidescreenProbe;
    W::Stop();W::saved_draws.clear();
    auto bloom=W::TransitionOverlay;bloom.textures=3;bloom.blend=65553;bloom.depth=3905;
    auto blur=bloom;blur.blend=65654;
    W::saved_draws={bloom,blur};
    assert(W::Observe(W::TransitionOverlay,{}));assert(W::Observe(bloom,{}));assert(W::Observe(blur,{}));
    auto other=blur;other.vertices=18;assert(!W::Observe(other,{}));
    W::saved_draws.erase(W::saved_draws.begin()+1);
    assert(W::Observe(bloom,{}));assert(!W::Observe(blur,{}));assert(W::Observe(W::TransitionOverlay,{}));
    W::candidates={{blur,1,{}}};W::selected=0;W::test_until=W::Now()+1000;
    assert(W::Observe(blur,{}));assert(W::Observe(bloom,{}));W::Stop();
    assert(!W::Observe(blur,{}));assert(W::Observe(bloom,{}));
    W::saved_draws.clear();W::candidates.clear();
}
void SongResetChecks(){
    namespace R=MM3D::SongReset;
    Memory m;R::Hook hook;R::Options o;o.poses[R::Items]={10,20,.5f};R::Apply(o);
    auto panel=m.Layout("ReturnToStart"),all=m.Widget("all");m.Children(panel+8,{all});
    std::vector<U32> children;
    for(const char* name:{"item_set_pos_g","item_panel_g","right_base_g","under_set_icon_g","under_set_panel_g",
        "lost_item_base_bin00","lost_item_base_bin01","lost_item_base_bin02","lost_item_base_bin03","lost_item_base_bin04","lost_item_base_bin05","lost_item_base_bin06","lost_item_base_bow"})children.push_back(m.Widget(name,100,100));
    m.Children(all,children);hook.panel=panel;hook.frame=o.poses;hook.pass=3;auto before=m.words;
    hook.Begin(m,panel);assert(std::bit_cast<float>(*m.Read(children[0]+0xec))==60);
    assert(std::bit_cast<float>(*m.Read(children[12]+0xec))==60);
    assert(std::bit_cast<float>(*m.Read(children[2]+0xec))==140);
    hook.End(m);assert(m.words==before);
    auto bg=m.Layout("CommonBottomBg");m.Brown(bg);
    auto manager=m.Alloc(40),bottom=m.Alloc(0x848),top=m.Alloc(0x848),bf=m.Alloc(0x848),bt=m.Alloc(0x848);
    m.words[manager+28]=bottom;m.words[manager+20]=top;m.words[manager+24]=bf;m.words[manager+12]=bt;
    m.Queue(bottom,{panel});m.Queue(bf,{bg});
    const auto old_width=shadow_width.load(),old_opacity=shadow_opacity.load();shadow_width=1;shadow_opacity=1;
    hook.Pass(m,manager,4);assert(hook.panel==panel);assert(*m.Read(bottom+0x844)==0);
    assert(*m.Read(bt+0x804)==26);assert(hook.helper.helper.brown_shadow_steps==24);
    const auto message=m.Layout("MessageWindow"),other=m.Layout("Other");
    assert(hook.IsDescription(m,message));assert(!hook.IsDescription(m,other));
    R::enabled=false;assert(!hook.IsDescription(m,message));R::enabled=true;
    hook.pass=1;before=m.words;
    for(unsigned i=0;i<26;++i){hook.Begin(m,bg);hook.End(m);assert(m.words==before);}
    hook.Pass(m,manager,4);assert(!hook.IsDescription(m,message));
    shadow_width=old_width;shadow_opacity=old_opacity;R::Apply(R::Options{});
}
void BannerChecks(){
    namespace B=MM3D::Banners;
    Memory m;B::Hook hook;B::Options o;
    const auto layout=m.Layout("Telop"),all=m.Widget("all"),text=m.Widget("text"),plate=m.Widget("plate");
    m.Children(layout+8,{all});m.Children(all,{text,plate});
    std::vector<U32> texts,plates,panes;
    for(unsigned i=0;i<2;++i){
        auto t=m.Widget(i?"e_time_telop_text_anim":"e_map_telop_text_anim");texts.push_back(t);
        auto a=m.Widget(i?"timeTelop_anim":"mapTelop_anim");plates.push_back(a);
        auto p=m.Widget(i?"timeTelop_pane00":"mapTelop_pane00");panes.push_back(p);m.Children(a,{p});
        for(U32 off:{0x128u,0x12cu,0x130u,0x134u})m.words[p+off]=std::bit_cast<U32>(.75f);
        o.parts[i].brightness=.64f;o.parts[i].height=1.5f;o.parts[i].text_scale=.8f;
    }
    m.Children(text,texts);m.Children(plate,plates);B::Apply(o);const auto before=m.words;
    hook.Begin(m,layout,true);
    for(unsigned i=0;i<2;++i){const auto p=panes[i];
        assert(std::abs(std::bit_cast<float>(*m.Read(p+0xec))+400.f/30)<.0001f);
        assert(std::abs(std::bit_cast<float>(*m.Read(p+0xe0))*400+std::bit_cast<float>(*m.Read(p+0xec))-413.33333f)<.0001f);
        assert(std::abs(std::bit_cast<float>(*m.Read(p+0x128))-.48f)<.0001f);
        assert(*m.Read(p+0x134)==before.at(p+0x134));
    }
    hook.End(m);assert(m.words==before);
    for (bool wide : {false, true}) {
        for (float darkness : {0.f, .4f, 1.f}) {
            MM3D::HudAdjustments::Options options;
            options.banner_darkness = darkness;
            MM3D::HudAdjustments::Apply(options);
            hook.Begin(m, layout, wide);
            for (unsigned i = 0; i < panes.size(); ++i) {
                for (U32 offset : {0x128u, 0x12cu, 0x130u}) {
                    const auto channel = panes[i] + offset;
                    const float original = std::bit_cast<float>(before.at(channel));
                    assert(std::bit_cast<float>(*m.Read(channel)) == original * (1.f - darkness));
                    if (darkness == 0.f)
                        assert(*m.Read(channel) == before.at(channel));
                }
                assert(*m.Read(panes[i]+0x134) == before.at(panes[i]+0x134));
            }
            hook.End(m);
            assert(m.words == before);
        }
    }
    // Test each control independently, including the two endpoints and widescreen.
    B::Apply({});
    for (bool wide : {false, true}) for (float height : {.5f, .7f, 1.f})
        for (float scale : {.5f, 1.f, 1.5f}) {
            MM3D::HudAdjustments::Options options;
            options.time_banner_height = height;
            options.time_banner_text_scale = scale;
            MM3D::HudAdjustments::Apply(options);
            hook.Begin(m, layout, wide);
            const auto at = [&](U32 addr) { return std::bit_cast<float>(*m.Read(addr)); };
            const auto y = [&](U32 node, float v) { return at(node+0xf4)*v + at(node+0xfc); };
            assert(std::abs(y(panes[1],75) - (120-45*height)) < .0001f);
            assert(std::abs(y(panes[1],165) - (120+45*height)) < .0001f);
            assert(std::abs(y(texts[1],120) - 120) < .0001f);
            assert(std::abs(at(texts[1]+0xe0)*200 + at(texts[1]+0xec) - 200) < .0001f);
            assert(at(texts[1]+0xe0) == scale && at(texts[1]+0xf4) == scale);
            assert(y(panes[0],75) == 75 && y(texts[0],66) == 66);
            hook.End(m);
            assert(m.words == before);
        }
    B::Apply(o);
    MM3D::HudAdjustments::Options hud;hud.banner_darkness=.68f;hud.player.banner_y=24;MM3D::HudAdjustments::Apply(hud);
    hook.Begin(m,layout,false);
    for(unsigned i=0;i<panes.size();++i) {
        const auto pane=panes[i];
        assert(std::abs(std::bit_cast<float>(*m.Read(pane+0x128))-.24f)<.0001f);
        assert(*m.Read(pane+0x134)==before.at(pane+0x134));
        const float offset=i?0.f:24.f;
        const float center = i ? 120.f : 66.f;
        const float height = i ? 1.5f * .88f : 1.5f;
        const float scale = i ? .8f * .95f : .8f;
        assert(std::abs(std::bit_cast<float>(*m.Read(pane+0xfc))-(center*(1.f-height)+offset))<.0001f);
        assert(std::abs(std::bit_cast<float>(*m.Read(texts[i]+0xfc))-(center*(1.f-scale)+offset))<.0001f);
    }
    hook.End(m);assert(m.words==before);MM3D::HudAdjustments::Apply({});
    hook.Begin(m,layout,false);assert(std::bit_cast<float>(*m.Read(panes[0]+0xe0))==1);hook.End(m);assert(m.words==before);
    {
        namespace T=MM3D::NativeStartup;
        const U32 glyphs=m.Widget("e_map_telop_text");
        m.Children(texts[0],{glyphs});
        const auto bits=[](float n){return std::bit_cast<U32>(n);};
        const auto value=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
        m.Write(text+0xec,bits(12));m.Write(text+0xfc,bits(4));
        m.Write(texts[0]+0xec,bits(17));m.Write(texts[0]+0xfc,bits(9));
        m.Write(glyphs+0xec,bits(57));m.Write(glyphs+0xfc,bits(75));m.Write(glyphs+0x134,bits(.6f));
        for(auto [addr,word]:T::FadeGuards)m.words[addr]=word;
        const U32 quad=m.Alloc(0x248);
        m.Write(quad+0xc,bits(400));m.Write(quad+0x10,bits(240));
        m.words[T::FadeManager+8]=1;m.words[T::FadeManager+0x338]=quad;
        for(unsigned q=0;q<8;++q)m.words[T::FadeManager+0x14+4*q]=0;
        for(auto rgb:{std::array{0.f,0.f,0.f},std::array{1.f,1.f,1.f},std::array{1.f,.5f,1.f}})
        for(unsigned q:{2u,4u,7u})for(bool settled:{false,true})for(float alpha:{0.f,59.f/255.f,1.f,94.f/255.f,0.f}) {
            m.words[T::FadeManager+0x14+4*q]=1;m.words[T::FadeManager+0x578+0x600*q]=quad;
            for(unsigned c=0;c<3;++c)m.Write(quad+0x160+4*c,bits(rgb[c]));
            m.Write(quad+0x16c,bits(alpha));o.settled_location_text=settled;B::Apply(o);
            const auto saved=m.words;hook.Begin(m,layout,false);
            const float vis=q==7 || rgb[0]!=rgb[1]?1.f:1-alpha;
            assert(value(glyphs+0x134)==.6f*vis && value(panes[0]+0x134)==.75f*vis && value(panes[1]+0x134)==.75f);
            assert(std::abs(value(glyphs+0xec)-(8+.8f*(settled?52:57)))<.0001f);
            assert(std::abs(value(glyphs+0xfc)-(13.2f+.8f*(settled?70:75)))<.0001f);
            hook.End(m);assert(m.words==saved);
            m.words[T::FadeManager+0x14+4*q]=0;
        }
        assert(T::TopVisibility(m)==1.f);
        m.words=before;o.settled_location_text=false;B::Apply(o);
    }
    const auto other=m.Layout("Other");const auto unrelated=m.words;hook.Begin(m,other,true);assert(m.words==unrelated);hook.End(m);
    m.words[panes[1]+0x128]=0x7fc00000;const auto invalid=m.words;hook.Begin(m,layout,true);assert(m.words==invalid);hook.End(m);
    B::Apply(B::Options{});
    for(const char* name:{"MenuItem","MenuMask","MenuCollect","MenuQuestlist","MenuSchedule","MenuMapDungeon","UpWorldMapHud"}) {
        Memory q;B::Hook router;const auto manager=q.Alloc(0x24);
        std::array<U32,4> queues;
        for(unsigned i=0;i<4;++i){queues[i]=q.Alloc(0x848);q.words[manager+8+4*i]=queues[i];}
        const auto menu=q.Layout(name),banner=q.Layout("Telop"),back=q.Layout("CommonBottomBg"),scene=q.Layout("UpCommonBG"),other=q.Layout("Other");
        q.Queue(queues[0],{scene,back});q.Queue(queues[3],{menu,banner,other});
        auto original=q.words;router.Pass(q,manager,3);assert(q.words==original);
        router.Pass(q,manager,0);
        assert(*q.Read(queues[0]+0x808)==2&&*q.Read(queues[0]+0x844)==2);
        assert(*q.Read(queues[0]+0x84)==scene&&*q.Read(queues[0]+0x88)==back);
        assert(*q.Read(queues[3]+0x808)==2&&*q.Read(queues[3]+0x844)==2);
        assert(*q.Read(queues[3]+0x84)==menu&&*q.Read(queues[3]+0x88)==other);
        auto routed=q.words;router.Pass(q,manager,0);assert(q.words==routed);
        q.words=original;q.Queue(queues[3],{banner,other});auto gameplay=q.words;
        router.Pass(q,manager,0);assert(q.words==gameplay&&router.owner==banner);
        MM3D::BannerInterpolation::Publish(700,90,router.owner);
        assert(MM3D::CpuInterpolation::CaptureShader(0x9b343fea686d98e0ULL,
            0xac22b79e29209c01ULL,96,-93,700,90));
        q.Queue(queues[3],{other});router.Pass(q,manager,0);assert(!router.owner);
        MM3D::BannerInterpolation::Publish(701,90,router.owner);
        assert(!MM3D::CpuInterpolation::CaptureShader(0x9b343fea686d98e0ULL,
            0xac22b79e29209c01ULL,96,-93,701,90));
        q.words=original;q.Queue(queues[0],std::vector<U32>(32,back));auto full=q.words;
        router.Pass(q,manager,0);assert(*q.Read(queues[0]+0x844)==32&&*q.Read(queues[3]+0x844)==2);
        q.words=original;q.words.erase(queues[0]+0x84);auto invalid=q.words;
        router.Pass(q,manager,0);assert(q.words==invalid);
        q.words=original;q.Queue(queues[0],{});q.Queue(queues[2],{banner});q.Queue(queues[3],{menu});
        router.Pass(q,manager,0);
        assert(*q.Read(queues[0]+0x844)==0);
        assert(*q.Read(queues[2]+0x844)==0&&*q.Read(queues[3]+0x844)==1);
        // Also remove banners already in the backdrop queue, preserving
        // other draws and the banner object's state for resumed gameplay.
        q.words=original;q.Queue(queues[0],{scene,banner,back});
        router.Pass(q,manager,0);
        assert(*q.Read(queues[0]+0x844)==2&&*q.Read(queues[0]+0x84)==scene&&*q.Read(queues[0]+0x88)==back);
        for(U32 at=banner;at<banner+0x100;at+=4)
            if(original.contains(at))assert(q.words.at(at)==original.at(at));

    }
}
void DoubleTimeChecks() {
    namespace D=MM3D::DoubleTime;
    for(unsigned day=0;day<3;++day){
        Memory m;D::Hook hook;D::Options o;o.poses[D::Timeline]={60,20,1.5f};D::Apply(o);
        const auto panel=m.Layout("LapTimeSong",0,0,0x240),all=m.Widget("all");
        m.Children(panel+8,{all});m.words[panel+0x220]=day;hook.panel=panel;hook.frame=o.poses;hook.pass=3;
        std::vector<U32> groups;U32 base=0,link=0;
        for(const char* n:{"message_g","link_icon_g","disp_time_g","sche_base_g","popup_window00_g","btn_advance_g","btn_quit_g","touch_rect_center_l","touch_rect_link_l"}){
            auto node=m.Widget(n,10,30);groups.push_back(node);
            if(std::string(n)=="sche_base_g")base=node;
            if(std::string(n)=="link_icon_g")link=node;
        }
        m.Children(all,groups);
        const auto embed=m.Widget("sche_base_l"),layout=m.Layout("ScheBaseBottom"),days=m.Widget("all");
        m.Children(base,{embed});m.words[embed+0x20]=layout;m.Children(layout+8,{days});
        std::vector<U32> cards;for(const char* n:{"sche_base0","sche_base1","sche_base2"})cards.push_back(m.Widget(n));
        m.Children(days,cards);const auto original=m.words;
        hook.Begin(m,panel);
        assert(std::bit_cast<float>(*m.Read(link+0xec))==75.f);
        assert(std::bit_cast<float>(*m.Read(link+0xfc))==65.f);
        for(unsigned i=0;i<3;++i)assert((*m.Read(cards[i]+0xd4)&1)==unsigned(i==day));
        hook.End(m);assert(m.words==original);
        hook.pass=5;hook.Begin(m,panel);assert(m.words==original);hook.End(m);
        hook.pass=3;m.words[panel+0x220]=3;const auto invalid=m.words;
        hook.Begin(m,panel);assert(m.words==invalid);hook.End(m);
        m.words=original;
        const auto manager=m.Alloc(40),bottom=m.Alloc(0x848),top=m.Alloc(0x848),bgfrom=m.Alloc(0x848),bgto=m.Alloc(0x848);
        m.words[manager+28]=bottom;m.words[manager+20]=top;m.words[manager+24]=bgfrom;m.words[manager+12]=bgto;
        const auto bg=m.Layout("CommonBottomBg"),other=m.Layout("Unrelated");
        m.Queue(bottom,{panel,other});m.Queue(bgfrom,{bg});
        hook.Pass(m,manager,4);assert(hook.panel==panel&&hook.background==bg);
        assert(*m.Read(bottom+0x808)==1&&*m.Read(bottom+0x84)==other);
        assert(*m.Read(top+0x840)==1&&*m.Read(top+4+15*0x80)==panel);
        assert(*m.Read(bgto+0x804)==1&&*m.Read(bgto+4)==bg);
        const auto players=m.Alloc(4),player=m.Alloc(0x20),animation=m.Alloc(0x10);
        m.words[panel+0x14c]=players;m.words[panel+0x150]=1;m.words[players]=player;
        m.words[player+0xc]=animation;
        for(bool closing:{false,true}) {
            m.words[animation+8]=m.String(closing?"out_menu_lap_time_song_anim":"in_menu_lap_time_song_anim");
            for(float f:{0.f,1.f,2.f,4.f,8.f}) {
                m.words[player+0x10]=std::bit_cast<U32>(f);
                const float t=std::min(f/4.f,1.f);
                assert(std::abs(hook.ShadeAlpha(m)-.30f*(closing?1-t:t))<.0001f);
            }
        }
        const auto plate=m.Widget("shade_source"),geometry=m.Alloc(0x7c);
        m.words[plate+0x28]=geometry;m.words[geometry+4]=6;m.Children(bg+8,{plate});
        m.Alloc(8);if(m.next&7)m.Alloc(4);
        const auto stack=m.Alloc(0x1000)+0x1000;
        hook.shade_alpha=.30f;hook.pass=1;const auto untouched=m.words;
        const auto root=hook.ShadeRoot(m,bg,bg+8,stack);
        assert(root==stack-0x800);
        assert(m.words[root+0x140]==bg+8&&m.words[root+0x144]==root+0x180);
        assert(std::bit_cast<float>(m.words[root+0x180+0x134])==.30f);
        assert(m.words[root+0x2c0+0x10]==0); // untextured overlay
        assert(hook.shade_scratch.End(m)==stack&&m.words==untouched);
        for(unsigned screen:{3u,5u}) {
            hook.pass=screen;assert(hook.ShadeRoot(m,bg,bg+8,stack)==bg+8);
            hook.shade_scratch.End(m);assert(m.words==untouched);
        }
        hook.pass=1;hook.shade_alpha=0;
        assert(hook.ShadeRoot(m,bg,bg+8,stack)==bg+8);
        hook.shade_scratch.End(m);assert(m.words==untouched);
    }
    D::Apply(D::Options{});
}
void LoadingIconChecks() {
    namespace T=MM3D::NativeStartup;
    Memory m;T::LoadingIconHook hook;T::Apply(T::Options{});
    const auto layout=m.Layout("Throbber",360,200),all=m.Widget("all"),activity=m.Widget("activity_pane",370,210);
    m.Children(layout+8,{all});m.Children(all,{activity});
    const auto original=m.words;
    for(unsigned i=0;i<2;++i) {
        T::Apply(T::Options{});m.words=original;hook.Begin(m,layout);assert(m.words==original);hook.End(m);
        T::Options o;o.loading_icon={20,-10,.5f};T::Apply(o);
        hook.Begin(m,layout);
        assert(std::bit_cast<float>(m.words[activity+0xec])==385.f);
        assert(std::bit_cast<float>(m.words[activity+0xfc])==195.f);
        assert(std::bit_cast<float>(m.words[activity+0xe0])==.5f);
        hook.End(m);assert(m.words==original);
    }
    m.words=original;const auto other=m.Layout("NotThrobber",360,200);const auto before=m.words;
    hook.Begin(m,other);hook.End(m);assert(m.words==before);
    T::Options o;o.loading_icon={0,0,1};T::Apply(o);
}
void PressStartChecks() {
    namespace T=MM3D::NativeStartup;
    {
        using namespace MM3D::ClassicSaving;
        float elapsed=0;
        // Slow guest loading must not expire the cover or restore music gain.
        for(int i=0;i<6000;++i)assert(TitleHandoffAlpha(elapsed,.1f,false)==1.f);
        assert(elapsed==0);
        Memory guest;T::Hook logo_hook;
        logo_hook.skeleton=guest.Alloc(64);logo_hook.matrices=guest.Alloc(13*48);
        for(unsigned i=0;i<8;++i)guest.words[logo_hook.matrices+3*48+i*4]=0;
        exit_fade=ExitFade::In;exit_title_ready=false;
        logo_hook.Matrix(guest,0,3);assert(!exit_title_ready);
        logo_hook.Matrix(guest,logo_hook.skeleton,3);assert(exit_title_ready);
        for(int i=0;i<4;++i)assert(TitleHandoffAlpha(elapsed,.1f,true)==1.f);
        for(int i=0;i<8;++i)TitleHandoffAlpha(elapsed,.1f,true);
        assert(TitleHandoffAlpha(elapsed,.1f,true)==0.f);
        exit_fade=ExitFade::Idle;exit_title_ready=false;
        logo_hook.Matrix(guest,logo_hook.skeleton,3);assert(!exit_title_ready);
    }
    Memory m;T::PressHook hook;T::Apply(T::Options{});
    auto layout=m.Layout("MenuStartup"),all=m.Widget("all");
    auto fx=m.Widget("logo_press_start_fx_g",160,128),text=m.Widget("logo_press_start_g",160,128),home=m.Widget("home_menu_text_g",160,227);
    m.Children(layout+8,{all});m.Children(all,{fx,text,home});
    auto manager=m.Alloc(32),bottom=m.Alloc(0x848),top=m.Alloc(0x848);
    m.words[manager+28]=bottom;m.words[manager+20]=top;m.Queue(bottom,{layout});
    const auto original=m.words;
    for(unsigned repeat=0;repeat<2;++repeat) {
        m.words=original;hook.Pass(m,manager,5);assert(hook.active);
        assert(m.words[top+0x844]==1&&m.words[bottom+0x844]==1);
        const auto queued=m.words;
        hook.Begin(m,layout);assert(!(m.words[fx+0xd4]&1)&&!(m.words[text+0xd4]&1));
        assert(m.words[home+0xd4]==15);hook.End(m);assert(m.words==queued);
        hook.Pass(m,manager,3);hook.Begin(m,layout);
        for(auto node:{fx,text}) {
            assert(std::bit_cast<float>(m.words[node+0xec])==200);
            assert(std::bit_cast<float>(m.words[node+0xfc])==190);
            assert(m.words[node+0x100]==original.at(node+0x100));
        }
        assert(!(m.words[home+0xd4]&1));hook.End(m);assert(m.words==queued);
    }
    // Classic owl handoff hides both prompt branches in every fade phase,
    // restores their flags after drawing, and returns to normal in Idle.
    namespace C=MM3D::ClassicSaving;
    for(auto phase:{C::ExitFade::Out,C::ExitFade::Black,C::ExitFade::In,C::ExitFade::Idle}) {
        C::exit_fade=phase;m.words=original;hook.Pass(m,manager,5);
        const auto queued=m.words;
        hook.Begin(m,layout);
        assert(m.words[home+0xd4]==15);
        assert(!(m.words[fx+0xd4]&1)&&!(m.words[text+0xd4]&1));
        hook.End(m);assert(m.words==queued);
        hook.Pass(m,manager,3);hook.Begin(m,layout);
        for(auto node:{fx,text})assert(bool(m.words[node+0xd4]&1)==(phase==C::ExitFade::Idle));
        hook.End(m);assert(m.words==queued);
    }
    // Actual native queue7 full-screen covers, including the initial black frame.
    m.words=original;
    for(auto [address,word]:T::FadeGuards)m.words[address]=word;
    auto quad=m.Alloc(0x244);
    m.words[T::FadeManager+8]=1;m.words[T::FadeManager+0x338]=quad;
    m.words[T::FadeManager+0x30]=1;m.words[T::FadeManager+0x2f78]=quad;
    m.words[quad+0xc]=std::bit_cast<U32>(320.f);m.words[quad+0x10]=std::bit_cast<U32>(240.f);
    auto pane=m.Widget("logo_press_start_pane",160,128);m.Children(text,{pane});
    for(auto node:{text,fx,pane})for(U32 offset:{0x128u,0x12cu,0x130u,0x134u})
        m.words[node+offset]=std::bit_cast<U32>(.8f);
    const auto fade_original=m.words;
    for(float cover:{1.f,.5f,0.f,.75f,1.f}) {
        m.words=fade_original;m.words[quad+0x16c]=std::bit_cast<U32>(cover);
        hook.Pass(m,manager,5);assert(hook.active);
        const auto queued=m.words;hook.Pass(m,manager,3);hook.Begin(m,layout);
        for(auto node:{text,fx,pane})for(U32 offset:{0x128u,0x12cu,0x130u,0x134u})
            assert(std::bit_cast<float>(m.words[node+offset])==.8f*(1-cover));
        assert(m.words[home+0x134]==queued.at(home+0x134));
        hook.End(m);assert(m.words==queued);
    }
    // Both the idle face and selection flash retain native opacity under a colored tint.
    T::Options tinted;tinted.press_color={.25f,1.f,0.f};T::Apply(tinted);
    m.words=fade_original;m.words[quad+0x16c]=std::bit_cast<U32>(.5f);
    hook.Pass(m,manager,5);hook.Pass(m,manager,3);
    const auto before_tint=m.words;hook.Begin(m,layout);
    for(auto node:{text,fx,pane}){
        assert(std::bit_cast<float>(m.words[node+0x128])==.1f);
        assert(std::bit_cast<float>(m.words[node+0x12c])==.4f);
        assert(std::bit_cast<float>(m.words[node+0x130])==0.f);
        assert(std::bit_cast<float>(m.words[node+0x134])==.4f);
    }
    hook.End(m);assert(m.words==before_tint);T::Apply(T::Options{});
    m.words=fade_original;m.words[quad+0x16c]=std::bit_cast<U32>(1.f);
    m.words[T::FadeManager+0x30]=0;assert(T::BottomVisibility(m)==1); // Stale allocated cover.
    m.words[T::FadeManager+0x30]=1;m.words[quad+0xc]=std::bit_cast<U32>(160.f);
    assert(T::BottomVisibility(m)==1); // Partial dimmer.
    m.words=fade_original;m.words[quad+0x16c]=std::bit_cast<U32>(.5f);
    auto second=m.Alloc(0x244);
    for(U32 offset:{0xcu,0x10u,0x160u,0x164u,0x168u,0x16cu})m.words[second+offset]=m.words[quad+offset];
    m.words[T::FadeManager+8]=2;m.words[T::FadeManager+0x33c]=second;
    m.words[T::FadeManager+0x30]=2;m.words[T::FadeManager+0x2f7c]=second;
    assert(T::BottomVisibility(m)==.25f);
    m.words[0x179c14]^=1;assert(T::BottomVisibility(m)==1);
    T::Options o;o.press_start={20,-30,.5f};T::Apply(o);
    m.words=original;hook.Pass(m,manager,5);hook.Pass(m,manager,3);hook.Begin(m,layout);
    assert(std::bit_cast<float>(m.words[text+0xec])==220);
    assert(std::bit_cast<float>(m.words[text+0xfc])==160);
    assert(std::bit_cast<float>(m.words[text+0xe0])==.5f);hook.End(m);
    m.words=original;m.words[all+0x18]=2;auto malformed=m.words;
    hook.Pass(m,manager,5);assert(!hook.active&&m.words==malformed);
    m.words=original;m.Queue(top,std::vector<U32>(32,home));auto full=m.words;
    hook.Pass(m,manager,5);assert(!hook.active&&m.words==full);
    m.words=original;m.Queue(bottom,{});auto absent=m.words;
    hook.Pass(m,manager,5);assert(!hook.active&&m.words==absent);
    T::Apply(T::Options{});
}
void NotebookPromptChecks() {
    namespace P=MM3D::NotebookPrompt;
    Memory m;
    const auto layout=m.Layout("MenuQuestlist"),owner=m.Alloc(0x800);
    const auto prompt=m.Layout("Pictogram"),all=m.Widget("all"),pict=m.Widget("pict"),anchor=m.Widget("disp_a_icon_n");
    m.Children(prompt+8,{all});m.Children(all,{pict});
    m.words[pict+0xdc]=0x42000100;m.words[pict+0x10c]=std::bit_cast<U32>(-10.f);
    m.words[owner+0x2a8]=prompt;m.words[owner+0x290]=anchor;m.words[prompt+0x180]=anchor;
    const auto geo=m.Alloc(0x7c),parts=m.Alloc(0x60);
    m.words[pict+0x28]=geo;m.words[geo+4]=6;m.words[geo+0x10]=parts+0xc;
    m.words[P::RegistryLiteral]=P::Registry;
    const auto panel_all=m.Widget("all"),detail=m.Widget("quest_list_detail"),text=m.Widget("description");
    m.Children(layout+8,{panel_all});m.Children(panel_all,{detail});m.Children(detail,{text});
    const auto tg=m.Alloc(0x30c),font=m.Alloc(0x14),header=m.Alloc(0x2c),pages=m.Alloc(8);
    using MM3D::PromptText::Codes;
    using MM3D::PromptText::Translate;
    std::u32string chars=U"Song listBackReturnConfirmMove cursorItemsChange tabChooseEquip to IIZR +/Zoom inout";
    namespace Fan=MM3D::FanText;
    const auto saved_fan=Fan::mounted.load();
    const auto saved_slots=Fan::slots_mask.load();
    const auto for_languages=[&](auto visit) {
        for(unsigned lang:{2u,4u,8u,0x20u,0x100u,1u})visit(lang);
        Fan::slots_mask=2;
        for(unsigned pack=1;pack<Fan::Count;++pack) {
            Fan::mounted=static_cast<Fan::Language>(pack);
            visit(2u);
        }
        Fan::mounted=saved_fan;Fan::slots_mask=saved_slots;
    };
    for_languages([&](unsigned lang) {
        for(auto label:{P::Label,P::MapLabel,P::ScheduleLabel,P::AlarmLabel,P::EventsLabel,
                        P::ScheduleDetailsLabel,std::string_view("Back"),std::string_view("Return")})
            chars+=Codes(Translate(lang,label));
    });
    for(unsigned lang:{2u,4u,8u,0x20u,0x100u}) {
        for(auto label:MM3D::MenuHelp::Labels)chars+=Codes(Translate(lang,label));
        chars+=Codes(Translate(lang,"Cancel"));
    }
    std::sort(chars.begin(),chars.end());
    chars.erase(std::unique(chars.begin(),chars.end()),chars.end());
    const auto records=m.Alloc(chars.size()*12);
    m.words[text+0x28]=tg;m.words[tg+4]=3;m.words[tg+0x28]=font;
    m.words[font+4]=header;m.words[font+0xc]=pages;m.words[font+0x10]=records;
    m.words[header+8]=8u<<16;m.words[header+12]=12;m.words[header+0x10]=1;m.words[header+0x14]=chars.size();
    m.words[header+0x1c]=4; // A8
    m.words[header+0x24]=16u<<16;m.words[header+0x28]=16;
    m.words[pages]=0x1000;m.words[pages+4]=256u|(256u<<16);
    for(unsigned i=0;i<chars.size();++i) {
        m.words[records+i*12]=unsigned(chars[i]);
        m.words[records+i*12+4]=chars[i]==' '?4:8+unsigned(chars[i])%3;
        m.words[records+i*12+8]=1u|(((i%16)|((i/16)<<8))<<16); // bearing1, tiled glyph cells
    }
    m.words[tg+0x118]=0x12000034; // Preserve neighboring text flags.
    const auto stack=m.Alloc(0x6008),sp=(stack+0x6008)&~7u;
    {
        MM3D::SongList::Options banner_options;
        banner_options.banner={20,10,1};banner_options.banner_width=89;banner_options.banner_height=18;
        MM3D::SongList::Apply(banner_options);
        MM3D::SongList::Hook songs;
        songs.layout_pose=banner_options;
        songs.panel=m.Layout("MenuMusicList");songs.pass=3;songs.column={20,30,.5f};
        auto group=m.Widget("all"),music=m.Widget("btn_music_g"),title=m.Widget("e_song_title");
        m.words[title+0x28]=tg;m.words[music+0x134]=std::bit_cast<U32>(.75f);
        m.Children(songs.panel+8,{group});m.Children(group,{music,title});m.Children(music,{pict});
        const auto ocarina=m.Layout("MenuOcarina"),oa=m.Widget("all"),message=m.Widget("message_g"),
            text_group=m.Widget("e_message_pane_g"),native_text=m.Widget("e_message_pane");
        songs.header.source_layout=ocarina;
        m.Children(ocarina+8,{oa});m.Children(oa,{message});
        m.Children(text_group,{native_text});m.words[native_text+0x28]=tg;
        std::vector<U32> children{text_group};std::array<U32,3> native_geometries{};
        unsigned pane_index=0;
        for(const char* name:{"bb_message_pane02","bb_message_pane01","bb_message_pane00"}) {
            const auto node=m.Widget(name),g=m.Alloc(0x7c);
            for(U32 off=0;off<0x7c;off+=4)m.words[g+off]=0x10000+off+pane_index;
            m.words[node+0x28]=g;m.words[g+4]=6;
            m.words[g+0x14]=std::bit_cast<U32>(-80.f);
            m.words[g+0x18]=std::bit_cast<U32>(-12.f);
            m.words[g+0x20]=std::bit_cast<U32>(160.f);
            m.words[g+0x24]=std::bit_cast<U32>(24.f);
            children.push_back(node);native_geometries[pane_index++]=g;
        }
        m.Children(message,children);
        for(float slide:{0.f,-70.f}) {
            songs.slide=slide;const auto before=m.words;
            const U32 root=songs.HeaderRoot(m,songs.panel,songs.panel+8,sp);
            assert(root!=songs.panel+8&&m.words[root+0x18]==5);
            assert(m.words[root+0x140]==songs.panel+8);
            assert(m.words[root+0x144]==root+0x1400);
            for(unsigned layer=0;layer<3;++layer)
                assert(m.words[root+0x148+layer*4]==root+0x200+layer*0x200);
            for(unsigned n=0;n<3;++n) {
                const U32 pane=root+0x200+n*0x200,g=m.words[pane+0x28];
                for(U32 off=0;off<0x7c;off+=4)assert(m.words[g+off]==m.words[native_geometries[n]+off]);
                auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
                assert(std::abs(f(pane+0xe0)-89.f/160)<.0001f);
                assert(f(pane+0xf4)==18.f/24);
                assert(std::abs(f(pane+0xec)-(20+slide+44.5f))<.0001f&&std::abs(f(pane+0xfc)-19.f)<.0001f);
                assert(f(pane+0x134)==.75f);
            }
            const U32 text_geometry=m.words[root+0x1400+0x28],records=m.words[text_geometry+0x2fc];
            assert(m.words[text_geometry+0x300]==5);
            float pen=0;unsigned i=0;
            for(char c:std::string("Songs")) {
                auto glyph=MM3D::NotebookFont::Lookup(m,font,c,pen);assert(glyph);
                glyph->words[14]=0;
                for(unsigned channel=0;channel<4;++channel)
                    assert(m.words[text_geometry+0x78+channel*4]==std::bit_cast<U32>(1.f));
                for(unsigned j=0;j<15;++j)assert(m.words[records+i*60+j*4]==glyph->words[j]);
                pen+=glyph->advance;++i;
            }
            assert(songs.header.scratch.End(m)==sp&&m.words==before);
        }
        // Independent banner controls must not follow later grid edits.
        banner_options.banner={40,25,2};MM3D::SongList::Apply(banner_options);
        songs.layout_pose=banner_options;
        songs.column={-100,100,1.5f};songs.slide=0;
        {
            const auto before=m.words;
            const auto root=songs.HeaderRoot(m,songs.panel,songs.panel+8,sp);
            assert(root!=songs.panel+8);
            const auto pane=root+0x200;
            assert(std::abs(std::bit_cast<float>(m.words[pane+0xec])-129.f)<.0001f);
            assert(std::abs(std::bit_cast<float>(m.words[pane+0xfc])-43.f)<.0001f);
            assert(std::abs(std::bit_cast<float>(m.words[pane+0xe0])-178.f/160)<.0001f);
            songs.header.scratch.End(m);assert(m.words==before);
        }
        for(unsigned pass:{1u,5u}) {
            songs.pass=pass;const auto before=m.words;
            assert(songs.HeaderRoot(m,songs.panel,songs.panel+8,sp)==songs.panel+8);
            songs.header.scratch.End(m);assert(m.words==before);
        }
        songs.pass=3;songs.header.source_layout=0;
        {
            const auto before=m.words;
            assert(songs.HeaderRoot(m,songs.panel,songs.panel+8,sp)==songs.panel+8);
            songs.header.scratch.End(m);assert(m.words==before);
        }
        songs.header.source_layout=ocarina;
        songs.pass=3;m.words[music+0x134]=0;const auto before=m.words;
        assert(songs.HeaderRoot(m,songs.panel,songs.panel+8,sp)==songs.panel+8);
        songs.header.scratch.End(m);assert(m.words==before);
    }

    {
        namespace O=MM3D::OcarinaPrompt;O::Hook hook;
        auto oc=m.Layout("MenuOcarina"),oi=m.Widget("btn_music_pane"),ot=m.Widget("e_message_pane");
        auto back=m.Widget("btn_quit_g"),music=m.Widget("btn_music_g"),list=m.Alloc(16);
        m.words[oi+0x28]=geo;m.words[ot+0x28]=tg;
        m.words[list]=oi;m.words[list+4]=ot;m.words[list+8]=back;m.words[list+12]=music;
        m.words[oc+0x154]=list;m.words[oc+0x158]=4;
        m.words[back+0x134]=std::bit_cast<U32>(.6f);m.words[music+0x134]=std::bit_cast<U32>(1.f);
        auto groups=m.Alloc(8),entries=m.Alloc(48);
        m.words[P::Registry+0x24]=m.Alloc(8); // Separate layout-name table.
        m.words[P::Registry+0x28]=groups;m.words[P::Registry+0x2c]=entries;
        m.words[groups]=12;m.words[entries+44]=parts;m.words[parts+4]=11u<<16;
        auto corner_page=m.Alloc(0x60);m.words[corner_page+4]=6u<<16;m.words[entries+6*4]=corner_page;
        auto manager=m.Alloc(0x30),bottom=m.Alloc(0x848),top=m.Alloc(0x848);
        m.words[manager+28]=bottom;m.words[manager+20]=top;m.Queue(bottom,{oc});
        auto native=m.words;hook.Pass(m,manager,5);
        assert(hook.panel==oc&&O::status==2&&m.words[top+0x844]==1);
        auto routed=m.words;
        // Original lower-screen draw remains untouched.
        assert(hook.Root(m,oc,sp,false)==oc+8);assert(!hook.End(m));assert(m.words==routed);
        hook.Pass(m,manager,3);hook.opened=std::chrono::steady_clock::now()-std::chrono::seconds(1);
        U32 root=hook.Root(m,oc,sp,false);assert(root==sp-0x25c0&&O::status==3);
        assert(m.words[root+0x18]==9);
        auto children=m.words[root+0x14];
        const U32 corner=m.words[children+32],rect=m.words[corner+0x28];
        assert(m.words[rect+0x10]==corner_page+0xc);
        assert(std::bit_cast<float>(m.words[corner+0xec])+std::bit_cast<float>(m.words[rect+0x20])==400);
        assert(std::bit_cast<float>(m.words[corner+0xfc])+std::bit_cast<float>(m.words[rect+0x24])==240);
        assert(m.words[corner+0x134]==m.words[m.words[children]+0x134]);
        for(unsigned row=0;row<2;++row) {
            U32 icon=m.words[children+row*16],label=m.words[children+row*16+4],icon_shadow=m.words[children+row*16+8],shadow=m.words[children+row*16+12];
            assert(m.words[icon_shadow+0x128]==0&&m.words[icon_shadow+0x130]==0);
            assert(std::abs(std::bit_cast<float>(m.words[icon_shadow+0x134])-.48f)<.0001f);
            assert(std::bit_cast<float>(m.words[icon_shadow+0xfc])==std::bit_cast<float>(m.words[icon+0xfc])+1);
            assert(m.words[m.words[icon_shadow+0x28]+0x28]==m.words[m.words[icon+0x28]+0x28]);
            assert(m.words[shadow+0x128]==0&&m.words[shadow+0x12c]==0&&m.words[shadow+0x130]==0);
            assert(std::abs(std::bit_cast<float>(m.words[shadow+0x134])-.48f)<.0001f);
            assert(std::abs(std::bit_cast<float>(m.words[shadow+0xec])-std::bit_cast<float>(m.words[label+0xec])-1)<.0001f);
            assert(std::bit_cast<float>(m.words[shadow+0xfc])==std::bit_cast<float>(m.words[label+0xfc])+1);
            assert(m.words[m.words[shadow+0x28]+0x2fc]==m.words[m.words[label+0x28]+0x2fc]);
            assert(std::bit_cast<float>(m.words[icon+0x134])==.6f);
            assert(std::bit_cast<float>(m.words[label+0x134])==.6f);
            U32 geometry=m.words[icon+0x28];assert(m.words[geometry+0x10]==parts+0xc);
            assert(std::bit_cast<float>(m.words[geometry+0x28])==float(row?128:208)/256);
            assert(std::bit_cast<float>(m.words[label+0xfc])==(row?222:200));
            assert(std::bit_cast<float>(m.words[label+0xec])<std::bit_cast<float>(m.words[icon+0xec]));
            assert(m.words[icon+0xec]==m.words[m.words[children]+0xec]);
        }
        assert(hook.End(m)==sp&&m.words==routed);
        {
            std::array<U32,8> positions{};
            for(bool list_view:{false,true,false}) {
                hook.list_mode=list_view;
                const auto before=m.words;const auto root=hook.Root(m,oc,sp,false);
                for(unsigned i=0;i<4;++i) {
                    const auto n=m.words[m.words[root+0x14]+(i/2)*16+(i%2)*4];
                    for(unsigned axis=0;axis<2;++axis) {
                        const auto value=m.words[n+(axis?0xfcu:0xecu)];
                        if(!positions[i*2+axis])positions[i*2+axis]=value;
                        // Back and Cancel have different widths and share a right edge.
                        if(i!=3 || axis!=0)assert(positions[i*2+axis]==value);
                    }
                }
                hook.End(m);assert(m.words==before);
            }
        }
        hook.opened=std::chrono::steady_clock::now()-std::chrono::milliseconds(100);
        root=hook.Root(m,oc,sp,false);assert(root!=oc+8);
        float a=std::bit_cast<float>(m.words[root+0x134]);assert(a>=.29f&&a<.5f);
        hook.End(m);assert(m.words==routed);
        {
            const auto saved=m.words;const auto old_hook=hook;
            const auto start=O::Hook::Clock::now();
            // Hide the buttons first, then dequeue the instrument as the song plays.
            m.words[back+0xd4]=0;
            for(int ms:{0,100,200,233}) {
                m.words[top+0x804+15*4]=0;m.words[top+0x844]=0;
                if(ms)m.Queue(bottom,{});
                hook.Pass(m,manager,5,start+std::chrono::milliseconds(ms));
                assert(MM3D::OcarinaInput::InstrumentOpen()==(ms==0));
                if(ms>=200){assert(!hook.panel && !m.words[top+0x844]);continue;}
                assert(hook.panel==oc);
                hook.Pass(m,manager,3);
                const auto before=m.words;
                const U32 r=hook.Root(m,oc,sp,false);assert(r!=oc+8);
                const U32 nodes=m.words[r+0x14];
                for(unsigned offset:{0u,4u,16u,20u,32u}) {
                    float opacity=std::bit_cast<float>(m.words[m.words[nodes+offset]+0x134]);
                    assert(std::abs(opacity-a*(1.f-ms/200.f))<.0001f);
                }
                hook.End(m);assert(m.words==before);
            }
            m.words=saved;hook=old_hook;
        }
        {
            const auto saved=m.words;const auto old_hook=hook;
            const auto songs=m.Layout("MenuMusicList"),sa=m.Widget("all"),sm=m.Widget("btn_music_g");
            m.Children(songs+8,{sa});m.Children(sa,{sm});
            m.words[sm+0x134]=std::bit_cast<U32>(.9f);
            m.words[back+0x134]=0;m.words[music+0x134]=0;
            for(unsigned bucket=0;bucket<16;++bucket){m.words[bottom+0x804+bucket*4]=0;m.words[top+0x804+bucket*4]=0;}
            m.Queue(bottom,{});m.Queue(top,{songs});
            hook.Pass(m,manager,5);assert(hook.list_mode&&hook.panel==oc&&hook.native_alpha==.9f);
            hook.Pass(m,manager,3);hook.opened=std::chrono::steady_clock::now()-std::chrono::seconds(1);
            const auto before=m.words;const auto root=hook.Root(m,oc,sp,false);
            assert(root!=oc+8);
            const auto label=m.words[m.words[root+0x14]+20],g=m.words[label+0x28];
            assert(m.words[g+0x300]==4); // Back, even when instrument buttons are hidden.
            hook.End(m);assert(m.words==before);
            m.words=saved;hook=old_hook;
        }
        {
            namespace Pic=MM3D::ShowPictograph;
            // Model the two native branches, including a populated photo pane.
            Memory scene=m;
            Pic::Hook presenter;
            const U32 page=scene.Layout("MenuPhotoPresen"),owner=scene.Alloc(0x50);
            const U32 all=scene.Widget("all"),empty=scene.Widget("dotted_line_g",160,100);
            const U32 photo=scene.Widget("presen_photo"),pane=scene.Widget("photo_pane",160,100);
            const U32 caption=scene.Widget("disp_photo_name"),a=scene.Widget("btn_decide_g"),b=scene.Widget("btn_return_l");
            scene.Children(page+8,{all});scene.Children(all,{empty,photo,caption,b,a});
            scene.Children(photo,{pane});scene.Children(caption,{ot});scene.words[pane+0x28]=geo;
            for(U32 node:{all,empty,photo,pane})scene.words[node+0x134]=std::bit_cast<U32>(1.f);
            scene.words[0x72f5c4]=owner;scene.words[owner]=0x63a904;scene.words[owner+0x28]=page;
            const U32 src=scene.Alloc(0x848),dst=scene.Alloc(0x848);
            scene.words[manager+28]=src;scene.words[manager+20]=dst;
            scene.words[src+4]=oc;scene.words[src+8]=page;scene.words[src+12]=oi;
            scene.words[src+0x804]=scene.words[src+0x844]=3;
            const U32 message=scene.Layout("MessageWindow",0,0,0x480);
            scene.words[0x6b36f8+0x2c]=message;scene.words[message+0x3f4]=0xff;
            assert(!presenter.HideInstruction(scene,message));
            scene.words[owner+0x48]=3; // Choosing Confirm or Return after the native decode.
            const auto initial=scene.words;
            const auto number=[&](U32 addr){return std::bit_cast<float>(scene.words.at(addr));};
            Pic::Apply({{{8,-5,1.25f},{-12,-4,.75f},{4,2,.5f}}});
            for(bool has_photo:{false,true}) {
                for(int us:{0,90000,180000}) {
                    scene.words=initial;
                    scene.words[(has_photo?empty:photo)+0xd4]&=~1u;
                    presenter.Pass(scene,manager,5,us);
                    assert(presenter.panel==page&&scene.words[src+0x844]==2&&scene.words[src+8]==oi);
                    assert(scene.words[dst+4+15*0x80]==page&&scene.words[dst+0x844]==1);
                    presenter.Pass(scene,manager,3,us);
                    const auto queued=scene.words;
                    const bool hd=has_photo && us==180000;
                    MM3D::PhotoCapture::layout=hd?page:0;
                    presenter.Begin(scene,page,true);
                    const U32 visible=has_photo?pane:empty;
                    const float fraction=us==0?0.f:us==90000?.75f:1.f;
                    assert(number(visible+0xec)==208&&number(visible+0xfc)==75+Pic::TravelPixels*(1-Pic::Hook::Move(float(us)/180000)));
                    assert(number(visible+0x134)==fraction);
                    assert(std::abs(number(visible+0xe0)-1.25f*(hd?16.f/15.f:1.f))<.0001f);
                    assert(number(visible+0xf4)==1.25f);
                    assert(!(scene.words[a+0xd4]&1)&&!(scene.words[b+0xd4]&1)&&!(scene.words[caption+0xd4]&1));
                    assert(presenter.HideInstruction(scene,message));
                    scene.words[message+0x3f4]=0x1700;assert(!presenter.HideInstruction(scene,message));
                    scene.words[message+0x3f4]=0xff;assert(!presenter.HideInstruction(scene,page));
                    const int percent=us==90000?45:(has_photo?100:0);
                    Pic::dimness=percent;
                    const U32 r=presenter.Root(scene,page,page+8,sp,false);
                    if(us==0)assert(r==page+8);
                    else {
                        assert(r==sp-(percent?0x25c0:0x2400));
                        assert(scene.words[r+0x18]==(percent?10:9));
                        assert(scene.words[r+0x160]==page+8);
                        for (unsigned i=0;i<scene.words[r+0x18];++i)
                            assert(presenter.prompts.prompt.scratch.OwnsPromptPane(scene.words[r+0x140+i*4])==(i<8));
                        if(percent) {
                            const U32 shade=scene.words[r+0x164],quad=scene.words[shade+0x28];
                            assert(number(shade+0x134)==fraction*(percent/100.f));
                            assert(number(shade+0x128)==0&&scene.words[quad+0x10]==0);
                            assert(number(quad+0x20)==400&&number(quad+0x24)==240);
                        }
                        for(unsigned row=0;row<2;++row) {
                            const auto list=scene.words[r+0x14];
                            const U32 icon=scene.words[list+row*16],label=scene.words[list+row*16+4];
                            assert(number(icon+0xe0)==(row?.5f:.75f)&&number(label+0xec)<number(icon+0xec));
                            assert(number(icon+0xec)==(row?384.f:364.f)&&number(icon+0xfc)==(row?226.f:200.f));
                            assert(number(scene.words[icon+0x28]+0x28)==float(row?128:112)/256);
                        }
                    }
                    assert(presenter.End(scene)==(us==0?0:sp)&&scene.words==queued);
                }
                MM3D::PhotoCapture::layout=0;
                scene.words=initial;scene.words[0x72f5c4]=0;
                presenter.Pass(scene,manager,5,200000);
                assert(!presenter.panel&&scene.words[dst+0x844]==0);
            }
            // A cold open can span several draws between JPEG assignment and
            // the sidecar becoming ready. Native-only files resume at native width.
            for(int ready_frame:{3,5})for(bool wide_copy:{false,true}) {
                presenter={};
                for(int frame=0;frame<=ready_frame+1;++frame) {
                    scene.words=initial;scene.words[empty+0xd4]&=~1u;
                    scene.words[owner+0x48]=frame==0?0:3;
                    MM3D::PhotoCapture::loading_layout=frame>0 && frame<ready_frame?page:0;
                    MM3D::PhotoCapture::layout=frame>=ready_frame && wide_copy?page:0;
                    const auto us=frame*50000;
                    presenter.Pass(scene,manager,5,us);presenter.Pass(scene,manager,3,us);
                    const auto queued=scene.words;presenter.Begin(scene,page,true);
                    const auto t=Pic::Hook::Fraction((frame-ready_frame)*50000,180);
                    const float fraction=Pic::Hook::Fade(t);
                    assert(presenter.prompt_progress==Pic::Hook::Fade(Pic::Hook::Fraction(us,180)));
                    assert(std::abs(number(pane+0xfc)-(75+Pic::TravelPixels*(1-Pic::Hook::Move(t))))<.001f);
                    if(frame<ready_frame)assert(number(pane+0x134)==0);
                    else {
                        assert(number(pane+0x134)==fraction);
                        assert(std::abs(number(pane+0xe0)-1.25f*(wide_copy?16.f/15.f:1.f))<.0001f);
                    }
                    presenter.End(scene);assert(scene.words==queued);
                }
            }
            MM3D::PhotoCapture::layout=0;
            for(bool populated:{false,true})for(bool confirm:{false,true})for(int hz:{30,60,120}) {
                presenter={};scene.words=initial;
                const auto player=scene.Alloc(0x18),out=scene.Alloc(0x18),intro=scene.Alloc(0x18);
                scene.words[owner+0x3c]=player;scene.words[owner+0x44]=out;scene.words[owner+0x40]=intro;
                scene.words[intro+12]=scene.words[out+12]=6;scene.words[player+8]=1;
                scene.words[player+12]=intro;
                scene.words[(populated?empty:photo)+0xd4]&=~1u;
                const auto base=scene.words;
                const U32 delta=std::bit_cast<U32>(1.f/hz),visible=populated?pane:empty;
                Pic::fade_ms=200;Pic::move_ms=400;
                for(int frame=0;frame<=hz;++frame) {
                    const auto us=1000000LL*frame/hz;
                    scene.words=base;
                    if(frame>=hz/2) {
                        scene.words[player+12]=out;
                        scene.words[owner+0x1c]=(confirm?0x0du:0xffu)<<16;
                    }
                    const auto step=presenter.LayoutStep(scene,owner,page,delta,us);
                    const bool holding=frame>=hz/2 && us<900000;
                    assert(step==(holding?0:delta));
                    if(frame && !holding)assert(number(player+0x10)==6);
                    presenter.Pass(scene,manager,5,us);presenter.Pass(scene,manager,3,us);
                    const auto queued=scene.words;presenter.Begin(scene,page,true);
                    const float fade=Pic::Hook::Fraction(us<500000?us:700000-us,200);
                    const float move=Pic::Hook::Fraction(us<500000?us:900000-us,400);
                    const float alpha=us<500000 || confirm?Pic::Hook::Fade(fade):fade;
                    const float position=us<500000?Pic::Hook::Move(move):confirm?1+Pic::Hook::Move(1-move):move;
                    assert(std::abs(number(visible+0x134)-alpha)<.001f);
                    assert(std::abs(number(visible+0xfc)-(75+Pic::TravelPixels*(1-position)))<.001f);
                    assert(std::abs(presenter.prompt_progress-alpha)<.001f);
                    presenter.End(scene);assert(scene.words==queued);
                }
            }
            // Interrupt a slow entrance. The return covers only the distance
            // already traveled, even at maximum ease-out and double speed.
            for(bool confirm:{false,true}) {
                presenter={};scene.words=initial;
                const U32 player=scene.Alloc(0x18),out=scene.Alloc(0x18);
                scene.words[owner+0x3c]=player;scene.words[owner+0x44]=out;
                scene.words[owner+0x1c]=(confirm?0x0du:0xffu)<<16;
                scene.words[player+8]=1;scene.words[player+12]=out;scene.words[out+12]=6;
                const auto base=scene.words;
                Pic::Apply(Pic::Defaults,45,400,400,200,100);
                for(int us:{0,50000,51000,101000}) {
                    scene.words=base;
                    if(us>50000)assert(presenter.LayoutStep(scene,owner,page,1,us)==0);
                    presenter.Pass(scene,manager,5,us);
                    if(us==50000 || us==51000)assert(presenter.movement==.4375f);
                    if(us==101000)assert(presenter.movement==(confirm?.875f:.1875f));
                }
            }
            assert(Pic::Hook::Fraction(0,0)==1.f); // Each duration can be instant independently.
            scene.words=initial;scene.words[src+4]=page;
            const auto duplicate=scene.words;presenter.Pass(scene,manager,5,0);
            assert(!presenter.panel&&scene.words==duplicate);
            Pic::Apply(Pic::Defaults);
        }
        // Persistent file select pair: both screens, placement, atlas cells,
        // scratch restoration, bottom/gameplay exclusion and Options priority.
        {
            namespace F=MM3D::FileSelectPrompt;
            F::Hook pair;MM3D::NativeFileSelect::Hook files;MM3D::OptionsMenu::Hook options;
            auto file=m.Layout("FileSelect"),option=m.Layout("MenuOption");
            m.Children(file+8,{oi,ot});m.Children(option+8,{oi,ot});
            files.active=true;files.panel=file;files.pass=3;
            F::Options settings;settings.scale=.8f;settings.icon_scale=1.5f;settings.spacing=30;
            F::Apply(settings);
            for(auto panel:{file,option}) {
                if(panel==option){options.panel=option;options.pass=3;}
                auto before=m.words;
                auto root=pair.Root(m,files,options,panel,sp,panel+8,false);
                assert(root==sp-0x2400&&m.words[root+0x18]==9);
                auto children=m.words[root+0x14];assert(m.words[children+32]==panel+8);
                for(unsigned row=0;row<2;++row) {
                    auto icon=m.words[children+row*16],label=m.words[children+row*16+4];
                    auto ig=m.words[icon+0x28],tg=m.words[label+0x28];
                    assert(std::bit_cast<float>(m.words[ig+0x28])==float(row?128:112)/256);
                    assert(std::abs(std::bit_cast<float>(m.words[icon+0xe0])-1.2f)<.0001f);
                    assert(std::abs(std::bit_cast<float>(m.words[label+0xfc])-(228-(row?0:24)-4.8f))<.0001f);
                    const float icon_x=std::bit_cast<float>(m.words[icon+0xec]);
                    const float label_x=std::bit_cast<float>(m.words[label+0xec]);
                    assert(std::abs(icon_x-(388.f-16*1.2f))<.0001f && label_x<icon_x);
                    if(row) assert(label_x>std::bit_cast<float>(m.words[m.words[children+4]+0xec]));
                    assert(m.words[tg+0x300]==(row?4:6));
                }
                assert(pair.End(m)==sp&&m.words==before);
            }
            // Native file-panel cover drives both labels/icons and their shadows,
            // including full disappearance and restoration on the return fade.
            options.panel=0;
            for(float alpha:{1.f,.75f,.25f,0.f,.25f,.75f,1.f}) {
                files.prompt_opacity=alpha;
                const auto before=m.words;
                const auto root=pair.Root(m,files,options,file,sp,file+8,false);
                if(alpha==0)assert(root==file+8);
                else {
                    assert(root==sp-0x2400);
                    const auto children=m.words[root+0x14];
                    for(unsigned i=0;i<8;++i) {
                        const auto node=m.words[children+i*4];
                        const float expected=alpha*(i%4>=2?.8f:1.f);
                        assert(std::abs(std::bit_cast<float>(m.words[node+0x134])-expected)<.0001f);
                    }
                }
                pair.End(m);assert(m.words==before);
            }
            options.panel=option;
            auto before=m.words;
            assert(pair.Root(m,files,options,file,sp,file+8,false)==file+8);pair.End(m);
            options.panel=0;files.pass=5;
            assert(pair.Root(m,files,options,file,sp,file+8,false)==file+8);pair.End(m);
            files.pass=3;files.active=false;
            assert(pair.Root(m,files,options,file,sp,file+8,false)==file+8);pair.End(m);
            assert(m.words==before);F::Apply({});
        }
        // Items-only R/Map prompt composes with an existing draw root.
        {
            namespace I=MM3D::ItemsMapPrompt;
            I::Hook item;Hook inventory;
            I::pose.x=I::pose.y=0;I::pose.scale=1;
            for(auto& e:I::elements){e.x=e.y=0;e.scale=1;}
            const auto arrows=m.Alloc(0x60);m.words[arrows+4]=8u<<16;m.words[entries+32]=arrows;
            auto panel=m.Layout("MenuItem"),all=m.Widget("all"),content=m.Widget("shadow_root");
            m.Children(panel+8,{all});m.Children(all,{oi,ot});m.Children(content,{panel+8});
            m.words[all+0x134]=std::bit_cast<U32>(.6f);
            inventory.inventory_page=true;inventory.panel=panel;inventory.pass=3;inventory.routed={panel};
            // Match the live layout: tabs are textured, description text is
            // in a separately owned MessageWindow, outside the Items tree.
            m.Children(all,{oi});
            const auto description=m.Layout("MessageWindow",0,0,0xa34);m.Children(description+8,{ot});
            const auto no_source=m.words;
            assert(item.Root(m,inventory,panel,sp,content,false)==content);
            assert(!item.prompt.End(m)&&m.words==no_source);
            // No description has drawn: empty first-open and tab changes must
            // still resolve the persistent font, irrespective of message ID.
            const auto owner=m.Alloc(0x170),context=m.Alloc(0x100);
            m.words[owner+0x16c]=context;m.words[description+0x444]=context;
            m.words[0x1c527c]=0xe59f0004;m.words[0x1c5280]=0xe8bd8070;
            m.words[0x1c5288]=0x6b36f8;m.words[0x6b36f8+0x2c]=description;
            m.words[description+8+0x134]=0; // Hidden native description.
            for(U32 id:{0u,0x1701u,0u}) {
                m.words[description+0x3f4]=id;
                item.ResolveDescription(m,owner,panel);
                assert(item.description==description&&item.description_panel==panel);
                const auto empty_before=m.words;
                assert(item.Root(m,inventory,panel,sp,content,false)==sp-0x2400);
                assert(item.prompt.End(m)==sp&&m.words==empty_before);
            }
            // Revalidate after context changes/unloading; never reuse stale data.
            for(U32 bad:{0u,context+4}) {
                m.words[description+0x444]=bad;item.ResolveDescription(m,owner,panel);
                assert(!item.description&&!item.description_panel);
            }
            m.words[description+0x444]=context;
            m.words[0x6b36f8+0x2c]=0;item.ResolveDescription(m,owner,panel);assert(!item.description);
            m.words[0x6b36f8+0x2c]=description;
            m.words[0x1c5288]=0;item.ResolveDescription(m,owner,panel);assert(!item.description);
            m.words[0x1c5288]=0x6b36f8;
            item.ResolveDescription(m,owner,panel);
            const auto before=m.words;
            auto r=item.Root(m,inventory,panel,sp,content,false);
            assert(r==sp-0x2400&&m.words[r+0x18]==7);
            auto children=m.words[r+0x14],icon=m.words[children],label=m.words[children+4];
            assert(m.words[children+24]==content);
            assert(std::bit_cast<float>(m.words[m.words[icon+0x28]+0x28])==192.f/256);
            assert(m.words[m.words[label+0x28]+0x300]==3);
            assert(std::bit_cast<float>(m.words[label+0x134])==.6f);
            const auto arrow=m.words[children+16],arrow_geo=m.words[arrow+0x28];
            assert(m.words[arrow_geo+0x10]==arrows+0xc);
            assert(std::bit_cast<float>(m.words[arrow_geo+0x28])==432.f/512);
            assert(std::bit_cast<float>(m.words[arrow_geo+0x2c])==104.f/128);
            assert(std::bit_cast<float>(m.words[arrow_geo+0x24])==24);
            assert(std::bit_cast<float>(m.words[arrow+0xec])==std::bit_cast<float>(m.words[icon+0xec])+20);
            assert(std::bit_cast<float>(m.words[arrow+0xfc])==198);
            assert(std::bit_cast<float>(m.words[label+0xfc])==224);
            assert(std::bit_cast<float>(m.words[arrow+0x134])==.6f);
            float label_width=0;for(char c:std::string("Map"))label_width+=MM3D::NotebookFont::Lookup(m,font,c,0)->advance;
            const float label_scale=std::bit_cast<float>(m.words[label+0xe0]);
            assert(std::abs(std::bit_cast<float>(m.words[label+0xec])+label_width*label_scale/2-
                            (std::bit_cast<float>(m.words[icon+0xec])+18))<.001f);
            const float px=std::bit_cast<float>(m.words[icon+0xec]);
            assert(item.prompt.End(m)==sp&&m.words==before);
            // Both shoulder directions use the file-name atlas as a complete label.
            // An unavailable atlas or either disabled setting retains the native shadow.
            const auto outline_check=[&](bool reverse,bool hd,bool smooth,bool ready) {
                const bool old_hd=MM3D::HDFont::enabled.exchange(hd);
                const bool old_smooth=MM3D::HDFont::smooth_file_names.exchange(smooth);
                auto format=m.words[header+0x1c];m.words[header+0x1c]=0;
                m.outline_sheet=ready?header+m.words[pages]:0;
                MM3D::OcarinaPrompt::SinglePrompt single{{0,0,1},content,arrows+0xc};
                single.reverse=reverse;
                const auto saved=m.words;
                const auto draw=item.prompt.Root(m,panel,sp,false,&single);
                assert(draw==sp-0x2400);
                const bool outlined=hd&&smooth&&ready;
                auto nodes=m.words[draw+0x14],text=m.words[nodes+4],shadow=m.words[nodes+12];
                auto geo=m.words[text+0x28],g=m.words[geo+0x2fc];
                assert(bool(m.words[shadow+0xd4]&1)==!outlined);
                assert((m.words[m.words[nodes+8]+0xd4]&1) && (m.words[m.words[nodes+20]+0xd4]&1));
                float pen=0;
                for(char c:std::string(reverse?"Items":"Map")) {
                    auto native=MM3D::NotebookFont::Lookup(m,font,c,pen);assert(native);
                    assert(m.words[g+4]==(outlined?0x1906u:0x6756u));
                    assert(std::bit_cast<float>(m.words[g+20])==std::bit_cast<float>(native->words[5])-(outlined?2.f:0.f));
                    assert(std::bit_cast<float>(m.words[g+32])==(outlined?20.f:16.f));
                    assert(std::bit_cast<float>(m.words[g+48])==(outlined?-1.f:1.f)/16.f);
                    pen+=native->advance;g+=60;
                }
                assert(item.prompt.End(m)==sp && m.words==saved);
                m.words[header+0x1c]=format;m.outline_sheet=0;
                MM3D::HDFont::enabled=old_hd;MM3D::HDFont::smooth_file_names=old_smooth;
            };
            for(bool reverse:{false,true}) {
                outline_check(reverse,true,true,true);
                outline_check(reverse,false,true,true);
                outline_check(reverse,true,false,true);
                outline_check(reverse,true,true,false);
            }
            for(float opacity:{0.f,.5f}) {
                I::opacity=opacity;
                r=item.Root(m,inventory,panel,sp,content,false);
                if(opacity==0)assert(r==content);
                else {
                    auto children=m.words[r+0x14];
                    for(unsigned i=0;i<6;++i) {
                        auto n=m.words[children+i*4];const bool shadow=i==2||i==3||i==5;
                        assert(std::abs(std::bit_cast<float>(m.words[n+0x134])-.3f*(shadow?.8f:1.f))<.0001f);
                    }
                }
                item.prompt.End(m);assert(m.words==before);
            }
            I::opacity=1;
            // Each local pose transforms only its own face/shadow; global
            // scaling carries local offsets without altering sibling elements.
            for(unsigned element=0;element<3;++element) {
                I::pose.x=7;I::pose.y=-3;I::pose.scale=1.5f;
                r=item.Root(m,inventory,panel,sp,content,false);children=m.words[r+0x14];
                const std::array<U32,3> offsets{0,16,4};
                std::array<float,3> xs{},ys{},scales{};
                for(unsigned j=0;j<3;++j) {
                    auto n=m.words[children+offsets[j]];
                    xs[j]=std::bit_cast<float>(m.words[n+0xec]);ys[j]=std::bit_cast<float>(m.words[n+0xfc]);
                    scales[j]=std::bit_cast<float>(m.words[n+0xe0]);
                }
                item.prompt.End(m);
                I::elements[element].x=5;I::elements[element].y=-4;I::elements[element].scale=2;
                r=item.Root(m,inventory,panel,sp,content,false);children=m.words[r+0x14];
                for(unsigned j=0;j<3;++j) {
                    auto n=m.words[children+offsets[j]];
                    assert(std::bit_cast<float>(m.words[n+0xe0])==scales[j]*(j==element?2:1));
                    assert(std::bit_cast<float>(m.words[n+0xf4])==std::bit_cast<float>(m.words[n+0xe0]));
                    if(j!=element) {
                        assert(std::bit_cast<float>(m.words[n+0xec])==xs[j]);
                        assert(std::bit_cast<float>(m.words[n+0xfc])==ys[j]);
                    } else {
                        const float half_width=(j==2?label_width*label_scale/2:8)*1.5f;
                        const float half_height=(j==1?12:j==2?6:8)*1.5f;
                        assert(std::abs(std::bit_cast<float>(m.words[n+0xec])-(xs[j]-half_width+7.5f))<.001f);
                        assert(std::abs(std::bit_cast<float>(m.words[n+0xfc])-(ys[j]-half_height-6))<.001f);
                    }
                }
                assert(item.prompt.End(m)==sp&&m.words==before);
                I::elements[element].x=I::elements[element].y=0;I::elements[element].scale=1;
            }
            I::pose.x=I::pose.y=0;I::pose.scale=1;
            // The inventory shadow already occupies the upper scratch region.
            const U32 shadow_root=sp-0x1800;
            for(U32 n=0;n<0x140;n+=4)m.words[shadow_root+n]=m.words[content+n];
            const auto nested=m.words;
            r=item.Root(m,inventory,panel,shadow_root,shadow_root,false);
            assert(r==shadow_root-0x2400);
            assert(m.words[m.words[r+0x14]+24]==shadow_root);
            assert(item.prompt.End(m)==shadow_root&&m.words==nested);
            m.words=before;
            auto masks=m.Layout("MenuMask");inventory.panel=masks;inventory.routed={masks};
            const auto mask_before=m.words;
            assert(item.Root(m,inventory,masks,sp,masks+8,false)==masks+8);
            assert(!item.prompt.End(m)&&m.words==mask_before);
            m.words=before;inventory.panel=panel;inventory.routed={panel};
            I::pose.x=10;I::pose.y=-5;I::pose.scale=.25f;
            r=item.Root(m,inventory,panel,sp,content,false);children=m.words[r+0x14];icon=m.words[children];
            assert(std::bit_cast<float>(m.words[icon+0xe0])==.25f);
            assert(std::abs(std::bit_cast<float>(m.words[icon+0xec])-(398-(388-px)*.25f))<.001f);
            assert(std::bit_cast<float>(m.words[icon+0xfc])==216.5f);
            item.prompt.End(m);assert(m.words==before);
            I::pose.x=0;I::pose.y=0;I::pose.scale=1;
            inventory.pass=5;
            assert(item.Root(m,inventory,panel,sp,content,false)==content);
            assert(!item.prompt.End(m)&&m.words==before);
            inventory.pass=3;inventory.inventory_page=false;
            assert(item.Root(m,inventory,panel,sp,content,false)==content);
            assert(!item.prompt.End(m)&&m.words==before);
            inventory.inventory_page=true;
            m.words[all+0x134]=0;const auto hidden=m.words;
            assert(item.Root(m,inventory,panel,sp,content,false)==content);
            assert(!item.prompt.End(m)&&m.words==hidden);
        }
        // Both giving menus slide their legends using independent editor poses.
        for(const char* name:{"MenuItemPresen","MenuMaskPresen"}) {
            MM3D::MenuHelp::Hook help;Hook inventory;MM3D::NativeItemPresent::Hook present;
            auto panel=m.Layout(name),all=m.Widget("all"),desc=m.Layout("MessageWindow");
            m.Children(panel+8,{all});m.Children(all,{oi});m.Children(desc+8,{ot});
            m.words[all+0x134]=std::bit_cast<U32>(.6f);
            present.panel=panel;present.pass=3;present.routed={panel};present.transition_x=-7;
            present.mask_menu=std::string_view(name)=="MenuMaskPresen";
            help.source.description=desc;help.source.description_panel=panel;
            const U32 stack=(m.Alloc(0x12000)+0x12000)&~7u;const auto before=m.words;
            for(float scale:{.5f,1.f,2.f})for(float gap:{0.f,13.f}) {
                MM3D::NativeItemPresent::Options o;o.help_pose={32,45,scale};o.help_spacing=gap;
                if(present.mask_menu)MM3D::NativeItemPresent::ApplyMask(o);else MM3D::NativeItemPresent::Apply(o);
                const auto root=help.Root(m,inventory,panel,stack,panel+8,&present);
                assert(root==stack-0x8000&&m.words[root+0x18]==10);
                const auto children=m.words[root+0x14];
                for (unsigned i=0;i<10;++i)
                    assert(help.scratch.OwnsPromptPane(m.words[children+i*4])==(i<8));
                assert(m.words[children+8*4]==panel+8);
                const auto corner=m.words[children+9*4],rect=m.words[corner+0x28];
                const float left=MM3D::Widescreen::Active()?200.f-120.f*MM3D::Widescreen::Aspect:0.f;
                assert(std::bit_cast<float>(m.words[corner+0xec])==left+present.transition_x);
                assert(std::bit_cast<float>(m.words[corner+0xfc])==240-MM3D::OcarinaVignette::Height);
                assert(std::bit_cast<float>(m.words[corner+0x134])==.6f);
                assert(m.words[rect+0x10]==corner_page+0xc);
                for(unsigned j=0;j<4;++j)
                    assert(std::bit_cast<float>(m.words[rect+0x28+j*4])==MM3D::OcarinaVignette::LeftUV[j]);
                for(unsigned row=0;row<2;++row) {
                    auto n=m.words[children+row*16],g=m.words[n+0x28];
                    assert(std::bit_cast<float>(m.words[g+0x28])==float(row?128:112)/256);
                    assert(std::bit_cast<float>(m.words[n+0xec])==25);
                    assert(std::bit_cast<float>(m.words[n+0xfc])==45+row*(16+gap)*scale);
                    assert(std::bit_cast<float>(m.words[n+0xe0])==scale);
                    assert(std::bit_cast<float>(m.words[n+0x134])==.6f);
                    auto text=m.words[children+(row*4+2)*4],tg=m.words[text+0x28];
                    assert(m.words[tg+0x300]==6);
                    const auto records=m.words[tg+0x2fc];float pen=0;unsigned j=0;
                    for(char c:std::string(row?"Cancel":"Choose")) {
                        auto glyph=MM3D::NotebookFont::Lookup(m,font,c,pen);assert(glyph);
                        for(unsigned k=0;k<15;++k)assert(m.words[records+j*60+k*4]==glyph->words[k]);
                        pen+=glyph->advance;++j;
                    }
                }
                assert(help.scratch.End(m)==stack&&m.words==before);
            }
            present.pass=5;assert(help.Root(m,inventory,panel,stack,panel+8,&present)==panel+8);
            help.scratch.End(m);assert(m.words==before);MM3D::NativeItemPresent::Apply({});MM3D::NativeItemPresent::ApplyMask({});
        }
        // Shared button legend: textured menu panes, separate description font.
        for(const char* name:{"MenuItem","MenuMask","MenuCollect"}) {
            namespace H=MM3D::MenuHelp;
            H::Hook help;Hook inventory;
            auto panel=m.Layout(name),all=m.Widget("all"),desc=m.Layout("MessageWindow",0,0,0xa34);
            m.Children(panel+8,{all});m.Children(all,{oi});m.Children(desc+8,{ot});
            m.words[all+0x134]=std::bit_cast<U32>(.6f);
            inventory.panel=panel;inventory.pass=3;inventory.routed={panel};
            const auto owner=m.Alloc(0x170),context=m.Alloc(0x100);
            m.words[owner+0x16c]=context;m.words[desc+0x444]=context;
            m.words[desc+0x3f4]=0;m.words[desc+8+0x134]=0;
            m.words[0x1c527c]=0xe59f0004;m.words[0x1c5280]=0xe8bd8070;
            m.words[0x1c5288]=0x6b36f8;m.words[0x6b36f8+0x2c]=desc;
            help.source.ResolveDescription(m,owner,panel);
            assert(help.source.description==desc&&help.source.description_panel==panel);
            const U32 stack=(m.Alloc(0x12000)+0x12000)&~7u;
            const auto dim=[&](unsigned child){return std::string_view(name)=="MenuCollect"&&
                ((child>=8&&child<12)||child>=16)?.5f:1.f;};
            const auto before=m.words;
            auto root=help.Root(m,inventory,panel,stack,panel+8);
            assert(root==stack-0x8000&&m.words[root+0x18]==33);
            auto children=m.words[root+0x14];assert(m.words[children+32*4]==panel+8);
            for (unsigned i=0;i<33;++i)
                assert(help.scratch.OwnsPromptPane(m.words[children+i*4])==(i<32));
            const std::array<unsigned,8> indices{0,4,8,12,16,20,24,28},uvs{176,192,112,128,192,144,192,160};
            for(unsigned i=0;i<indices.size();++i) {
                auto n=m.words[children+indices[i]*4],g=m.words[n+0x28];
                assert(std::bit_cast<float>(m.words[g+0x28])==float(uvs[i])/256);
                assert(std::bit_cast<float>(m.words[g+0x2c])==(indices[i]==16||indices[i]==24?80.f/128:0.f));
                assert(std::bit_cast<float>(m.words[n+0x134])==.6f*dim(indices[i]));
            }
            const std::array<unsigned,8> texts{2,6,10,14,18,22,26,30},lengths{1,10,6,6,1,10,1,11};
            for(unsigned i=0;i<texts.size();++i) {
                auto n=m.words[children+texts[i]*4],g=m.words[n+0x28];
                assert(m.words[g+0x300]==lengths[i]);
            }
            for(unsigned i=0;i<32;++i) {
                auto n=m.words[children+i*4];
                assert(std::abs(std::bit_cast<float>(m.words[n+0x134])-.6f*dim(i)*(i%2?.8f:1.f))<.0001f);
            }
            assert(help.scratch.End(m)==stack&&m.words==before);
            for(float visibility:{0.f,.6f,1.f}) {
                m.words[all+0x134]=std::bit_cast<U32>(visibility);
                const auto saved=m.words;
                for(float other_prompt_opacity:{0.f,.5f,.85f,1.f}) {
                    MM3D::ItemsMapPrompt::opacity=other_prompt_opacity;
                    root=help.Root(m,inventory,panel,stack,panel+8);
                    if(visibility==0) assert(root==panel+8);
                    else {
                        assert(root==stack-0x8000);
                        auto nodes=m.words[root+0x14];
                        for(unsigned i=0;i<32;++i) {
                            auto n=m.words[nodes+i*4];
                            const float expected=visibility*dim(i)*(i%2?.8f:1.f);
                            assert(std::abs(std::bit_cast<float>(m.words[n+0x134])-expected)<.0001f);
                        }
                    }
                    help.scratch.End(m);assert(m.words==saved);
                }
            }
            // The three pages have different root alphas on exit. The legend
            // fades with travel and is gone once the panel has cleared.
            for(float progress:{0.f,.5f,1.f}) {
                inventory.closing_prompt_opacity=1.f-progress;
                m.words[all+0x134]=std::bit_cast<U32>(std::string_view(name)=="MenuCollect"?1.f:0.f);
                root=help.Root(m,inventory,panel,stack,panel+8);
                if(progress==1)assert(root==panel+8);
                else {
                    assert(root==stack-0x8000);
                    const U32 first=m.words[m.words[root+0x14]];
                    assert(std::bit_cast<float>(m.words[first+0x134])==1.f-progress);
                }
                help.scratch.End(m);
            }
            inventory.closing_prompt_opacity.reset();
            m.words=before;
            MM3D::ItemsMapPrompt::opacity=1;
            if(std::string_view(name)=="MenuCollect") {
                const auto page=m.Alloc(0x198);
                m.words[0x656b0c]=page;m.words[page]=0x63a270;
                m.words[page+0x14]=panel;m.words[0x72f5bc+8]=page;
                for(unsigned slot:{4u,5u})for(bool photo:{false,true})
                for(unsigned state:{1u,2u,3u})for(bool active:{false,true}) {
                    m.words[page+0x194]=(slot<<8)|state;
                    m.words[0x7751d8+0x1f8]=photo?0x02000000:0;
                    m.words[0x72f5bc+8]=active?page:0;
                    const auto saved=m.words;
                    auto root=help.Root(m,inventory,panel,stack,panel+8);
                    assert(root==stack-0x8000);
                    auto children=m.words[root+0x14];
                    const bool available=slot==4&&photo&&state==2&&active;
                    for(unsigned i=0;i<32;++i) {
                        auto n=m.words[children+i*4];
                        const float factor=available&&i>=8&&i<12?1.f:dim(i);
                        assert(std::abs(std::bit_cast<float>(m.words[n+0x134])-
                            .6f*factor*(i%2?.8f:1.f))<.0001f);
                    }
                    assert(help.scratch.End(m)==stack&&m.words==saved);
                }
                m.words=before;
            }
            auto& panel_pose=MM3D::NativeInventory::background_pose;
            const float previous_x=panel_pose.x.exchange(-320.f),previous_scale=panel_pose.scale.exchange(1.f);
            const bool previous_background=MM3D::NativeInventory::background_enabled.exchange(true);
            for(bool across:{false,true}) {
                H::Options settings;settings.horizontal=across;settings.spacing=13;settings.button_gap=7;
                settings.button_scale=1.5f;settings.text_scale=.75f;settings.pose={20,35,.5f};H::Apply(settings);
                root=help.Root(m,inventory,panel,stack,panel+8);children=m.words[root+0x14];
                const std::array<unsigned,5> starts{0,8,12,16,24},ends{6,10,14,22,30};
                const float start_x=std::bit_cast<float>(m.words[m.words[children]+0xec]);
                float expected_x=start_x;
                for(unsigned row=0;row<5;++row) {
                    auto n=m.words[children+starts[row]*4],last=m.words[children+ends[row]*4];
                    const float actual_x=std::bit_cast<float>(m.words[n+0xec]);
                    assert(std::abs(actual_x-(across?expected_x:20))<.001f);
                    const float center_y=std::bit_cast<float>(m.words[n+0xfc])+12.f*.5f;
                    assert(std::abs(center_y-(35+12*.5f+(across?0:row*37*.5f)))<.001f);
                    float width=0;for(char c:std::string(H::Labels[row]))width+=MM3D::NotebookFont::Lookup(m,font,c,0)->advance;
                    const float text_factor=std::bit_cast<float>(m.words[last+0xe0]);
                    expected_x=std::bit_cast<float>(m.words[last+0xec])+width*text_factor+13*.5f;
                }
                if(across) {
                    const float end_x=expected_x-13*.5f+.75f*.5f;
                    assert(std::abs(start_x+end_x-400.f)<.001f);
                }
                for(unsigned i:indices){auto n=m.words[children+i*4];assert(std::bit_cast<float>(m.words[n+0xe0])==.75f);}
                for(unsigned i:texts){auto n=m.words[children+i*4];assert(std::bit_cast<float>(m.words[n+0xe0])==.5f*.75f*12/16);}
                assert(help.scratch.End(m)==stack&&m.words==before);
            }
            {
                namespace W=MM3D::Widescreen;
                const bool was_wide=W::enabled,was_supported=W::supported_layout,was_clicks=MM3D::StickControls::enabled;
                W::supported_layout=true;
                const U32 archive=m.Alloc(16);
                m.words[0x6b373c]=archive;m.words[archive]=0x47534d47;m.words[archive+4]=1;
                for(unsigned lang:{2u,4u,8u,0x10u,0x20u,0x40u,0x80u,0x100u})
                for(bool wide:{false,true})for(bool clicks:{false,true}) {
                    W::enabled=wide;MM3D::StickControls::enabled=clicks;
                    m.words[archive+12]=lang;
                    const float edge=wide?173.f:102.f;
                    panel_pose.x=edge-320.f;
                    const auto saved=m.words;
                    root=help.Root(m,inventory,panel,stack,panel+8);assert(root!=panel+8);
                    children=m.words.at(root+0x14);
                    const auto first=m.words.at(children),last_shadow=m.words.at(children+(m.words.at(root+0x18)-2)*4);
                    const auto coord=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
                    float advance=0;
                    for(auto c:Codes(MM3D::PromptText::Get(m,H::Labels.back())))
                        advance+=MM3D::NotebookFont::Lookup(m,font,c,0)->advance;
                    const float left=coord(first+0xec),right=coord(last_shadow+0xec)+advance*coord(last_shadow+0xe0);
                    const float screen=wide?200.f+120.f*W::Aspect:400.f;
                    assert(left>=edge && right<=screen && std::abs(left+right-edge-screen)<.001f);
                    assert(help.scratch.End(m)==stack && m.words==saved);
                }
                m.words=before;
                W::enabled=was_wide;W::supported_layout=was_supported;MM3D::StickControls::enabled=was_clicks;
            }
            panel_pose.x=previous_x;panel_pose.scale=previous_scale;
            MM3D::NativeInventory::background_enabled=previous_background;
            H::Apply(H::Options{});
            MM3D::HudAdjustments::Options user;user.hide_menu_prompts=true;MM3D::HudAdjustments::Apply(user);
            assert(help.Root(m,inventory,panel,stack,panel+8)==panel+8);
            assert(!help.scratch.End(m)&&m.words==before);
            assert(H::enabled&&H::pose.x==280); // User visibility never edits baseline options.
            MM3D::HudAdjustments::Apply({});
            root=help.Root(m,inventory,panel,stack,panel+8);assert(root!=panel+8);
            assert(help.scratch.End(m)==stack&&m.words==before);
            inventory.pass=5;assert(help.Root(m,inventory,panel,stack,panel+8)==panel+8);
            assert(!help.scratch.End(m)&&m.words==before);
            inventory.pass=3;help.source.description=0;
            assert(help.Root(m,inventory,panel,stack,panel+8)==panel+8);
            assert(!help.scratch.End(m)&&m.words==before);
        }
        // Map prompts use the verified neutral D-pad cell and retain the map root.
        {
            MM3D::DungeonMap::Hook map_hook;auto panel=m.Layout("MenuMapDungeon",0,0,0x300);
            m.Children(panel+8,{oi,ot});auto bg=m.Layout("BackGround"),bg_group=m.Widget("backGround"),map_pane=m.Widget("map_base");
            m.Children(bg+8,{bg_group});m.Children(bg_group,{map_pane});
            m.words[map_pane+0x134]=std::bit_cast<U32>(.6f);
            map_hook.valid=map_hook.dungeon=true;map_hook.pass=3;map_hook.panel=panel;map_hook.routed={panel};map_hook.backgrounds[1]=bg;
            MM3D::DungeonMap::Options map_options;map_options.prompts.spacing=16.1f;
            MM3D::DungeonMap::Apply(map_options);
            // Notebook changes must no longer move or resize dungeon hints.
            P::pose.scale=1.5f;P::icon_scale=1.75f;P::pose.y=80;P::map_pose.y=-40;
            auto before=m.words;auto root=map_hook.PromptRoot(m,panel,sp,true);
            assert(root!=panel+8&&m.words[root+0x18]==9);
            auto children=m.words[root+0x14];assert(m.words[children+32]==panel+8);
            std::array<float,2> original_x{},original_y{};
            for(unsigned row=0;row<2;++row) {
                auto icon=m.words[children+row*16],label=m.words[children+row*16+4];
                auto geo=m.words[icon+0x28],text_geo=m.words[label+0x28];
                assert(std::bit_cast<float>(m.words[geo+0x28])==float(row?128:96)/256);
                assert(std::bit_cast<float>(m.words[geo+0x2c])==(row?0.f:16.f/128));
                assert(m.words[text_geo+0x300]==(row?6u:11u));
                original_x[row]=std::bit_cast<float>(m.words[icon+0xec]);
                original_y[row]=std::bit_cast<float>(m.words[icon+0xfc]);
                assert(original_x[row]>std::bit_cast<float>(m.words[label+0xec]));
                if(row)assert(original_x[0]==original_x[1]);
                assert(std::bit_cast<float>(m.words[icon+0xe0])==1.f);
                assert(std::bit_cast<float>(m.words[icon+0x134])==.6f);
                assert(std::abs(std::bit_cast<float>(m.words[label+0xfc])-(row?222.f:189.8f))<.001f);
            }
            assert(map_hook.map_prompts.scratch.End(m)==sp&&m.words==before);
            map_options.prompts.x=35;map_options.prompts.y=-12;
            MM3D::DungeonMap::Apply(map_options);
            root=map_hook.PromptRoot(m,panel,sp,true);children=m.words[root+0x14];
            for(unsigned row=0;row<2;++row) {
                const auto icon=m.words[children+row*16];
                assert(std::abs(std::bit_cast<float>(m.words[icon+0xec])-original_x[row]-35)<.001f);
                assert(std::abs(std::bit_cast<float>(m.words[icon+0xfc])-original_y[row]+12)<.001f);
            }
            assert(map_hook.map_prompts.End(m)==sp&&m.words==before);
            map_options.prompts.scale=.75f;map_options.prompts.icon_scale=1.25f;
            MM3D::DungeonMap::Apply(map_options);
            root=map_hook.PromptRoot(m,panel,sp,true);children=m.words[root+0x14];
            for(unsigned row=0;row<2;++row) {
                const auto icon=m.words[children+row*16];
                assert(std::bit_cast<float>(m.words[icon+0xe0])==.75f*1.25f);
            }
            assert(map_hook.map_prompts.End(m)==sp&&m.words==before);
            MM3D::DungeonMap::Apply({});
            P::pose.scale=1;P::icon_scale=1;P::pose.y=0;P::map_pose.y=-16.1f;
            map_hook.pass=5;assert(map_hook.PromptRoot(m,panel,sp,true)==panel+8);
            map_hook.map_prompts.scratch.End(m);assert(m.words==before);
            // Mirrored Items navigation uses the selected defaults on both
            // normal map modes, composes below existing prompts, excludes warp.
            namespace I=MM3D::ItemsMapPrompt;
            I::Hook reverse;
            // This hook also runs while no map owner has been captured. Never
            // read owner-relative fields at low unmapped guest addresses.
            struct CheckedMapMemory {
                Memory& source;
                std::optional<U32> Read(U32 at){assert(at!=0x74c);return source.Read(at);}
                void Write(U32 at,U32 value){source.Write(at,value);}
            } checked{m};
            MM3D::DungeonMap::Hook uncaptured;
            const auto idle=m.words;
            assert(reverse.MapRoot(checked,uncaptured,panel,sp,panel+8,false)==panel+8);
            assert(!reverse.prompt.End(m)&&m.words==idle);
            const auto arrows=m.Alloc(0x60);m.words[arrows+4]=8u<<16;m.words[entries+32]=arrows;
            map_hook.owner=m.Alloc(0x800);map_hook.controller=m.Alloc(0x20);
            m.words[map_hook.controller+8]=map_hook.owner;m.words[map_hook.owner+0x18]=panel;
            const auto world=m.Layout("UpWorldMapHud"),all=m.Widget("all");
            m.Children(world+8,{all});m.words[all+0x134]=std::bit_cast<U32>(.6f);
            const auto native_in=m.Widget("disp_text_detail",280,220),native_out=m.Widget("disp_text_whole",280,220),title=m.Widget("place_name_g",20,20);
            const auto base=m.Widget("place_name_base",0,32), parchment=m.Widget("place_name_base_pane",0,32);
            const auto lettering=m.Widget("place_name_pane",80,58);
            m.Children(base,{parchment});m.Children(title,{lettering});
            m.Children(all,{native_in,native_out,title,base});
            m.words[map_hook.owner+0x1c]=world;map_hook.pass=3;
            {
                namespace W=MM3D::WorldMapPrompt;
                W::Hook select;
                const auto original=m.words;
                const auto group=m.Widget("disp_warp_select"),pane=m.Widget("disp_warp_select_pane");
                m.Children(all,{group});m.Children(group,{pane});m.words[pane+0x28]=geo;
                m.words[pane+0x134]=std::bit_cast<U32>(.6f);
                map_hook.pass=2;map_hook.valid=false;m.words[map_hook.owner+0x78c]=0x10000;
                const auto saved=m.words;
                W::ApplySelect({13,-9,1},{-15,-11,.75f});
                auto result=select.Root(m,map_hook,world,sp,world+8,false);
                assert(result==sp-0x2400);
                const U32 children=m.words[result+0x14],icon=m.words[children],text=m.words[children+4];
                const U32 geometry=m.words[icon+0x28];
                const auto scalar=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
                assert(scalar(geometry+0x28)==208.f/256 && scalar(geometry+0x2c)==16.f/128);
                assert(scalar(icon+0xec)>scalar(text+0xec) && scalar(icon+0xe0)==.75f);
                assert(scalar(icon+0xfc)==228-11-8*.75f && scalar(icon+0x134)==.6f);
                assert(scalar(pane+0xec)==13 && scalar(pane+0xfc)==-9);
                assert(select.End(m)==sp && m.words==saved);
                m.words[group+0xd4]=0;
                assert(select.Root(m,map_hook,world,sp,world+8,false)==world+8);
                assert(!select.End(m));
                W::ApplySelect(W::DefaultNativeSelect,W::DefaultSelect);
                m.words=original;map_hook.pass=3;map_hook.valid=true;
            }
            I::pose.x=I::DefaultPose.x;I::pose.y=I::DefaultPose.y;I::pose.scale=I::DefaultPose.scale;
            for(unsigned i=0;i<3;++i){I::elements[i].x=I::DefaultElements[i].x;I::elements[i].y=I::DefaultElements[i].y;I::elements[i].scale=I::DefaultElements[i].scale;}
            for(unsigned outside=0;outside<2;++outside) {
                m.words[map_hook.owner+0x78c]=outside<<8;map_hook.dungeon=!outside;
                map_hook.pass=outside?2:3;
                const U32 target=outside?world:panel;
                const auto saved=m.words;
                for(unsigned wrong_pass:{0u,1u,outside?3u:2u,4u,5u}) {
                    map_hook.pass=wrong_pass;
                    assert(reverse.MapRoot(m,map_hook,target,sp,target+8,false)==target+8);
                    assert(!reverse.prompt.End(m)&&m.words==saved);
                }
                map_hook.pass=outside?2:3;
                U32 composed=outside?target+8:map_hook.PromptRoot(m,panel,sp,false);
                U32 stack=outside?sp:composed;
                auto r=reverse.MapRoot(m,map_hook,target,stack,composed,false);
                assert(r==stack-0x2400&&m.words[r+0x18]==7);
                auto children=m.words[r+0x14],icon=m.words[children],arrow=m.words[children+16],label=m.words[children+4];
                assert(m.words[children+24]==composed);
                assert(std::bit_cast<float>(m.words[m.words[icon+0x28]+0x28])==176.f/256);
                assert(std::bit_cast<float>(m.words[m.words[arrow+0x28]+0x2c])==80.f/128);
                assert(m.words[m.words[label+0x28]+0x300]==5);
                assert(std::bit_cast<float>(m.words[arrow+0xec])<std::bit_cast<float>(m.words[icon+0xec]));
                assert(std::abs(std::bit_cast<float>(m.words[icon+0xec])-11.4f)<.001f);
                assert(std::abs(std::bit_cast<float>(m.words[icon+0xfc])-121.72f)<.001f);
                assert(std::bit_cast<float>(m.words[arrow+0x134])==.6f);
                assert(reverse.prompt.End(m)==stack);
                if(!outside)map_hook.map_prompts.End(m);
                assert(m.words==saved);
                for(float opacity:{0.f,.5f}) {
                    I::opacity=opacity;
                    r=reverse.MapRoot(m,map_hook,target,sp,target+8,false);
                    if(opacity==0)assert(r==target+8);
                    else {
                        auto children=m.words[r+0x14];
                        for(unsigned i=0;i<6;++i) {
                            auto n=m.words[children+i*4];const bool shadow=i==2||i==3||i==5;
                            assert(std::abs(std::bit_cast<float>(m.words[n+0x134])-.3f*(shadow?.8f:1.f))<.0001f);
                        }
                    }
                    reverse.prompt.End(m);assert(m.words==saved);
                }
                I::opacity=1;
                {
                    MM3D::WorldMapPrompt::Hook zoom;
                    const auto player=m.Alloc(12);
                    m.words[world+0x198]=player;
                    for(unsigned state:{0u,1u,2u}) for(unsigned gate:{0u,1u,2u,3u}) {
                        m.words[map_hook.owner+0x78c]=(outside<<8)|(gate!=1);
                        m.words[panel+0x2c0]=(gate!=2)<<8;
                        m.words[player+8]=gate==3;
                        m.words[target+0x170]=state;const auto zoom_before=m.words;
                        const auto composed=reverse.MapRoot(m,map_hook,target,sp,target+8,false);
                        const auto zoom_stack=composed==target+8?sp:composed;
                        auto z=zoom.Root(m,map_hook,target,zoom_stack,composed,false);
                        if(outside&&state<=1) {
                            assert(z==zoom_stack-0x2400&&m.words[z+0x18]==5);
                            auto children=m.words[z+0x14],icon=m.words[children],text=m.words[children+4],geo=m.words[text+0x28];
                            assert(m.words[children+16]==composed);
                            assert(std::bit_cast<float>(m.words[text+0xec]) < std::bit_cast<float>(m.words[icon+0xec]));
                            assert(std::bit_cast<float>(m.words[m.words[icon+0x28]+0x28])==144.f/256);
                            std::string_view label=state?"Zoom out":"Zoom in";
                            assert(m.words[geo+0x300]==label.size());
                            auto records=m.words[geo+0x2fc];float pen=0;
                            for(unsigned i=0;i<label.size();++i) {
                                auto glyph=MM3D::NotebookFont::Lookup(m,font,label[i],pen);assert(glyph);
                                for(unsigned j=0;j<15;++j)assert(m.words[records+i*60+j*4]==glyph->words[j]);
                                pen+=glyph->advance;
                            }
                            const float alpha=state || gate!=1 ? .6f : .3f;
                            assert(std::bit_cast<float>(m.words[text+0x134])==alpha);
                            assert(std::bit_cast<float>(m.words[icon+0x134])==alpha);
                        } else assert(z==composed);
                        zoom.End(m);reverse.prompt.End(m);assert(m.words==zoom_before);
                    }
                    MM3D::WorldMapPrompt::ApplyNative({25,400,.5f});
                    MM3D::WorldMapPrompt::ApplyBanner({12,-7,1.5f});
                    const auto texture_before=m.words;
                    zoom.Root(m,map_hook,target,sp,target+8,false);
                    for(auto n:{native_in,native_out}) {
                        assert(std::bit_cast<float>(m.words[n+0xec])==(outside?305:280));
                        assert(std::bit_cast<float>(m.words[n+0xfc])==(outside?620:220));
                        assert(std::bit_cast<float>(m.words[n+0xe0])==(outside?.5f:1.f));
                    }
                    assert(std::bit_cast<float>(m.words[title+0xec])==(outside?2:20));
                    assert(std::bit_cast<float>(m.words[lettering+0xec])==(outside?92:80));
                    assert(std::bit_cast<float>(m.words[lettering+0xfc])==(outside?56:58));
                    assert(std::bit_cast<float>(m.words[parchment+0xec])==(outside?-28:0));
                    assert(std::bit_cast<float>(m.words[parchment+0xfc])==(outside?17:32));
                    assert(std::bit_cast<float>(m.words[parchment+0xe0])==(outside?1.5f:1.f));
                    zoom.End(m);assert(m.words==texture_before);
                    MM3D::WorldMapPrompt::ApplyNative({});
                    MM3D::WorldMapPrompt::ApplyBanner({});
                }
                if(outside) {
                    // The early-game no-map renderer skips UpWorldMapHud but
                    // still submits its shared title in top pass2.
                    const auto header=m.Layout("SubMenuTitle"),header_all=m.Widget("all");
                    m.Children(header+8,{header_all});
                    m.words[header_all+0x134]=std::bit_cast<U32>(.4f);
                    m.words[map_hook.owner+0x20]=header;m.words[map_hook.owner+0x74c]=6;
                    const auto no_map=m.words;
                    auto r=reverse.MapRoot(m,map_hook,header,sp,header+8,false);
                    assert(r==sp-0x2400&&m.words[r+0x18]==7);
                    const auto list=m.words[r+0x14],icon=m.words[list];
                    assert(m.words[list+24]==header+8);
                    assert(std::bit_cast<float>(m.words[m.words[icon+0x28]+0x28])==176.f/256);
                    assert(std::bit_cast<float>(m.words[icon+0x134])==.4f);
                    assert(reverse.prompt.End(m)==sp&&m.words==no_map);
                    assert(reverse.MapRoot(m,map_hook,world,sp,world+8,false)==world+8);
                    assert(!reverse.prompt.End(m)&&m.words==no_map);
                    for(unsigned invalid:{0u,1u,2u}) {
                        m.words=no_map;
                        if(invalid==0)map_hook.pass=5;
                        if(invalid==1)m.words[map_hook.owner+0x78c]|=0x10000;
                        if(invalid==2)m.words[map_hook.controller+8]=0;
                        const auto guarded=m.words;
                        assert(reverse.MapRoot(m,map_hook,header,sp,header+8,false)==header+8);
                        assert(!reverse.prompt.End(m)&&m.words==guarded);map_hook.pass=2;
                    }
                    m.words=no_map;m.words[map_hook.owner+0x74c]=0;
                    const auto normal=m.words;
                    assert(reverse.MapRoot(m,map_hook,header,sp,header+8,false)==header+8);
                    assert(!reverse.prompt.End(m)&&m.words==normal);
                }
                m.words[map_hook.owner+0x78c]|=0x10000;const auto warp=m.words;
                assert(reverse.MapRoot(m,map_hook,target,sp,target+8,false)==target+8);
                assert(!reverse.prompt.End(m)&&m.words==warp);
            }
            m.words=routed;
        }
        // A missing font or unmapped scratch never duplicates the bottom UI above.
        m.words[tg+0x28]=0;auto missing=m.words;
        assert(hook.Root(m,oc,sp,false)==oc+8&&!(m.words[oc+8+0xd4]&1));
        hook.End(m);assert(m.words==missing);m.words=routed;
        m.words=native;O::enabled=false;auto disabled=m.words;hook.Pass(m,manager,5);
        assert(!hook.panel&&m.words==disabled);O::enabled=true;
        m.Queue(bottom,{m.Layout("MenuMusicList")});auto songs=m.words;hook.Pass(m,manager,5);
        assert(!hook.panel&&m.words==songs);
    }
    m.words[owner+0x360]=0x100;
    // Only Event Notes changes Select to X; other notebook pages retain Select.
    for(U32 page:{0u,1u,2u})for(U32 buttons:{0u,1u,4u,0x400u,0x404u,0x800u}) {
        m.words[owner+0xc]=page;m.words[owner+0x40]=layout;
        const U32 cpsr=0xb0000010;
        U32 pc=0x7d04c8;
        const auto flags=MM3D::NativeNotebook::MapInputFlags(m,owner,buttons,cpsr,pc);
        assert(pc==(page==0 && (buttons&0x400)?0x7d04e0u:0x7d04c8u));
        assert((flags&0x40000000u)==((buttons&(page==0?0x400u:4u))?0u:0x40000000u));
        assert((flags&~0xc0000000u)==(cpsr&~0xc0000000u));
        assert(!(flags&0x80000000u));
    }
    m.words[owner+0xc]=0;m.words[owner+0x40]=0;
    U32 pc=0x7d04c8;
    assert(MM3D::NativeNotebook::MapInputFlags(m,owner,4,0,pc)==0 && pc==0x7d04c8);
    P::schedule_enabled=false;
    P::map_enabled=false;P::enabled=true;P::pose.x=0;P::pose.y=0;P::pose.scale=1;
    P::Hook hook;const auto original=m.words;
    const auto root=hook.Build(m,layout,owner,sp,.5f);
    assert(root==sp-P::ScratchSize&&P::status==3);
    auto children=*m.Read(root+0x14);assert(m.Read(root+0x18)==5);
    for (unsigned i=0;i<5;++i) assert(hook.OwnsPromptPane(*m.Read(children+i*4))==(i<4));
    assert(m.Read(children+16)==layout+8);
    const auto icon=*m.Read(children),g=*m.Read(icon+0x28);
    assert(m.Read(g+0x10)==parts+0xc&&m.Read(g+0xc)==0x00010101);
    assert(m.Read(icon+0xdc)==0x42000000&&std::bit_cast<float>(*m.Read(icon+0x10c))==-10.f);
    assert(std::bit_cast<float>(*m.Read(g+0x28))==.4375f);
    assert(std::bit_cast<float>(*m.Read(icon+0x134))==.5f);
    const auto label=*m.Read(children+4),text_geo=*m.Read(label+0x28),glyphs=*m.Read(text_geo+0x2fc);
    assert(m.Read(text_geo+4)==3&&m.Read(text_geo+0x300)==P::Label.size());
    assert(std::bit_cast<float>(*m.Read(label+0xe0))==.75f);
    float pen=0;
    for(unsigned i=0;i<P::Label.size();++i) {
        const auto at=glyphs+i*60;const unsigned index=chars.find(P::Label[i]);
        assert(m.Read(at)==header+0x1000&&m.Read(at+4)==0x6756&&m.Read(at+8)==0x1401);
        assert(std::bit_cast<float>(*m.Read(at+20))==pen-1);
        assert(std::bit_cast<float>(*m.Read(at+40))==float(index%16)/16);
        assert(m.Read(at+56)==0xffffffff);
        pen+=P::Label[i]==' '?4:8+unsigned(P::Label[i])%3;
    }
    constexpr float column=116.f*12.f/18.f+4.f;
    assert(std::abs(std::bit_cast<float>(*m.Read(icon+0xec))-column)<.0001f);
    assert(std::abs(std::bit_cast<float>(*m.Read(label+0xec))+pen*.75f+4.f-column)<.0001f);
    assert(hook.End(m)==sp&&m.words==original&&hook.frames.empty());
    P::map_enabled=true;
    for(bool a:{true,false})for(float icons:{.5f,1.f,2.f}) {
        P::icon_scale=icons;
        P::enabled=a;P::map_pose.x=10;P::map_pose.y=-20;P::map_pose.scale=1.5f;
        const auto both=hook.Build(m,layout,owner,sp,.5f);
        assert(both!=layout+8&&m.Read(both+0x18)==(a?7u:5u));
        const auto entries=*m.Read(both+0x14),map_text=*m.Read(entries+(a?8:0));
        const auto map_geo=*m.Read(map_text+0x28);
        assert(m.Read(map_geo+0x300)==P::MapLabel.size());
        assert(std::bit_cast<float>(*m.Read(map_text+0xfc))==159.f);
        assert(std::bit_cast<float>(*m.Read(map_text+0x134))==.5f);
        const auto x_icon=*m.Read(entries+(a?12:4)),x_geo=*m.Read(x_icon+0x28);
        assert(m.Read(x_geo+4)==6&&m.Read(x_geo+0x10)==parts+0xc);
        assert(std::bit_cast<float>(*m.Read(x_geo+0x28))==144.f/256.f);
        assert(std::bit_cast<float>(*m.Read(x_geo+0x20))==16.f);
        assert(std::bit_cast<float>(*m.Read(x_icon+0xec))>std::bit_cast<float>(*m.Read(map_text+0xec)));
        assert(std::bit_cast<float>(*m.Read(x_icon+0xfc))==168.f-12.f*icons);
        assert(std::bit_cast<float>(*m.Read(x_icon+0xe0))==1.5f*icons);
        assert(std::bit_cast<float>(*m.Read(x_icon+0xf4))==1.5f*icons);
        assert(std::abs(std::bit_cast<float>(*m.Read(x_icon+0xec))-(10.f+1.5f*column))<.0001f);
        assert(std::bit_cast<float>(*m.Read(x_icon+0x134))==.5f);
        assert(hook.End(m)==sp&&m.words==original);
    }
    // Third prompt fits the same scratch reservation, including all three labels.
    P::schedule_enabled=true;P::enabled=true;P::schedule_y=-40;P::icon_scale=1;
    P::pose.scale=1;P::pose.x=0;
    auto triple=hook.Build(m,layout,owner,sp,.5f);
    assert(m.Read(triple+0x18)==9);
    auto entries3=*m.Read(triple+0x14),schedule_text=*m.Read(entries3+16),y_icon=*m.Read(entries3+20);
    auto y_geo=*m.Read(y_icon+0x28);
    assert(m.Read(*m.Read(schedule_text+0x28)+0x300)==P::ScheduleLabel.size());
    assert(std::bit_cast<float>(*m.Read(y_geo+0x28))==160.f/256.f);
    assert(std::bit_cast<float>(*m.Read(y_icon+0xfc))==160.f);
    assert(std::bit_cast<float>(*m.Read(y_icon+0xec))>std::bit_cast<float>(*m.Read(schedule_text+0xec)));
    auto return_text=*m.Read(entries3+28),return_geo=*m.Read(return_text+0x28);
    assert(m.Read(return_geo+0x300)==6);
    assert(hook.End(m)==sp&&m.words==original);
    // Both pages keep the same row heights and scales and fit their localized labels.
    auto schedule_layout=m.Layout("MenuSchedule"),schedule_all=m.Widget("all"),schedule_detail=m.Widget("sche_quest_detail");
    m.Children(schedule_layout+8,{schedule_all});m.Children(schedule_all,{schedule_detail});m.Children(schedule_detail,{text});
    const U32 idle=m.words[owner+0x14];
    for(const auto page:{layout,schedule_layout})for(unsigned phase=1;phase<=10;++phase) {
        m.words[owner+0x14]=phase<<8|255;
        const auto before=m.words;
        assert(hook.Build(m,page,owner,sp,1.f)==page+8);
        assert(!hook.End(m) && m.words==before);
    }
    m.words[owner+0x14]=idle;
    // Verify the actual localized runs on both pages, including the final
    // glyph of each row, so another translation cannot overwrite its neighbor.
    const auto archive=m.Alloc(16);
    m.words[0x6b373c]=archive;m.words[archive]=0x47534d47;m.words[archive+4]=1;
    P::pose.x=P::map_pose.x=331.4f;
    P::pose.scale=P::map_pose.scale=.69f;
    P::icon_scale=.9f;
    std::array<std::array<U32,2>,4> event_icon_positions{};
    for_languages([&](unsigned lang) {
      for(bool schedule:{false,true}) {
        m.words[archive+12]=lang;
        const auto before=m.words;
        const auto page=schedule?schedule_layout:layout;
        const auto root=hook.Build(m,page,owner,sp,1.f);
        assert(root!=page+8 && m.Read(root+0x18)==9);
        const auto children=*m.Read(root+0x14);
        for(unsigned i=0;i<4;++i) {
            const auto icon=*m.Read(children+4*std::array<unsigned,4>{0,3,5,6}[i]);
            const std::array<U32,2> position{*m.Read(icon+0xec),*m.Read(icon+0xfc)};
            assert(std::abs(std::bit_cast<float>(position[0])-(331.4f+column*.69f))<.0001f);
            if(schedule)assert(position==event_icon_positions[i]);
            else event_icon_positions[i]=position;
        }
        for(auto [index,label]:std::array<std::pair<unsigned,std::string_view>,4>{{
                {1,schedule?P::ScheduleDetailsLabel:P::Label},{2,schedule?P::AlarmLabel:P::MapLabel},
                {4,schedule?P::EventsLabel:P::ScheduleLabel},{7,schedule?"Back":"Return"}}}) {
            const auto geo=*m.Read(*m.Read(children+4*index)+0x28);
            assert(m.Read(geo+0x118)==0x12000134);
            for(U32 offset:{0x34u,0x38u})assert(std::bit_cast<float>(*m.Read(geo+offset))==1.f);
            for(U32 channel=0;channel<4;++channel)
                assert(std::bit_cast<float>(*m.Read(geo+0x58+4*channel))==(channel==3?.9f:0.f));
            const auto record=*m.Read(geo+0x2fc);
            const auto codes=Codes(Translate(lang,label));
            assert(m.Read(geo+0x300)==codes.size());
            float pen=0;
            for(unsigned i=0;i<codes.size();++i) {
                const auto glyph=MM3D::NotebookFont::Lookup(m,font,codes[i],pen);
                assert(glyph);
                for(unsigned k=0;k<15;++k)assert(m.Read(record+i*60+4*k)==glyph->words[k]);
                pen+=glyph->advance;
            }
            const auto pane=*m.Read(children+4*index);
            const float right=std::bit_cast<float>(*m.Read(pane+0xec))+pen*std::bit_cast<float>(*m.Read(pane+0xe0));
            assert(std::abs(right-(331.4f+(column-4.f)*.69f))<.0001f);
        }
        assert(hook.End(m)==sp && m.words==before);
      }
    });
    P::pose.x=0;P::map_pose.x=10;P::icon_scale=1;
    m.words[archive+12]=2;
    for(float scale:{.75f,1.f,1.5f})for(float gap:{16.1f,20.f}) {
        P::pose.scale=scale;P::map_pose.scale=scale;P::map_pose.y=-gap;
        auto before=m.words;
        auto event_root=hook.Build(m,layout,owner,sp,.5f);
        const auto event_children=m.words[event_root+0x14];
        std::array<std::array<U32,4>,6> transforms{};
        for(unsigned i=0;i<6;++i)for(unsigned j=0;j<4;++j)
            transforms[i][j]=m.words[m.words[event_children+4*i]+std::array<U32,4>{0xec,0xfc,0xe0,0xf4}[j]];
        hook.End(m);assert(m.words==before);
        MM3D::NativeNotebook::Hook notebook;notebook.active=true;notebook.schedule=true;
        notebook.pass=3;notebook.panel=schedule_layout;notebook.notebook_owner=owner;notebook.detail_opacity=.5f;
        const auto root=notebook.PromptRoot(m,schedule_layout,sp);
        assert(root!=schedule_layout+8&&m.words[root+0x18]==9);
        const auto children=m.words[root+0x14];
        for(unsigned i=0;i<6;++i)for(unsigned j=1;j<4;++j)
            assert((m.words[m.words[children+4*i]+std::array<U32,4>{0xec,0xfc,0xe0,0xf4}[j]]==transforms[i][j]));
        for(auto [slot,label]:std::array<std::pair<unsigned,std::string_view>,4>{{{1,P::ScheduleDetailsLabel},{2,P::AlarmLabel},{4,P::EventsLabel},{7,"Back"}}}) {
            auto geometry=m.words[m.words[children+4*slot]+0x28];
            assert(m.words[geometry+0x300]==label.size());
            auto glyphs=m.words[geometry+0x2fc];
            for(unsigned i=0;i<label.size();++i)
                assert(std::bit_cast<float>(m.words[glyphs+i*60+40])==float(chars.find(label[i])%16)/16);
        }
        for(auto [icon_index,text_index]:std::array<std::pair<unsigned,unsigned>,4>{{{0,1},{3,2},{5,4},{6,7}}}) {
            const auto xpos=[&](unsigned index){return std::bit_cast<float>(m.words[m.words[children+4*index]+0xec]);};
            assert(xpos(icon_index)>xpos(text_index));
        }
        auto a_icon=m.words[children],b_icon=m.words[children+24];
        assert(std::abs(std::bit_cast<float>(m.words[b_icon+0xfc])-std::bit_cast<float>(m.words[a_icon+0xfc])-gap*scale)<.001f);
        assert(m.words[b_icon+0xec]==m.words[a_icon+0xec]&&m.words[b_icon+0xe0]==m.words[a_icon+0xe0]);
        assert(std::bit_cast<float>(m.words[m.words[b_icon+0x28]+0x28])==128.f/256.f);
        assert(notebook.prompt_hook.End(m)==sp&&m.words==before);
    }
    m.words[owner+0x44]=schedule_layout;
    const auto selected_event=m.Alloc(8);
    for(unsigned column:{0u,1u,3u,5u})for(bool has_event:{false,true}) {
        m.words[owner+0x10]=column;m.words[owner+0x59c]=has_event?selected_event:0;
        const bool available=column!=0&&has_event;
        assert(P::ScheduleDetailsAvailable(m,owner,schedule_layout)==available);
        auto before=m.words;auto root=hook.Build(m,schedule_layout,owner,sp,.5f);
        assert(root!=schedule_layout+8);auto children=m.words[root+0x14];
        for(unsigned i=0;i<6;++i)
            assert(std::bit_cast<float>(m.words[m.words[children+4*i]+0x134])==(i<2&&!available?.2f:.5f));
        hook.End(m);assert(m.words==before);
    }
    P::pose.scale=1;P::map_pose.scale=1.5f;
    // Both pages follow their scrollbar even with a hidden description.
    // The separate map overlay fade still composes with the page fade.
    for(bool schedule:{false,true}) {
        const auto page=schedule?schedule_layout:layout;
        const auto parent=schedule?schedule_detail:detail;
        auto contents=m.Widget(schedule?"sqd_window00":"qld_window00");
        auto text_group=m.Widget("e_contents_g");m.Children(text_group,{text});
        m.words[text_group+0x134]=std::bit_cast<U32>(1.f);
        m.words[text_group+0xd4]&=~1u; // native exit hides text without fading its alpha
        m.Children(parent,{contents,text_group});
        auto scrollbar=m.Layout("ScrollBar"),bar_all=m.Widget("all");
        m.Children(scrollbar+8,{bar_all});m.words[owner+(schedule?0x5c0:0x78)]=scrollbar;
        m.words[contents+0x134]=0;
        MM3D::NativeNotebook::Hook notebook;notebook.active=true;notebook.schedule=schedule;
        notebook.pass=3;notebook.panel=page;notebook.notebook_owner=owner;notebook.detail_opacity=.5f;
        for(float alpha:{1.f,.75f,.25f,0.f})for(float map_fade:{1.f,.5f}) {
            notebook.detail_opacity=map_fade;
            m.words[bar_all+0x134]=std::bit_cast<U32>(alpha);
            auto before=m.words;auto root=notebook.PromptRoot(m,page,sp);
            if(alpha==0)assert(root==page+8);
            else {
                assert(root!=page+8);auto children=m.words[root+0x14];
                for(unsigned i=0;i<8;++i) {
                    float expected=alpha*map_fade;
                    if(schedule&&i<2&&!P::ScheduleDetailsAvailable(m,owner,page).value_or(true))expected*=.4f;
                    for(U32 off:{0x128u,0x12cu,0x130u,0x134u})
                        assert(std::bit_cast<float>(m.words[m.words[children+4*i]+off])==expected);
                }
            }
            notebook.prompt_hook.End(m);assert(m.words==before);
        }
        m.Children(parent,{text});
        m.words[owner+(schedule?0x5c0:0x78)]=0;
    }
    // Availability follows the selected row/column, and dims both A panes only.
    const auto events=m.Alloc(128*0x12);
    m.words[owner+0x6c]=events;m.words[owner+0x254]=0x00010100;
    const auto setbyte=[&](U32 at,U32 value) {
        auto& word=m.words[at&~3u];const auto shift=(at&3)*8;
        word=(word&~(255u<<shift))|(value<<shift);
    };
    setbyte(events+0x12,2);setbyte(events+0x12+4,7);
    for(auto [at,word]:P::AvailabilityCode)m.words[at]=word;
    for(U32 flags:{0u,0x80u})for(U32 details:{0u,1u}) {
        setbyte(0x7751d8+0x18ac+14,flags);setbyte(0x72f060+0x18+56,details);
        const bool available=details&&!(flags&0x80);
        assert(P::DetailsAvailable(m,owner)==available);
        auto before=m.words;
        const auto root=hook.Build(m,layout,owner,sp,.5f),children=*m.Read(root+0x14);
        for(U32 i=0;i<6;++i)for(U32 a=0;a<4;++a)
            assert(std::bit_cast<float>(*m.Read(*m.Read(children+i*4)+0x128+a*4))==
                   (i<2&&!available?.2f:.5f));
        assert(hook.End(m)==sp&&m.words==before);
    }
    m.words[owner+0x254]=0x0001ff00;assert(!P::DetailsAvailable(m,owner).has_value());
    m.words[owner+0x254]=0x00ff0100;assert(!P::DetailsAvailable(m,owner).has_value());
    // Keep both bright and dim prompts stable through a stale sub-event index,
    // then apply the destination state as soon as its selection becomes valid.
    for(bool source:{false,true})for(bool destination:{false,true}) {
        setbyte(0x7751d8+0x18ac+14,0);
        for(unsigned step=0;step<3;++step) {
            m.words[owner+0x254]=(step==1?0x00050100:0x00010100);
            setbyte(0x72f060+0x18+56,step==0?source:destination);
            const bool expected=step<2?source:destination;
            auto before=m.words;auto root=hook.Build(m,layout,owner,sp,.5f);
            assert(root!=layout+8);auto children=m.words[root+0x14];
            for(unsigned i=0;i<6;++i)
                assert(std::bit_cast<float>(m.words[m.words[children+4*i]+0x134])==(i<2&&!expected?.2f:.5f));
            hook.End(m);assert(m.words==before);
        }
    }
    m.words[owner+0x254]=0x00010100;
    m.words.erase((0x72f060+0x18+56)&~3u);assert(!P::DetailsAvailable(m,owner).has_value());
    m.words[0x1c12d0]^=1;assert(!P::AvailabilityCodeMatches(m));
    assert(!P::DetailsAvailable(m,owner).has_value());
    m.words=original;
    P::schedule_enabled=false;
    for(U32 page:{0u,1u,2u})for(U32 buttons:{0u,4u,0x100u,0x800u,0x900u}) {
        m.words[owner+0xc]=page;m.words[owner+0x40]=layout;
        const auto flags=MM3D::NativeNotebook::ScheduleInputFlags(m,owner,buttons,0xf0000010);
        assert((flags&0x40000000u)==((buttons&0x800u)?0u:0x40000000u));
        assert((flags&~0x40000000u)==0x10000010u);
    }
    m.words=original;
    P::icon_scale=1;
    P::map_enabled=false;P::map_pose.x=0;P::map_pose.y=0;P::map_pose.scale=1;
    for(unsigned mode=0;mode<7;++mode) {
        m.words=original;P::enabled=mode!=0;
        if(mode==1)m.words[tg+0x28]=0;
        if(mode==2)m.words.erase(sp-P::ScratchSize*2);
        if(mode==3)m.words[prompt+0x180]=0;
        if(mode==4)m.words[P::RegistryLiteral]=0;
        if(mode==6)m.words[header+0x14]=0;
        auto before=m.words;
        assert(hook.Build(m,layout,owner,sp,mode==5?0.f:1.f)==layout+8);
        assert(!hook.End(m)&&m.words==before);
    }
    m.words=original;P::enabled=true;
    assert(!MM3D::NotebookFont::Lookup(m,font,'~',0));
    MM3D::NativeNotebook::Hook notebook;notebook.active=true;notebook.panel=layout;notebook.notebook_owner=owner;
    for(auto pass:{2u,3u,5u}) {
        notebook.pass=pass;auto r=notebook.PromptRoot(m,layout,sp);
        assert((r!=layout+8)==(pass==3));notebook.prompt_hook.End(m);assert(m.words==original);
    }
    notebook.schedule=true;notebook.pass=3;
    assert(notebook.PromptRoot(m,layout,sp)==layout+8);notebook.prompt_hook.End(m);
}
void ItemPresentChecks() {
    namespace P=MM3D::NativeItemPresent;
    {
        Memory tm;P::Hook th;
        th.owner=tm.Alloc(0x100);auto player=tm.Alloc(0x18),anim=tm.Alloc(0x18);
        tm.words[th.owner+0x34]=player;tm.words[player+0xc]=anim;
        auto node=tm.Widget("item_panel_g",-96,0);
        tm.words[node+0x3c]=std::bit_cast<U32>(32.f);
        th.frame[P::Confirm]={435.6f,481.4f,1.f};
        th.frame[P::Return]={-512.f,435.6f,1.f};
        th.frame[P::Description].x=9999; // Description cannot affect travel bounds.
        for(bool opening:{true,false})for(float f:{0.f,1.5f,3.f,4.5f,6.f}) {
            tm.words[anim+8]=tm.String(opening?"in_item_presen_anim":"out_item_presen_anim");
            tm.words[player+0x10]=std::bit_cast<U32>(f);th.ReadTransition(tm);
            assert(th.transitioning);
            const float expected=-368*(opening?1-f/6:f/6);
            assert(std::abs(th.transition_x-expected)<.001f);
            std::vector<P::Hook::Write> writes;std::vector<U32> seen;
            assert(th.Move(tm,node,P::Panel,writes,seen));
            auto before=tm.words;for(auto w:writes)tm.Write(w.address,w.after);
            assert(std::abs(std::bit_cast<float>(tm.words[node+0xec])-(32+expected))<.001f);
            for(auto w:writes)tm.Write(w.address,w.before);assert(tm.words==before);
        }
        tm.words[anim+8]=tm.String("out_btn_decide_anim");th.ReadTransition(tm);assert(!th.transitioning);
    }
    {
        Memory im;auto owner=im.Alloc(0x220),layout=im.Layout("MenuItemPresen");im.words[owner+0x28]=layout;
        assert(P::SkipIntro(im,owner));im.words[owner+0x21c]=1;assert(!P::SkipIntro(im,owner));
        im.words[owner+0x21c]=0;P::enabled=false;assert(!P::SkipIntro(im,owner));P::enabled=true;
        im.words[owner+0x28]=im.Layout("MenuItem");assert(!P::SkipIntro(im,owner));
        assert(P::IntroInstruction(P::IntroPC,P::IntroWord)==(0xef000000|P::IntroSVC));
        assert(P::IntroInstruction(P::IntroPC,P::IntroWord^1)==(P::IntroWord^1));
    }
    {
        Memory code;
        code.words = {{0x569d28, 0xe3a010ff}, {0x569d2c, 0xe1a00006}, {0x569d30, 0xebf1943b},
                      {0x569d90, 0x1d808a03}, {0x569f48, 0x37d55c}, {0x5bc710, 0xe3a010ff},
                      {0x5bc718, 0xebf049c1}};
        for (auto& [pc, word] : code.words) {
            assert(P::ShiroIntroInstruction(code, pc, word) ==
                   (pc == P::ShiroIntroPC ? 0xe320f000u : word));
            word ^= 1;
            const auto call = code.words.at(P::ShiroIntroPC);
            assert(P::ShiroIntroInstruction(code, P::ShiroIntroPC, call) == call);
            word ^= 1;
        }
    }
    Memory m;P::Options options;options.poses[P::Background]={-23,99,1.8f};options.poses[P::Panel]={10,20,.5f};
    options.poses[P::Right]={-20,8,.75f};options.poses[P::Prompt]={30,9,1.2f};P::Apply(options);
    const auto owner=m.Alloc(0x300),panel=m.Layout("MenuItemPresen"),all=m.Widget("all"),group=m.Widget("presen_item_collect");
    const auto slots=m.Widget("item_set_pos_g"),grid=m.Widget("item_panel_g",100,60),right=m.Widget("right_base_g",280,20);
    const auto prompt=m.Widget("disp_item_name",160,224),back=m.Widget("btn_return_l"),confirm=m.Widget("btn_decide_g");
    m.Children(panel+8,{all});m.Children(all,{group,prompt,back,confirm});m.Children(group,{slots,grid,right});
    {
        P::Hook pose_hook;
        const auto unrelated=m.Layout("MessageWindow");
        const auto native=m.words;
        for(float alpha:{0.f,.5f,1.f}) {
            m.words[prompt+0x98]=std::bit_cast<U32>(.8f+.2f*alpha);
            m.words[prompt+0x9c]=std::bit_cast<U32>(.8f+.2f*alpha);
            m.words[prompt+0xd0]=std::bit_cast<U32>(alpha);
            const auto before=m.words;
            pose_hook.BeginPromptPose(m,panel);
            auto expected=before;
            for(U32 off:{0x98u,0x9cu,0xd0u})expected[prompt+off]=std::bit_cast<U32>(1.f);
            expected[prompt+0xd4]|=0x04001800;expected[prompt+0xd8]|=0x04001800;
            assert(m.words==expected); // Translation, colors, other groups and clocks untouched.
            pose_hook.BeginPromptPose(m,unrelated);pose_hook.EndPromptPose(m);
            assert(m.words==expected); // Nested layout must not restore the parent early.
            pose_hook.EndPromptPose(m);assert(m.words==before);
        }
        P::enabled=false;auto before=m.words;
        pose_hook.BeginPromptPose(m,panel);pose_hook.EndPromptPose(m);
        assert(m.words==before);P::enabled=true;
        m.words.erase(prompt+0xd8);before=m.words;
        pose_hook.BeginPromptPose(m,panel);pose_hook.EndPromptPose(m);
        assert(m.words==before); // Incomplete input must not partially change the pose.
        m.words=native;
    }
    m.words[owner+0x28]=panel;
    std::vector<U32> entries{panel},nodes;
    for(unsigned i=0;i<20;++i) {
        auto icon=m.Layout("ItemIconButton",10,20),node=m.Widget("slot");
        m.words[owner+0x5c+i*4]=icon;m.words[icon+0x184]=owner+0x24;
        m.words[node+0x20]=icon;entries.push_back(icon);nodes.push_back(node);
    }
    m.Children(slots,nodes);
    const auto cursor=m.Layout("CursorItemCollect",10,20),bg=m.Layout("CommonBottomBg");
    const auto brown_right=m.Brown(bg);
    m.words[owner+8]=cursor;m.words[owner+4]=bg;entries.push_back(cursor);
    const auto manager=m.Alloc(32),q1=m.Alloc(0x848),q3=m.Alloc(0x848),q4=m.Alloc(0x848),q5=m.Alloc(0x848);
    m.words[manager+12]=q1;m.words[manager+20]=q3;m.words[manager+24]=q4;m.words[manager+28]=q5;
    m.Queue(q4,{bg});m.Queue(q5,entries);auto original=m.words;P::Hook h;
    P::enabled=false;h.Pass(m,manager,4);assert(!h.panel&&m.words==original);P::enabled=true;
    h.Pass(m,manager,4);assert(h.panel==panel&&m.words[q4+0x844]==0&&m.words[q1+0x844]==26);
    const auto backdrop=m.words;h.Pass(m,manager,1);
    for(unsigned draw=0;draw<26;++draw) {
        h.Begin(m,bg);
        const auto f=[&](U32 off){return std::bit_cast<float>(m.words[brown_right+off]);};
        assert(f(0xfc)==background_pose.y.load()-(draw%2?240*background_pose.scale.load():0.f));
        if(draw<24) {assert(f(0x128)==0&&f(0x134)>0&&f(0x134)<.5f);}
        else {assert(f(0x128)==1);assert(f(0xec)==-23);assert(f(0xe0)==background_pose.scale.load());}
        h.End(m);assert(m.words==backdrop);
    }
    h.Pass(m,manager,5);assert(m.words[q5+0x844]==0&&m.words[q3+0x844]==22);
    auto message=m.Layout("MessageWindow",0,0,0x450);m.words[message+0x3f4]=0x174c;
    assert(h.IsDescription(m,message));m.words[message+0x3f4]=0x1234;assert(!h.IsDescription(m,message));
    m.words[message+0x3f4]=0x174c;
    std::vector<U32> strip;
    for(unsigned i=0;i<4;++i){const char* names[]={"icon_event00_l","icon_event01_l","icon_event02_l","icon_event03_l"};strip.push_back(m.Widget(names[i],290,29+47*i));}
    auto backing=m.Widget("right_base_pane");strip.push_back(backing);m.Children(right,strip);
    auto queued=m.words;h.Pass(m,manager,3);h.Begin(m,panel);
    assert(std::bit_cast<float>(m.words[grid+0xec])==60);
    assert(std::bit_cast<float>(m.words[right+0xec])==190);
    assert(std::abs(std::bit_cast<float>(m.words[prompt+0xec])-222)<.001f);
    assert(std::bit_cast<float>(m.words[entries[1]+8+0xec])==15);
    h.End(m);assert(m.words==queued);
    h.Begin(m,cursor);assert(std::bit_cast<float>(m.words[cursor+8+0xec])==15);h.End(m);assert(m.words==queued);
    h.frame_horizontal=true;h.Begin(m,panel);
    for(unsigned i=0;i<4;++i) {
        assert(std::bit_cast<float>(m.words[strip[i]+0xec])==-20.f+.75f*(29+47*i));
        assert(std::bit_cast<float>(m.words[strip[i]+0xfc])==29.f);
        assert(std::bit_cast<float>(m.words[strip[i]+0xe0])==.75f);
    }
    assert(std::bit_cast<float>(m.words[backing+0xe4])==.75f);
    h.End(m);assert(m.words==queued);
    h.cursor_part=P::Right;h.cursor_slot=2;h.Begin(m,cursor);
    assert(std::bit_cast<float>(m.words[cursor+8+0xec])==-20.f+.75f*(10+123-290));
    h.End(m);assert(m.words==queued);
    m.words=original;m.words[all+0x18]=3;h.Pass(m,manager,4);auto before=m.words;h.Pass(m,manager,5);assert(m.words==before);
    m.words=original;m.words[owner+0x28]=0;h.Pass(m,manager,4);h.Pass(m,manager,5);assert(m.words[q5+0x844]==22);
    P::Apply(P::Options{});
}
void MaskPresentChecks() {
    namespace P=MM3D::NativeItemPresent;
    Memory m;P::Hook h;P::Options options;
    options.horizontal=true; // Mask column six must stay in the grid.
    options.poses[P::Panel]={10,20,.5f};options.poses[P::Prompt]={30,9,1.2f};
    options.poses[P::Right]={-20,8,.75f};P::ApplyMask(options);
    P::Options item_options;item_options.poses[P::Panel]={100,200,1.5f};P::Apply(item_options);
    const auto owner=m.Alloc(0x300),panel=m.Layout("MenuMaskPresen"),all=m.Widget("all");
    const auto group=m.Widget("presen_mask"),slots=m.Widget("mask_set_pos_g"),grid=m.Widget("mask_panel_g",100,60);
    const auto prompt=m.Widget("disp_mask_name",160,224),label=m.Widget("e_mask_presen_g");
    const auto back=m.Widget("btn_return_l"),confirm=m.Widget("btn_decide_g");
    m.Children(panel+8,{all});m.Children(all,{group,prompt,back,confirm});m.Children(group,{slots,grid});
    m.Children(prompt,{label,m.Widget("bb_mask_name")});m.words[label+0xd4]&=~1u;
    m.words[prompt+0x98]=m.words[prompt+0x9c]=std::bit_cast<U32>(.8f);
    m.words[prompt+0xd0]=std::bit_cast<U32>(.5f);
    m.words[owner+0x28]=panel;m.words[owner+0x18]=0x12340305;
    std::vector<U32> entries{panel},nodes;
    for(unsigned i=0;i<24;++i) {
        const auto icon=m.Layout("ItemIconButton",32+48*(i%6),29+47*(i/6)),node=m.Widget("slot");
        m.words[owner+0x50+4*i]=icon;m.words[icon+0x184]=owner+0x24;
        m.words[node+0x20]=icon;entries.push_back(icon);nodes.push_back(node);
    }
    m.Children(slots,nodes);
    const auto cursor=m.Layout("CursorItemCollect",272,170),touch=m.Layout("CursorItemCollect",272,170);
    const auto bg=m.Layout("CommonBottomBg"),other=m.Layout("Unrelated"),message=m.Layout("MessageWindow",0,0,0x450);
    m.words[message+0x3f4]=0x174c;
    m.words[owner+4]=bg;m.words[owner+8]=cursor;m.words[owner+0xc]=touch;
    entries.push_back(cursor);entries.push_back(touch);entries.push_back(other);
    const auto manager=m.Alloc(32),q1=m.Alloc(0x848),q3=m.Alloc(0x848),q4=m.Alloc(0x848),q5=m.Alloc(0x848);
    m.words[manager+12]=q1;m.words[manager+20]=q3;m.words[manager+24]=q4;m.words[manager+28]=q5;
    m.Queue(q1,{other});m.Queue(q4,{bg});m.Queue(q5,entries);
    const auto original=m.words;
    assert(!P::SkipIntro(m,owner)); // The item-only input patch never affects moon dialogue.
    P::mask_enabled=false;h.Pass(m,manager,4);assert(!h.panel&&m.words==original);P::mask_enabled=true;
    P::enabled=false; // Disabling Give Item must not disable Select Mask.
    h.Pass(m,manager,4);
    assert(h.panel==panel&&h.mask_menu&&h.icon_count==24&&!h.frame_horizontal&&h.cursor_part==P::Panel);
    assert(m.words[q4+0x844]==0&&m.words[q1+0x844]==1); // No full-screen mask backdrop on top.
    h.Pass(m,manager,5);
    assert(m.words[q5+0x844]==1&&m.words[q5+4+0x80]==other&&m.words[q3+0x844]==27);
    assert(h.IsDescription(m,message));
    auto queued=m.words;h.Pass(m,manager,3);h.Begin(m,panel);
    assert(m.words[label+0xd4]&1);
    assert(std::bit_cast<float>(m.words[grid+0xec])==60);
    assert(std::abs(std::bit_cast<float>(m.words[prompt+0xec])-222)<.001f);
    for(unsigned i=0;i<24;++i)
        assert(std::bit_cast<float>(m.words[entries[i+1]+8+0xec])==10+.5f*(32+48*(i%6)));
    h.End(m);assert(m.words==queued);
    for(U32 c:{cursor,touch}) {
        h.Begin(m,c);assert(std::bit_cast<float>(m.words[c+8+0xec])==146);
        h.End(m);assert(m.words==queued);
    }
    h.BeginPromptPose(m,panel);
    for(U32 off:{0x98u,0x9cu,0xd0u})assert(m.words[prompt+off]==std::bit_cast<U32>(1.f));
    assert(m.words[label+0xd4]&1);h.EndPromptPose(m);assert(m.words==queued);
    m.words.erase(label+0xd4);auto broken=m.words;
    h.BeginPromptPose(m,panel);h.EndPromptPose(m);assert(m.words==broken);m.words=queued;

    // The mask player is at +0x30; +0x34 contains an animation resource.
    const auto player=m.Alloc(0x18),anim=m.Alloc(0x18);m.words[owner+0x30]=player;
    m.words[owner+0x34]=anim;m.words[player+0xc]=anim;
    m.words[grid+0x3c]=std::bit_cast<U32>(100.f);m.words[grid+0x40]=std::bit_cast<U32>(60.f);
    float travel=0;
    for(bool opening:{true,false}) {
        m.words[anim+8]=m.String(opening?"in_mask_presen_anim":"out_mask_presen_anim");
        for(float f:{0.f,1.5f,3.f,4.5f,6.f}) {
            m.words[player+0x10]=std::bit_cast<U32>(f);h.ReadTransition(m);
            assert(h.transitioning);
            if(opening&&f==0)travel=-h.transition_x;
            assert(travel>0);
            assert(std::abs(h.transition_x+travel*(opening?1-f/6:f/6))<.001f);
            m.words[grid+0xec]=std::bit_cast<U32>(-96.f); // Native animation must not add a second slide.
            const auto before=m.words;std::vector<P::Hook::Write> writes;std::vector<U32> seen;
            assert(h.Move(m,grid,P::Panel,writes,seen));for(auto w:writes)m.Write(w.address,w.after);
            assert(std::abs(std::bit_cast<float>(m.words[grid+0xec])-(60+h.transition_x))<.001f);
            for(auto w:writes)m.Write(w.address,w.before);assert(m.words==before);
        }
    }
    m.words[anim+8]=m.String("in_item_presen_anim");h.ReadTransition(m);assert(!h.transitioning);
    // Invalid layout/owner/icon data leaves both queues and guest state untouched.
    for(U32 address:{owner+0x28,owner+0x50+23*4,group+0x18}) {
        m.words=original;m.words[address]=0;const auto before=m.words;
        h.Pass(m,manager,4);h.Pass(m,manager,5);assert(!h.panel&&m.words==before);
    }
    P::Apply({});P::ApplyMask({});
}
void InventoryNavigationChecks() {
    namespace N=MM3D::InventoryNavigation;
    Memory m;auto owner=m.Alloc(0x180),sp=m.Alloc(24),layout=m.Layout("MenuItem");
    m.words[owner+0xc0]=layout;m.words[owner+0xa0]=5u<<24;
    for(unsigned i=0;i<5;++i){auto icon=m.Layout("ItemIconButton",32+48*i,32);m.words[owner+0xd0+i*4]=icon;}
    enabled=true;bar_enabled=true;x=0;scale=1;bar_x=0;bar_scale=1;bar_spacing=64;
    const auto move=[&](unsigned c,unsigned r,bool vertical,int delta) {
        m.words[owner+0x18]=0xabcd0000u|c|(r<<8);
        m.words[sp+20]=vertical?(delta<0?0x5c1434:0x5c1464):(delta<0?0x5c149c:0x5c14d4);
        const bool changed=N::Move(m,owner,sp,vertical,U32(delta));
        assert((m.words[owner+0x18]&0xffff0000u)==0xabcd0000u);return changed;
    };
    const unsigned up[]={0,1,1,2,3},down[]={0,1,3,4};
    for(unsigned c=0;c<5;++c){assert(move(c,0,true,-1));assert((m.words[owner+0x18]&65535)==(5u|(up[c]<<8)));}
    for(unsigned c=0;c<5;++c){assert(move(c,3,true,1));assert((m.words[owner+0x18]&65535)==(5u|(up[c]<<8)));}
    for(unsigned r=0;r<4;++r){assert(move(5,r,true,1));assert((m.words[owner+0x18]&65535)==down[r]);
        assert(move(5,r,false,1));assert(((m.words[owner+0x18]>>8)&255)==((r+1)%4));
        assert(move(5,r,false,-1));assert(((m.words[owner+0x18]>>8)&255)==((r+3)%4));
        assert(move(5,r,true,-1));assert((m.words[owner+0x18]&65535)==(down[r]|0x300u));}
    assert(!move(2,2,true,-1));assert(!move(2,0,true,1));
    assert(move(4,2,false,1));assert((m.words[owner+0x18]&65535)==0x200);
    assert(move(0,2,false,-1));assert((m.words[owner+0x18]&65535)==0x204);
    bar_x=200;assert(move(4,0,true,-1));assert(((m.words[owner+0x18]>>8)&255)==0);bar_x=0;
    bar_enabled=false;assert(!move(0,0,true,-1));bar_enabled=true;
    m.words[owner+0xc0]=m.Layout("MenuMask");assert(!move(0,0,true,-1));
    m.words[owner+0xa0]=6u<<24;masks_x=0;masks_scale=1;
    m.words[owner+0xd0+5*4]=m.Layout("ItemIconButton",272,32);
    const unsigned mask_up[]={0,1,1,2,3,3};
    for(unsigned c=0;c<6;++c) {
        assert(move(c,0,true,-1));assert((m.words[owner+0x18]&65535)==(6u|(mask_up[c]<<8)));
        assert(move(c,3,true,1));assert((m.words[owner+0x18]&65535)==(6u|(mask_up[c]<<8)));
    }
    for(unsigned r=0;r<4;++r) {
        assert(move(6,r,true,1));assert((m.words[owner+0x18]&65535)==down[r]);
        assert(move(6,r,false,1));assert(((m.words[owner+0x18]>>8)&255)==((r+1)%4));
        assert(move(6,r,false,-1));assert(((m.words[owner+0x18]>>8)&255)==((r+3)%4));
        assert(move(6,r,true,-1));assert((m.words[owner+0x18]&65535)==(down[r]|0x300u));
    }
    assert(move(5,2,false,1));assert((m.words[owner+0x18]&65535)==0x200);
    assert(move(0,2,false,-1));assert((m.words[owner+0x18]&65535)==0x205);
    assert(!move(5,2,true,-1));
    masks_x=-100;masks_scale=.5f;
    assert(move(5,0,true,-1));assert((m.words[owner+0x18]&65535)==6);
    assert(move(6,3,true,1));assert((m.words[owner+0x18]&65535)==5);
    bar_enabled=false;assert(!move(0,0,true,-1));bar_enabled=true;
    masks_x=0;masks_scale=1;m.words[owner+0xc0]=layout;m.words[owner+0xa0]=5u<<24;
    m.words[sp+20]=0;auto before=m.words;assert(!N::Move(m,owner,sp,true,1)&&m.words==before);
    x=0;scale=.8f;bar_scale=.65f;bar_spacing=64;
}
void BottomStripNavigationChecks() {
    namespace N=MM3D::InventoryNavigation;namespace P=MM3D::NativeItemPresent;
    Memory m;auto owner=m.Alloc(0x300),sp=m.Alloc(24);m.words[owner+0x28]=m.Layout("MenuItemPresen");
    P::Apply(P::Options{});P::horizontal=true;
    for(unsigned i=0;i<5;++i)m.words[owner+0x5c+(15+i)*4]=m.Layout("ItemIconButton",29+47*i,180);
    for(unsigned c=0;c<5;++c){m.words[owner+0x18]=0x12340300|c;m.words[sp+20]=0x5bc8c8;assert(N::PresentMove(m,owner,sp,true,1));assert(m.words[owner+0x18]==(0x12340005u|(std::min(c,3u)<<8)));}
    for(unsigned r=0;r<4;++r){m.words[owner+0x18]=5|(r<<8);m.words[sp+20]=0x5bc898;assert(N::PresentMove(m,owner,sp,true,~0u));assert(m.words[owner+0x18]==(0x300|r));
        m.words[owner+0x18]=5|(r<<8);m.words[sp+20]=0x5bc92c;assert(N::PresentMove(m,owner,sp,false,1));assert(m.words[owner+0x18]==(5|(std::min(r+1,3u)<<8)));}
    P::horizontal=false;assert(!N::PresentMove(m,owner,sp,false,1));P::Apply(P::Options{});
    MM3D::GearMenu::Options gear;gear.poses[MM3D::GearMenu::Panel]={0,0,1};gear.poses[MM3D::GearMenu::Right]={-260,220,1};MM3D::GearMenu::Apply(gear);
    m.words[owner+0x14]=m.Layout("MenuCollect");
    for(unsigned i=4;i<=20;++i){m.words[owner+0x34+i*12]=std::bit_cast<U32>(29.f+47*((i-4)%7));m.words[owner+0x38+i*12]=std::bit_cast<U32>(i>=14?180.f:60.f);m.words[0x620364+i*4]=0xffffffff;}
    // Native horizontal links for the top line, ending at the former sidebar.
    for (auto [slot,links]:std::array<std::pair<unsigned,U32>,4>{{
        {4,0x0bff0cff},{11,0x08040aff},{8,0x090b14ff},{9,0x000814ff}}})
        m.words[0x620364+slot*4]=links;
    for (bool above:{false,true}) {
        gear.poses[MM3D::GearMenu::Right].y=above?-20.f:220.f;
        MM3D::GearMenu::Apply(gear);
        for(unsigned slot=0;slot<4;++slot){
            m.words[owner+0x194]=slot<<8;
            assert(N::GearMove(m,owner,0x10)==(slot+1)%4);
            assert(N::GearMove(m,owner,0x20)==(slot+3)%4);
            const auto up=N::GearMove(m,owner,0x40),down=N::GearMove(m,owner,0x80);
            assert(up && *up>=14 && *up<=20 && down && *down>=4 && *down<14);
            m.words[owner+0x194]=*up<<8;assert(N::GearMove(m,owner,0x80)==slot);
            m.words[owner+0x194]=*down<<8;assert(N::GearMove(m,owner,0x40000000)==slot);
        }
        m.words[owner+0x194]=4<<8;
        assert(N::GearMove(m,owner,0x20)==9 && !N::GearMove(m,owner,0x10));
        m.words[owner+0x194]=9<<8;
        assert(N::GearMove(m,owner,0x10000000)==4);
    }
    MM3D::GearMenu::horizontal=false;assert(!N::GearMove(m,owner,0x40));MM3D::GearMenu::Apply(MM3D::GearMenu::Options{});
}
void InventoryTransitionChecks() {
    Memory m;Hook h;
    enabled=true;bar_enabled=true;shared_slide=true;buttons_enabled=false;background_enabled=true;
    x=10;y=20;scale=.5f;bar_x=10;bar_y=20;bar_scale=.5f;bar_spacing=64;
    background_pose.x=30;background_pose.y=10;background_pose.scale=1.2f;
    auto page=m.Alloc(0x200),panel=m.Layout("MenuItem"),all=m.Widget("all");
    m.Children(panel+8,{all});m.words[page+0xc0]=panel;
    std::vector<U32> branches;
    for(auto name:{"set_frame3_g","set_frame2_g","set_frame1_g","set_frame0_g","item_set_pos_g","btn_item_omen_g","btn_return_l","item_panel_g","right_item_set_l"})
        branches.push_back(m.Widget(name));
    m.Children(all,branches);
    auto strip=m.Widget("panel_base_r0",256,0),label=m.Widget("disp_x_pane",267,67);
    m.Children(branches[8],{strip,label});
    auto widgets=m.Alloc(36);m.words[panel+0x154]=widgets;m.words[panel+0x158]=9;
    for(unsigned i=0;i<9;++i)m.words[widgets+i*4]=branches[i];
    auto player=m.Alloc(0x18),anim=m.Alloc(0x18),players=m.Alloc(4);
    m.words[panel+0x14c]=players;m.words[panel+0x150]=1;m.words[players]=player;
    m.words[player+4]=m.String("leftPaneTransition");m.words[player+0xc]=anim;
    auto in=m.String("in_menu_item_anim"),out=m.String("out_menu_item_anim");
    std::vector<U32> entries{panel},grid,slots;
    for(unsigned i=0;i<20;++i) {auto icon=m.Layout("ItemIconButton",32,28);grid.push_back(icon);entries.push_back(icon);m.words[page+0xd0+4*i]=icon;}
    for(unsigned i=0;i<4;++i) {auto icon=m.Layout("ItemIconButton",Hook::Anchors[i][0],Hook::Anchors[i][1]);slots.push_back(icon);entries.push_back(icon);m.words[page+0x2c+4*i]=icon;}
    auto bg=m.Layout("CommonBottomBg");m.words[page+4]=bg;
    auto manager=m.Alloc(0x30),bottom=m.Alloc(0x848),top=m.Alloc(0x848),bottom_bg=m.Alloc(0x848),top_bg=m.Alloc(0x848);
    m.words[manager+28]=bottom;m.words[manager+20]=top;m.words[manager+24]=bottom_bg;m.words[manager+8]=top_bg;
    m.Queue(bottom,entries);m.Queue(bottom_bg,{bg});
    const auto base=m.words;
    const auto put=[&](U32 at,float v){m.words[at]=std::bit_cast<U32>(v);};
    const auto get=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
    const auto near=[](float a,float b){assert(std::abs(a-b)<.002f);};
    for(bool opening:{true,false})for(float frame:{0.f,.5f,1.f,2.f,3.f,4.f,5.5f,6.f}) {
        m.words=base;m.words[anim+8]=opening?in:out;put(player+0x10,frame);
        float p=std::min(frame/4,1.f),q=std::min(frame/3,1.f);
        float left=-320*(opening?1-p:p),right=80*(opening?1-q:q);
        put(branches[4]+0xec,left);put(branches[7]+0xec,left);put(branches[8]+0xec,right);
        put(strip+0xec,256+right);put(label+0xec,267+right);
        for(auto icon:grid)put(icon+8+0xec,32+left);
        for(unsigned i=0;i<4;++i)put(slots[i]+8+0xec,Hook::Anchors[i][0]+right);
        auto native=m.words;h.Capture(m,page);h.Pass(m,manager,4);
        assert(h.slide_active&&h.routed_background==bg);
        assert(h.closing_prompt_opacity==(opening?std::nullopt:std::optional{1.f-p}));
        const float t=opening?1-p:p,slide=-574*t;
        near(h.slide_x,slide);
        const float up=-116*t;near(h.bar_slide_y,up);
        assert(m.words[top_bg+0x844]==2);
        h.Pass(m,manager,5);assert(status==2);
        const auto routed=m.words;
        h.Pass(m,manager,0);h.Begin(m,bg);near(get(bg+8+0xec),30+slide);h.End(m);assert(m.words==routed);
        h.Pass(m,manager,3);h.Begin(m,panel);
        near(get(branches[7]+0xec),10+slide);
        // Backing and upright icons cancel native sideways motion and leave upward.
        near(get(strip+0xec),10);near(get(strip+0xfc),52+up);
        near(get(label+0xec),45);near(get(label+0xfc),22+up);
        h.End(m);assert(m.words==routed);
        for(unsigned i=0;i<4;++i) {
            h.Begin(m,slots[i]);near(get(slots[i]+8+0xec),26+32*i);near(get(slots[i]+8+0xfc),36+up);
            h.End(m);assert(m.words==routed);
        }
        h.Begin(m,grid[0]);near(get(grid[0]+8+0xec),26+slide);h.End(m);assert(m.words==routed);
        // Disable restores the previous native trajectories, including strip rotation.
        m.words=native;shared_slide=false;h.Capture(m,page);h.Pass(m,manager,4);h.Pass(m,manager,5);
        assert(!h.slide_active);h.Pass(m,manager,3);h.Begin(m,panel);
        near(get(branches[7]+0xec),10+.5f*left);near(get(strip+0xfc),52-.5f*right);h.End(m);
        shared_slide=true;
    }
    // Opening Items directly from gameplay brings the grid into view early.
    // Its brown backing must keep the same horizontal inset on every frame.
    m.words=base;
    const U32 group=branches[7];
    const U32 face0=m.Widget("item_panel_pane00"),face1=m.Widget("item_panel_pane01");
    m.Children(group,{face0,face1});
    for(auto face:{face0,face1}) {
        const U32 geometry=m.Alloc(0x7c);m.words[face+0x28]=geometry;m.words[geometry+4]=6;
        put(geometry+0x20,160);put(geometry+0x24,160);put(face+0x134,1);
    }
    const auto opening_fixture=m.words;
    h.gameplay_items_open=page;
    for(float frame:{0.f,.5f,1.f,2.f,3.f,4.f}) {
        m.words=opening_fixture;m.words[anim+8]=in;put(player+0x10,frame);
        const float native_x=-320.f*(1-frame/4.f);
        put(group+0xec,native_x);put(face0+0xec,native_x);put(face1+0xec,160+native_x);
        h.Capture(m,page);h.Pass(m,manager,4);h.Pass(m,manager,5);
        h.Pass(m,manager,0);h.Begin(m,bg);
        const float backing_shift=get(bg+8+0xec)-30.f;h.End(m);
        h.Pass(m,manager,3);h.Begin(m,panel);
        near(get(group+0xec)-10.f,backing_shift);h.End(m);
        const float margin=MM3D::Widescreen::Active()?(240.f*MM3D::Widescreen::Aspect-400.f)*.5f:0.f;
        near(backing_shift,std::min(0.f,574.f*frame/4.f-170.f-margin));
    }
    h.gameplay_items_open=0;
    // Header and equipped row share displacement, using the header's native phase.
    m.words=base;m.words[anim+8]=out;put(player+0x10,2);
    auto header=m.Layout("SubMenuTitle"),header_base=m.Widget("menu_title_base",0,0);
    m.Children(header+8,{header_base});
    auto header_widgets=m.Alloc(4);m.words[header_widgets]=header_base;
    m.words[header+0x154]=header_widgets;m.words[header+0x158]=1;
    m.Queue(top_bg,{header});put(header_base+0xfc,-20);
    h.Capture(m,page);h.Pass(m,manager,4);
    assert(h.transition_header==header);near(h.bar_slide_y,-58);
    auto header_before=m.words;h.Pass(m,manager,0);h.Begin(m,header);
    near(get(header_base+0xfc),-58);h.End(m);assert(m.words==header_before);
    // Shadow-only backdrop draws precede both brown tiles and restore the live strip.
    m.words=base;m.words[anim+8]=in;put(player+0x10,4);
    auto shadow_layout=m.Layout("ItemIconSet2"),shadow_all=m.Widget("all");
    auto shadow=m.Widget("shadow_pane01"),other=m.Widget("panel_base_r0");
    m.Children(shadow_layout+8,{shadow_all});m.Children(shadow_all,{other,shadow});
    m.words[branches[8]+0x20]=shadow_layout;
    for(U32 offset:{0x128u,0x12cu,0x130u,0x134u})put(shadow+offset,.8f);
    shadow_width=1.5f;shadow_opacity=.5f;
    const auto shadow_native=m.words;
    h.Capture(m,page);h.Pass(m,manager,4);
    assert(h.shadow_layout==shadow_layout&&m.words[top_bg+0x844]==4);
    assert(m.words[top_bg+4+15*0x80]==shadow_layout);
    assert(m.words[top_bg+4+15*0x80+8]==bg);
    auto shadow_before=m.words;h.Pass(m,manager,0);
    for(unsigned layer=0;layer<2;++layer) {
        h.Begin(m,shadow_layout);
        assert(!(m.words[other+0xd4]&1));assert(m.words[shadow+0xd4]&1);
        near(get(shadow+0xec)+256*get(shadow+0xe0),30+320*1.2f);
        near(get(shadow+0xec)+240*get(shadow+0xe0),30+320*1.2f+16*1.8f);
        near(get(shadow+0xfc),10-layer*240*1.2f);
        near(get(shadow+0x134),.4f);
        h.End(m);assert(m.words==shadow_before);
    }
    h.Pass(m,manager,5);h.Pass(m,manager,3);
    const auto strip_frame=m.words;
    h.Begin(m,panel);
    assert(!(m.words.at(shadow+0xd4)&1) && (m.words.at(other+0xd4)&1));
    h.End(m);assert(m.words==strip_frame);
    // Masks use the same two brown tiles and live strip shadow, with 24 icons.
    m.words=shadow_native;
    m.words[m.words[panel+4]+0x18]=m.String("MenuMask");
    m.words[anim+8]=m.String("in_menu_mask_anim");
    for(unsigned i=20;i<24;++i)m.words[page+0xd0+4*i]=m.Layout("ItemIconButton",32,28);
    h.Capture(m,page);h.Pass(m,manager,4);
    assert(h.inventory_page&&h.slide_active&&h.shadow_layout==shadow_layout);
    assert(m.words[top_bg+0x844]==4&&h.routed_background==bg);
    auto masks_routed=m.words;h.Pass(m,manager,0);
    for(unsigned layer=0;layer<2;++layer) {
        h.Begin(m,bg);near(get(bg+8+0xfc),10-layer*240*1.2f);
        h.End(m);assert(m.words==masks_routed);
    }
    shadow_opacity=0;m.words=base;h.Capture(m,page);h.Pass(m,manager,4);
    assert(!h.shadow_layout&&m.words[top_bg+0x844]==2);
    shadow_width=shadow_opacity=1.f;
    // Guard unsupported animation data and pages; no guest writes during sampling.
    m.words=base;m.words[anim+8]=out;put(player+0x10,2);h.Capture(m,page);
    auto before=m.words;h.ReadTransition(m);assert(h.slide_active&&m.words==before);
    m.words[anim+8]=m.String("unknown");h.ReadTransition(m);assert(!h.slide_active);
    m.words[anim+8]=out;put(player+0x10,std::numeric_limits<float>::quiet_NaN());h.ReadTransition(m);assert(!h.slide_active);
    put(player+0x10,4);bar_enabled=false;h.ReadTransition(m);assert(!h.slide_active);bar_enabled=true;
    h.gear=true;h.ReadTransition(m);assert(!h.slide_active);h.gear=false;
    auto resource=m.words[panel+4];m.words[resource+0x18]=m.String("MenuMask");h.ReadTransition(m);assert(!h.slide_active);
    for(bool opening:{true,false}) {
        m.words[anim+8]=m.String(opening?"in_menu_mask_anim":"out_menu_mask_anim");
        masks_x=320;masks_scale=1.5f;
        for(float f:{0.f,2.f,4.f,6.f}) {
            put(player+0x10,f);auto native=m.words;h.ReadTransition(m);
            assert(h.slide_active&&m.words==native);
            if((opening&&f==0)||(!opening&&f>=4))assert(10+320+320*.5f*1.5f+h.slide_x<=-64);
        }
    }
    masks_x=0;masks_scale=1;
    m.words[resource+0x18]=m.String("MenuItem");m.words[anim+8]=out;
    // Largest GUI poses still completely clear the screen by movement frame4.
    x=320;scale=1.5f;bar_x=320;bar_scale=1.5f;bar_spacing=120;
    background_pose.x=400;background_pose.scale=2;
    h.ReadTransition(m);assert(h.slide_active);
    assert(1200+h.slide_x<=-64&&20+64*1.5f+h.bar_slide_y<=-64);
    x=0;y=32;scale=.8f;bar_x=0;bar_y=20;bar_scale=.65f;bar_spacing=64;
    background_pose.x=0;background_pose.y=0;background_pose.scale=1;buttons_enabled=true;
}
void GearTransitionChecks() {
    Memory m;Hook h;h.gear=true;h.panel=m.Layout("MenuCollect");h.gear_horizontal=true;
    MM3D::GearMenu::Options options;MM3D::GearMenu::Apply(options);
    // This draw snapshot holds only the four 2D groups; model/description
    // poses are handled separately and must not be copied past its end.
    for(unsigned i=0;i<h.gear_frame.size();++i)h.gear_frame.at(i)=options.poses.at(i);
    auto left=m.Widget("left_base_g"),right=m.Widget("right_base_g"),widgets=m.Alloc(8);
    m.words[widgets]=left;m.words[widgets+4]=right;m.words[h.panel+0x154]=widgets;m.words[h.panel+0x158]=2;
    auto player=m.Alloc(0x18),anim=m.Alloc(0x18),players=m.Alloc(4);
    m.words[players]=player;m.words[h.panel+0x14c]=players;m.words[h.panel+0x150]=1;m.words[player+0xc]=anim;
    for(auto name:{"in_menu_collect_anim","out_menu_collect_anim"}) {
        m.words[anim+8]=m.String(name);
        for(float t:{0.f,.25f,.5f,.75f,1.f}) {
            m.words[left+0xec]=std::bit_cast<U32>(-264*t);m.words[right+0xec]=std::bit_cast<U32>(64*t);
            auto before=m.words;h.ReadGearTransition(m);assert(h.gear_slide_active&&m.words==before);
            assert(h.closing_prompt_opacity==(std::string_view(name)=="out_menu_collect_anim"?std::optional{1.f-t}:std::nullopt));
            const auto grid=h.GearTransform(MM3D::GearMenu::Panel),strip=h.GearTransform(MM3D::GearMenu::Right);
            for(unsigned slot:{0u,3u,4u,20u}) {
                h.gear_cursor_slot=slot;
                h.gear_cursor_part=slot<4?MM3D::GearMenu::Right:MM3D::GearMenu::Panel;
                const auto pose=h.GearTransform(h.gear_cursor_part,slot);
                const float native_shift=slot<4?64*t:-264*t;
                const U32 cursor=m.Layout("CursorItemCollect",290,29);
                h.cursors[0]=cursor;
                std::vector<Hook::Write> edits;
                assert(h.Prepare(m,cursor,3,edits));
                for(auto w:edits)m.Write(w.address,w.after);
                assert(std::abs(std::bit_cast<float>(m.words[cursor+8+0xec])-
                    (pose.tx+pose.xx*(290+native_shift)+pose.xy*29))<.001f);
            }
            assert(std::abs(grid.tx+grid.xx*(-264*t)-(options.poses[0].x+h.gear_slide_x))<.001f);
            assert(std::abs(strip.tx-(260+options.poses[1].x+h.gear_slide_x))<.001f);
            assert(std::abs(strip.ty+strip.yx*(262+64*t)-(options.poses[1].y+56*options.poses[1].scale))<.001f);
            if(t==1)assert(336+h.gear_slide_x<=-32);
        }
    }
    m.words[anim+8]=m.String("blink_picture_anim");h.ReadGearTransition(m);assert(!h.gear_slide_active&&h.gear_slide_x==0);
    {
        // Reproduce the captured extents: Gear's right edge is 158.63px,
        // while Masks travels 266.9px over eight 60 Hz submissions.
        const std::array<float,8> saved{x.load(),scale.load(),masks_x.load(),masks_scale.load(),
            background_pose.x.load(),background_pose.y.load(),background_pose.scale.load(),shadow_width.load()};
        const bool saved_background=background_enabled.load();
        x=-21.1f;scale=.7f;masks_x=0;masks_scale=1;
        background_enabled=true;background_pose.x=-42.97f;background_pose.y=75.5f;background_pose.scale=.6f;shadow_width=1;
        auto compact=options;compact.poses[MM3D::GearMenu::Panel]={0,32,.5f};
        compact.poses[MM3D::GearMenu::Right]={400,32,.5f};MM3D::GearMenu::Apply(compact);
        const auto reference=HorizontalSlideDistance(true);assert(reference&&std::abs(*reference-266.9f)<.001f);
        namespace I=MM3D::InventoryInterpolation;
        I::History history;I::Values u{};I::Tev tev{};
        u[0]={1,0,-1.f/120,0};u[1]={1,0,0,-1.f/200};
        u[10]={0,3,94,1};u[11]={158.63f,0,0,-100};u[12]={75.5f,0,40,0};u[13]={0,1,0,0};
        u[94]={0,.25f,0,.125f};u[95]={0,.5f,.0625f,0};
        for(unsigned i=0;i<6;++i)tev[i]={i==0?0x0ee00ee0u:i==1?0x0e3f0e3fu:0x0eef0eefu,
            0,i<2?0x10001u:0u,0xffffffffu,0};
        m.words[anim+8]=m.String("in_menu_collect_anim");
        float previous=0;
        for(unsigned step=0;step<4;++step) {
            const float remaining=.75f-.25f*step;
            m.words[left+0xec]=std::bit_cast<U32>(-264*remaining);
            m.words[right+0xec]=std::bit_cast<U32>(64*remaining);
            const auto native=m.words;h.ReadGearTransition(m);
            assert(h.gear_slide_active&&native==m.words);
            u[11][0]=158.63f+h.gear_slide_x;
            const auto midpoint=history.Apply(100+step,{100,200,1,42},u,6,tev);
            if(!step)assert(!midpoint&&u[11][0]<0); // Missing history is entirely offscreen.
            else {
                assert(midpoint);
                // Every displayed step, including entry across X=0, matches
                // Masks' native 60 Hz displacement; no invented prior pose.
                assert(std::abs(midpoint->values[11][0]-previous-*reference/8)<.001f);
                assert(std::abs(u[11][0]-midpoint->values[11][0]-*reference/8)<.001f);
            }
            previous=u[11][0];
        }
        assert(std::abs(previous-158.63f)<.001f); // Same settled position and final guest frame.
        m.words[anim+8]=m.String("out_menu_collect_anim");
        for(unsigned step=0;step<=3;++step) {
            const float remaining=float(step)/3;
            m.words[left+0xec]=std::bit_cast<U32>(-264*remaining);
            m.words[right+0xec]=std::bit_cast<U32>(64*remaining);h.ReadGearTransition(m);
            const float current=158.63f+h.gear_slide_x;
            if(step)assert(std::abs(previous-current-*reference/4)<.001f);
            previous=current;
        }
        assert(previous<0);
        masks_scale=std::numeric_limits<float>::quiet_NaN();h.ReadGearTransition(m);
        assert(!h.gear_slide_active&&h.gear_slide_x==0);
        x=saved[0];scale=saved[1];masks_x=saved[2];masks_scale=saved[3];
        background_pose.x=saved[4];background_pose.y=saved[5];background_pose.scale=saved[6];shadow_width=saved[7];
        background_enabled=saved_background;MM3D::GearMenu::Apply(options);
    }
}
void FileSelectPresentationChecks() {
    namespace F=MM3D::NativeFileSelect;Memory m;F::Hook h;
    h.panel=m.Layout("FileSelect");h.frame[F::Summary]={20,30,.8f};h.frame[F::Files]={100,40,.6f};h.frame[F::Actions]={250,30,.5f};
    auto widgets=m.Alloc(16);m.words[h.panel+0x154]=widgets;m.words[h.panel+0x158]=4;
    for(unsigned i=0;i<4;++i) {
        const char* names[]={"plate_x_n","plate_y_n","plate_z_n","start_g"};
        m.words[widgets+i*4]=m.Widget(names[i],i==3?320:14,0);
    }
    h.ReadPresentation(m);assert(h.presentation&&h.detail_progress==0);
    assert(h.Mapping(F::Summary).tx+400*.8f<=-32);
    assert(h.Mapping(F::Files).tx==100);
    auto player=m.Alloc(0x18),anim=m.Alloc(0x18),players=m.Alloc(4);
    m.words[players]=player;m.words[h.panel+0x14c]=players;m.words[h.panel+0x150]=1;m.words[player+0xc]=anim;
    m.words[anim+8]=m.String("in_menu_fileselect_ani");m.words[player+0x10]=std::bit_cast<U32>(3.f);
    // Native arrival can put stones outside the selection-only bounds or at
    // positions also used by a selected file. Neither should reveal the summary.
    for(float x:{334.f,174.f,14.f,-146.f,-306.f}) {
        for(unsigned i=0;i<3;++i)m.words[m.words[widgets+4*i]+0xec]=std::bit_cast<U32>(x);
        auto before=m.words;h.ReadPresentation(m);assert(m.words==before);
        assert(h.Mapping(F::Summary).tx+400*.8f<=-32);
        assert(h.Mapping(F::Files).tx==100);
    }
    // The first submitted entrance frame can already be at time 1. Preserve
    // the native stagger/endpoints while seeding all three plates offscreen.
    for(unsigned i=0;i<3;++i)m.words[m.words[widgets+4*i]+0xec]=std::bit_cast<U32>(334.f);
    F::entrance_ease=2;
    m.words[player+0x10]=std::bit_cast<U32>(1.f);h.ReadPresentation(m);
    assert(h.entrance_active&&h.entrance_pending&&h.presentation);
    for(float dx:h.stone_slide)assert(h.frame[F::Files].x+14*h.frame[F::Files].scale+dx>413.34f);
    const auto first=h.stone_slide;
    const auto group=m.Widget("null_plate_g");std::vector<U32> roots,plates;
    for(unsigned i=0;i<3;++i) {
        const auto root=m.words[widgets+4*i],plate=m.Layout("FilePlate",334,46+52*i);
        m.words[root+0x20]=plate;roots.push_back(root);plates.push_back(plate);
    }
    m.Children(group,roots);
    const auto native=m.words;std::vector<Hook::Write> writes;std::vector<U32> seen;
    assert(h.Stones(m,group,writes,seen));
    for(auto w:writes)m.Write(w.address,w.after);
    for(auto plate:plates)assert(std::bit_cast<float>(m.words[plate+8+0xec])>413.34f);
    for(auto it=writes.rbegin();it!=writes.rend();++it)m.Write(it->address,it->before);
    assert(m.words==native);
    const auto cursors=m.Widget("cursor_g");std::vector<U32> cursor_nodes;
    for(const char* name:{"cursor_option_g","cursor_copy_del_g","cursor_start_g","cursor_plate_g"})
        cursor_nodes.push_back(m.Widget(name));
    m.Children(cursors,cursor_nodes);writes.clear();seen.clear();
    assert(h.Cursors(m,cursors,writes,seen));
    const U32 cursor_flags=cursor_nodes[3]+0xd4;
    assert(std::any_of(writes.begin(),writes.end(),[&](const auto& w){
        return w.address==cursor_flags && !(w.after&1u);
    }));
    h.ReadPresentation(m);assert(h.stone_slide==first); // Repeated draw doesn't advance time.
    MM3D::FileSelectInterpolation::Publish({100,4,h.panel,{0,0,0},true,first});
    m.words[player+0x10]=std::bit_cast<U32>(2.f);h.ReadPresentation(m);
    assert(h.stone_slide[0]<first[0]&&h.stone_slide[1]==first[1]&&h.stone_slide[2]==first[2]);
    MM3D::FileSelectInterpolation::Publish({101,4,h.panel,{0,0,0},true,h.stone_slide});
    const auto motion=MM3D::FileSelectInterpolation::Motion(101,4,h.panel);
    const float dx=h.stone_slide[0]-first[0];
    assert(std::find(motion.begin(),motion.end(),dx)!=motion.end());
    float previous=h.stone_slide[0],previous_step=first[0]-previous;
    for(float f:{3.f,4.f,5.f,6.f}) {
        m.words[player+0x10]=std::bit_cast<U32>(f);h.ReadPresentation(m);
        const float step=previous-h.stone_slide[0];
        assert(step>=0&&step<previous_step);previous=h.stone_slide[0];previous_step=step;
    }
    assert(h.stone_slide[0]==0&&h.stone_slide[1]>0&&h.stone_slide[2]>0&&h.entrance_pending);
    m.words[player+0x10]=std::bit_cast<U32>(8.f);h.ReadPresentation(m);
    assert(h.stone_slide[0]==0&&h.stone_slide[1]==0&&h.stone_slide[2]>0&&h.entrance_pending);
    m.words[player+0x10]=std::bit_cast<U32>(10.f);h.ReadPresentation(m);
    assert((h.stone_slide==std::array<float,3>{}&&!h.entrance_pending));
    writes.clear();seen.clear();assert(h.Cursors(m,cursors,writes,seen));
    assert(std::none_of(writes.begin(),writes.end(),[&](const auto& w){
        return w.address==cursor_flags && !(w.after&1u);
    }));
    for(float ease:{1.f,3.f}) {
        F::entrance_ease=ease;m.words[player+0x10]=std::bit_cast<U32>(1.f);h.ReadPresentation(m);
        m.words[player+0x10]=std::bit_cast<U32>(3.5f);h.ReadPresentation(m);
        const float expected=first[0]*std::pow(.5f,ease);
        assert(std::abs(h.stone_slide[0]-expected)<.001f);
    }
    F::entrance_ease=2;
    // Gate both digital navigation/selection and analog navigation, and never
    // keep input blocked after completion, a missing layout, or stale state.
    namespace Input=MM3D::FileSelectInput;
    U32 buttons=0xffffffff;short ax=100,ay=-100;
    Input::Observe(true,1000);Input::Filter(buttons,ax,ay,1100);
    assert(!buttons&&!ax&&!ay&&Input::Blocked(1100));
    Input::Observe(false,1101);buttons=17;ax=50;ay=25;Input::Filter(buttons,ax,ay,1102);
    assert(buttons==17&&ax==50&&ay==25&&!Input::Blocked(1102));
    Input::Observe(true,1200);assert(!Input::Blocked(1450));Input::Observe(false);
    for(unsigned i=0;i<3;++i)m.words[m.words[widgets+4*i]+0xec]=std::bit_cast<U32>(14.f);
    for(unsigned slot=0;slot<3;++slot)for(bool entering:{true,false}) {
        m.words[anim+8]=m.String((std::string(entering?"in_f":"out_f")+std::to_string(slot+1)+"_to_start").c_str());
        float previous=entering?0:1;
        for(float f:{0.f,1.5f,3.f,4.5f,6.f}) {
            m.words[player+0x10]=std::bit_cast<U32>(f*(entering&&slot==0?7.f/6.f:1.f));auto before=m.words;h.ReadPresentation(m);assert(m.words==before);
            assert(entering?h.detail_progress>=previous:h.detail_progress<=previous);previous=h.detail_progress;
            if(f==3)assert(h.detail_progress==(entering?.875f:.125f));
        }
        if(entering) {
            assert(h.Mapping(F::Summary).tx==20&&h.actions_slide==0);
            assert(h.Mapping(F::Files).tx+320*.6f<=-32);
        } else assert(h.Mapping(F::Files).tx==100&&h.detail_progress==0);
    }
}
void SharedHeaderChecks() {
    namespace Header = MM3D::SubmenuHeader;
    Memory m;
    Hook hook;
    const U32 layout=m.Layout("SubMenuTitle"), all=m.Widget("all",0,-8);
    const U32 plate=m.Widget("menu_title_base",0,-8), shadow=m.Widget("ber_shadow",0,-8);
    const U32 title=m.Widget("title_text",-12,-8), clock=m.Widget("time_g",55,-8);
    const U32 timeBacking=m.Widget("bb00",55,-8), digit=m.Widget("one_hour",55,-8);
    m.Children(layout+8,{all}); m.Children(all,{plate,shadow,title,clock}); m.Children(clock,{timeBacking,digit});
    const U32 bg=m.Alloc(0x7c), edge=m.Alloc(0x7c);
    m.words[plate+0x28]=bg; m.words[shadow+0x28]=edge;
    auto put=[&](U32 at,float v){m.words[at]=std::bit_cast<U32>(v);};
    auto get=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
    put(bg+0x20,480); put(bg+0x24,32); put(edge+0x18,32); put(plate+0x134,1);
    // A previously installed title/clock can already be scaled and repositioned.
    auto base=Header::Options{}, target=base;
    base.title_scale=.75f; base.title_x=-13.5f; base.title_y=-1;
    base.time_scale=.875f; base.time_x=5; base.time_y=-1.75f;
    put(title+0xe0,.75f); put(title+0xf4,.75f);
    for(U32 n:{clock,timeBacking,digit}) {put(n+0xe0,.875f);put(n+0xf4,.875f);}
    target.width=440; target.height=20; target.y=5;
    target.title_scale=1.25f; target.title_x=3; target.title_y=-2;
    target.time_scale=.75f; target.time_x=8; target.time_y=-1;
    const auto original=m.words;
    Header::Configure(base,target);
    assert(Header::PlateBottom(m,layout)==17.f);
    for (unsigned frame=0;frame<2;++frame) {
        hook.Begin(m,layout); Header::Draw(m,hook,layout);
        assert(get(bg+0x20)==440 && get(bg+0x14)==-20 && get(bg+0x24)==20);
        assert(get(edge+0x18)==20 && get(edge+0x20)==460 && get(plate+0xfc)==-3);
        assert(std::abs(get(title+0xec)-1.5f)<.001f && std::abs(get(title+0xfc)+6.f)<.001f);
        for(U32 n:{clock,timeBacking,digit}) {
            assert(std::abs(get(n+0xec)-108.f)<.001f && std::abs(get(n+0xfc)+.5f)<.001f);
            assert(std::abs(get(n+0xe0)-.75f)<.001f);
        }
        hook.End(m); assert(m.words==original);
    }
    Header::Configure(base,base);
    hook.Begin(m,layout); Header::Draw(m,hook,layout);
    assert(m.words==original); hook.End(m);
}
void MaskFlightChecks() {
    Memory m;Hook h;h.panel=m.Layout("MenuMask");h.inventory_owner=m.Alloc(0x180);
    h.frame_x=17;h.frame_y=23;h.frame_scale=.6f;h.row_x=40;h.row_y=12;h.row_scale=.8f;h.row_spacing=55;
    h.bar_items={5,-8,1.25f};
    auto icon=m.Layout("ItemIcon");
    const auto put=[&](U32 at,float v){m.words[at]=std::bit_cast<U32>(v);};
    for(unsigned slot=0;slot<4;++slot)for(bool reverse:{false,true}) {
        U32 grid=5|(2<<8),bar=6|(slot<<8);m.words[h.inventory_owner+0x18]=reverse?(bar|(grid<<16)):(grid|(bar<<16));
        for(unsigned i=0;i<2;++i){bool equipped=(i==1)!=reverse;put(h.inventory_owner+0x84+i*12,equipped?292:260);put(h.inventory_owner+0x88+i*12,equipped?28+slot*55:130);}
        for(float t:{0.f,.5f,1.f}) {
            float sx=reverse?292:260,sy=reverse?28+slot*55:130,ex=reverse?260:292,ey=reverse?130:28+slot*55;
            float px=sx+(ex-sx)*t,py=sy+(ey-sy)*t;put(icon+0x44,px);put(icon+0x48,py);put(icon+8+0xec,px);put(icon+8+0xfc,py);
            auto original=m.words;std::vector<Hook::Write> writes;assert(h.Flight(m,icon,writes));for(auto w:writes)m.Write(w.address,w.after);
            float q=reverse?1-t:t;
            float gx=17+.6f*260,gy=23+.6f*130,bx=40+.8f*(32+slot*55+5),by=12+.8f*(32-8);
            assert(std::abs(std::bit_cast<float>(m.words[icon+8+0xe0])-(.6f+q*(1.f-.6f)))<.001f);
            assert(std::abs(std::bit_cast<float>(m.words[icon+8+0xec])-(gx+(bx-gx)*q))<.001f);
            assert(std::abs(std::bit_cast<float>(m.words[icon+8+0xfc])-(gy+(by-gy)*q))<.001f);
            for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);assert(m.words==original);
        }
    }
}
void MinigameHudChecks() {
    namespace H=MM3D::MinigameHud;
    Memory m;H::Hook h;
    auto hud=m.Layout("Hud"),all=m.Widget("all"),group=m.Widget("minigame_g",340,55);
    auto log=m.Widget("log_pane",345,60),hoop=m.Widget("float",345,60),num=m.Widget("num_a",360,60);
    auto timer=m.Widget("game_timer_g",200,220),button=m.Widget("a_action_button",350,30);
    m.Children(hud+8,{all});m.Children(all,{group,timer,button});m.Children(group,{log,hoop,num});
    // Digits use embedded number layouts in the installed HUD.
    auto number=m.Layout("Number"),glyph=m.Widget("glyph",360,60);
    m.Children(number+8,{glyph});m.words[num+0x20]=number;
    auto before=m.words;H::Apply({-30,20,.5f});h.Begin(m,hud);
    auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
    assert(f(group+0xec)==310&&f(group+0xfc)==75);
    assert(f(log+0xec)==312.5f&&f(hoop+0xec)==312.5f&&f(num+0xec)==320);
    assert(f(glyph+0xec)==320&&f(glyph+0xe0)==.5f);
    assert(f(log+0xe0)==.5f&&f(log+0xfc)==77.5f);
    assert(m.words[timer+0xec]==before[timer+0xec]&&m.words[button+0xe0]==before[button+0xe0]);
    auto transformed=m.words;h.Begin(m,hud);assert(m.words==transformed);h.End(m);assert(m.words==transformed);
    h.End(m);assert(m.words==before);
    H::Apply({0,0,0});h.Begin(m,hud);assert(m.words==before);h.End(m);
    H::Apply({});h.Begin(m,hud);h.End(m);assert(m.words==before);
}
void MagicBorderChecks() {
    namespace B=MM3D::MagicBorder;Memory m;B::Hook h;
    B::Options options;options.thickness=2;options.color={1,.5f,.25f};B::Apply(options);
    auto hud=m.Layout("Hud2"),all=m.Widget("all"),group=m.Widget("magic_gauge_g");
    m.Children(hud+8,{all});m.Children(all,{group});
    std::vector<U32> panes;
    for(auto name:{"gauge_base00","gauge_base01_pane","gauge_base02_pane"}) {
        auto node=m.Widget(name,10,20),geo=m.Alloc(0x7c);panes.push_back(node);
        m.words[node+0x28]=geo;m.words[geo+4]=6;m.words[geo+0xc]=0x10101;
        m.words[geo+0x20]=std::bit_cast<U32>(panes.size()==2?80.f:2.f);
        m.words[geo+0x24]=std::bit_cast<U32>(9.f);
        m.words[geo+0x34]=std::bit_cast<U32>(9.f/256);
        m.words[node+0xf4]=std::bit_cast<U32>(2.f);
        m.words[node+0x134]=std::bit_cast<U32>(.6f);
    }
    {
        Memory hud_copy=m;
        const U32 resource=hud_copy.words[hud+4],tracks=hud_copy.Alloc(3*0x18);
        hud_copy.Write(resource+0x10,3u<<16);hud_copy.Write(resource+0x14,tracks);
        for(unsigned i=0;i<3;++i){
            const U32 anim=tracks+i*0x18;
            hud_copy.Write(anim+4,std::bit_cast<U32>(30.f));
            hud_copy.Write(anim+8,hud_copy.String(i?"magic_use_ani":"gauge_value"));
            hud_copy.Write(anim+0xc,i==1?15:30);hud_copy.Write(anim+0x14,3);
        }
        auto expected=hud_copy.words;expected[tracks+2*0x18+4]=std::bit_cast<U32>(100.f);
        B::Hook::SetPulseRate(hud_copy,hud);B::Hook::SetPulseRate(hud_copy,hud);
        assert(hud_copy.words==expected);
    }
    auto fill=m.Widget("gauge_pane");auto children=panes;children.push_back(fill);m.Children(group,children);
    for(auto node:{hud+8,all,group})m.words[node+0x134]=std::bit_cast<U32>(1.f);
    for(auto [at,value]:std::array<std::pair<U32,U32>,4>{{{0x6561ac,0x0e3f0eef},{0x6561b0,0x804f00c8},{0x6561b4,0},{0x6561b8,0x10000}}})m.words[at]=value;
    auto sp=(m.Alloc(0x6000)+0x6000)&~7u;auto before=m.words;
    assert(h.Root(m,hud,sp)==hud+8);h.End(m); // renderer unavailable
    MM3D::HudAppearance::renderer_active=true;
    auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
    for(bool border:{false,true})for(bool shadow:{false,true})for(float blur:{0.f,4.f}) {
        options.enabled=border;options.opacity=.5f;options.shadow_enabled=shadow;
        options.shadow_softness=blur;options.shadow_x=-4;options.shadow_y=7;B::Apply(options);
        const auto styled=h.Root(m,hud,sp);assert(styled!=hud+8);
        assert(m.words[styled+0x18]==unsigned(2+border+shadow));
        const U32 track=styled+0x400,ring=styled+0x200,shade=styled+0x600;
        assert(f(track+0x140+0x28)==MM3D::HudAppearance::TrackTag);
        // Full capacity spans X=10..90. Only rows 2..7 of the atlas
        // contribute green, here Y=24..34 at twice the native height.
        assert(f(track+0xec)==9.5f && f(track+0xfc)==23.5f);
        assert(f(track+0x160)==81 && f(track+0x164)==11);
        const float rim=border?options.thickness:0;
        if(border) {
            assert(f(ring+0x168)==MM3D::HudAppearance::RingTag && f(ring+0x134)==.3f);
            assert(f(ring+0xec)==9.5f-rim && f(ring+0x160)==81+2*rim);
        }
        if(shadow) {
            assert(f(shade+0x168)==MM3D::HudAppearance::ShadowTag);
            assert(f(shade+0x160)==81+2*(rim+blur));
            assert(f(shade+0xec)==9.5f-rim-blur-4 && f(shade+0xfc)==23.5f-rim-blur+7);
            assert(f(shade+0x134)==.6f*options.shadow_opacity);
        }
        // Hiding the old rim leaves the fill pane and other HUD elements intact.
        for(auto [at,value]:before)if(at<styled || at>=sp) {
            bool frame_alpha=false;for(auto pane:panes)frame_alpha|=at==pane+0x134;
            assert(m.words[at]==(frame_alpha?0:value));
        }
        assert(h.End(m)==sp && m.words==before);
    }
    options.enabled=options.shadow_enabled=true;B::Apply(options);
    for(float brightness:{1.f,160.f/255,64.f/255,160.f/255,1.f}) {
        for(unsigned c=0;c<3;++c)m.words[panes[1]+0x128+c*4]=std::bit_cast<U32>(brightness);
        const auto original=m.words;
        const auto styled=h.Root(m,hud,sp);assert(styled!=hud+8);
        for(unsigned c=0;c<3;++c)
            assert(f(styled+0x200+0x128+4*c)==options.color[c]*brightness);
        assert(f(styled+0x200+0x134)==.6f*options.opacity);
        assert(f(styled+0x400+0x134)==.6f*.7f&&f(styled+0x600+0x134)==.6f*options.shadow_opacity);
        assert(h.End(m)==sp&&m.words==original);
    }
    m.words=before;
    // At twice the HUD height, the transparent rows of both fill sprites
    // extend outside the track. Their visible rows must still clip correctly.
    Memory partial=m;
    const U32 green=partial.Alloc(0x7c);
    partial.words[fill+0x28]=green;
    for(auto [offset,value]:std::array<std::pair<U32,float>,4>{{{0xec,10},{0xfc,20},{0xf4,2},{0x134,1}}})
        partial.words[fill+offset]=std::bit_cast<U32>(value);
    partial.words[green+0x24]=std::bit_cast<U32>(8.f);
    partial.words[green+0x28]=std::bit_cast<U32>(472.f/512);
    partial.words[green+0x30]=std::bit_cast<U32>(8.f/512);
    partial.words[green+0x34]=std::bit_cast<U32>(8.f/256);
    const U32 yellow=partial.Widget("gauge_yellow_pane",10,20),yellow_geo=partial.Alloc(0x7c);
    partial.words[yellow+0x28]=yellow_geo;
    partial.words[yellow+0xf4]=partial.words[fill+0xf4];
    partial.words[yellow+0x134]=partial.words[fill+0x134];
    for(U32 off=0;off<0x7c;off+=4)partial.words[yellow_geo+off]=partial.words[green+off];
    partial.words[yellow_geo+0x28]=std::bit_cast<U32>(476.f/512);
    partial.words[yellow_geo+0x30]=0;
    children.push_back(yellow);partial.Children(group,children);
    options.enabled=true;options.roundness=1;B::Apply(options);
    for(float width:{1.f,40.f,80.f}) {
        for(auto g:{green,yellow_geo})partial.words[g+0x20]=std::bit_cast<U32>(width);
        const auto original=partial.words;
        const auto root=h.Root(partial,hud,sp);
        const auto read=[&](U32 addr){return std::bit_cast<float>(partial.words.at(addr));};
        assert(root!=hud+8 && read(root+0x560)==81 && read(root+0x564)==11);
        for(auto g:{green,yellow_geo}) {
            const float tag=g==green?-2.f:-5.f;
            assert(std::abs(read(g+0x28)-tag-.5f/81)<.00001f);
            assert(read(g+0x2c)==-3.5f/11 && read(g+0x34)==16.f/11);
            assert(read(g+0x20)==width && read(g+0x30)==width/81);
        }
        h.End(partial);assert(partial.words==original);
    }
    options.shadow_enabled=true;B::Apply(options);m.words=before;
    for(auto pane:panes)m.words[pane+0x134]=0;
    auto invisible=m.words;assert(h.Root(m,hud,sp)==hud+8);h.End(m);assert(m.words==invisible);
    m.words=before;
    m.words[group+0xd4]&=~1u;auto hidden=m.words;
    assert(h.Root(m,hud,sp)==hud+8);h.End(m);assert(m.words==hidden);
    m.words=before;m.words[0x6561ac]=0;
    assert(h.Root(m,hud,sp)==hud+8);h.End(m);
    MM3D::HudAppearance::renderer_active=false;
    B::Apply(B::Options{});
}
void SongEffectChecks() {
    namespace E=MM3D::SongEffect;Memory m;
    for(auto l:E::Loads){m.words[l.pc]=l.word;m.words[l.pc+4]=l.next;m.words[l.literal]=0xe59501fc;}
    assert(E::CodeMatches(m));
    for(unsigned i=0;i<E::Loads.size();++i){auto l=E::Loads[i];assert(E::Instruction(l.pc,l.word)==(0xef000000|(E::FirstSVC+i)));assert(E::Instruction(l.pc,l.word^1)==(l.word^1));}
    m.words[E::Loads[0].literal]=0;assert(!E::CodeMatches(m));
    assert(E::Scale(45,false,1)==0x3dcccccd);
    assert(std::abs(std::bit_cast<float>(E::Scale(45,true,1))-.1f*16/15)<.000001f);
    const float corrected=std::bit_cast<float>(E::Scale(65,true,1));
    assert(corrected>.16f&&corrected<.17f);
    assert(std::abs(std::bit_cast<float>(E::Scale(65,true,1.5f))-corrected*1.5f)<.000001f);
    assert(E::Scale(90,true,1)==0x3dcccccd);
    // The zoom UI supports70: coverage must not revert to native size above65.
    float previous=corrected;
    for(float fov:{66.f,67.f,68.f,69.f,70.f}) {
        const float scale=std::bit_cast<float>(E::Scale(fov,true,1));
        assert(scale>previous);previous=scale;
    }
    assert(E::Scale(70.01f,true,1)==0x3dcccccd);
    auto matrix=m.Alloc(48);for(unsigned i=0;i<12;++i)m.words[matrix+4*i]=std::bit_cast<U32>(float(i+1));
    auto before=m.words;assert(E::Expand(m,matrix,65,true,1));
    for(unsigned row=0;row<3;++row)for(unsigned col=0;col<4;++col) {
        auto at=matrix+16*row+4*col;
        if(col>=2)assert(m.words[at]==before[at]); // depth and camera distance unchanged
        else assert(std::abs(std::bit_cast<float>(m.words[at])-std::bit_cast<float>(before[at])*corrected/.1f)<.00001f);
    }
    m.words=before;assert(E::Expand(m,matrix,45,false,1)&&m.words==before);
    assert(E::Expand(m,matrix,70,true,1));
    for(unsigned row=0;row<3;++row)for(unsigned col=0;col<4;++col) {
        const auto at=matrix+16*row+4*col;
        if(col>=2)assert(m.words[at]==before[at]);
        else assert(std::abs(std::bit_cast<float>(m.words[at])-
            std::bit_cast<float>(before[at])*previous/.1f)<.00001f);
    }
    m.words.erase(matrix+16);auto invalid=m.words;
    assert(!E::Expand(m,matrix,65,true,1)&&m.words==invalid);

}
void SongListChecks() {
    namespace S=MM3D::SongList;Memory m;S::Hook h;S::Apply(S::Options{});
    {
        MM3D::OcarinaInput::BackButton back;
        assert(back.Filter(2,false)==2); // Instrument view: normal Cancel.
        assert(back.Filter(2,true)==2); // A held Cancel cannot become a new Back.
        assert(back.Filter(0,true)==0);
        assert(back.Filter(2,true)==8); // List: native Songs toggle.
        assert(back.Filter(2,true)==8);
        assert(back.Filter(2,false)==0); // Closing must not also Cancel.
        assert(back.Filter(0,false)==0);
        assert(back.Filter(2,false)==2); // Fresh press exits instrument.
    }

    {
        Memory q;MM3D::SongPanel::Hook panel;
        auto layout=q.Layout("MenuMusicList"),all=q.Widget("all"),staff=q.Widget("four_line_staff_g"),
             edge=q.Widget("four_line_staff_pane02"),geo=q.Alloc(0x7c);
        q.Children(layout+8,{all});q.Children(all,{staff});q.Children(staff,{edge});
        q.words[edge+0x28]=geo;q.words[geo+4]=6;q.words[geo+0x10]=0x123456;
        q.words[geo+0x20]=std::bit_cast<U32>(44.f);q.words[geo+0x24]=std::bit_cast<U32>(86.f);
        for(auto [off,v]:{std::pair{0x28u,68.f/256},std::pair{0x2cu,0.f},std::pair{0x30u,44.f/256},std::pair{0x34u,86.f/256}})
            q.words[geo+off]=std::bit_cast<U32>(v);
        const auto sp=(q.Alloc(0x5000)+0x5000)&~7u;const auto before=q.words;
        const auto root=panel.Root(q,layout,layout+8,sp,10,0,100,240,.8f);
        assert(root!=layout+8&&q.words[root+0x18]==4&&q.words[root+0x140]==layout+8);
        float area=0;
        for(unsigned i=0;i<3;++i) {
            const auto n=q.words[root+0x144+i*4],g=q.words[n+0x28];
            auto f=[&](U32 at){return std::bit_cast<float>(q.words[at]);};
            assert(q.words[g+0x10]==0x123456&&f(n+0x134)==.8f);
            const float u=f(g+0x28),end=u+f(g+0x30);
            assert(std::min(u,end)>=100.f/256&&std::max(u,end)<=112.f/256);
            assert(f(g+0x14)>=10&&f(g+0x18)==0);
            assert(f(g+0x14)+f(g+0x20)<=110&&f(g+0x24)==240);
            assert(f(g+0x2c)==16.f/256&&f(g+0x34)==1.f/256);
            area+=f(g+0x20)*f(g+0x24);
        }
        assert(area==24000);assert(panel.scratch.End(q)==sp&&q.words==before);
        assert(panel.Root(q,layout,layout+8,sp,10,0,100,240,0)==layout+8);
        panel.scratch.End(q);assert(q.words==before);
        {
            const auto before=q.words;
            const auto root=panel.Root(q,layout,layout+8,sp,10,0,100,240,.8f,.5f);
            assert(q.words[root+0x18]==5);
            const auto backing=q.words[root+0x150],g=q.words[backing+0x28];
            assert(q.words[g+0xc]==0x100&&q.words[g+0x10]==0);
            assert(q.words[backing+0x128]==0&&q.words[backing+0x134]==std::bit_cast<U32>(.4f));
            assert(q.words[g+0x20]==std::bit_cast<U32>(100.f)&&q.words[g+0x24]==std::bit_cast<U32>(240.f));
            panel.scratch.End(q);assert(q.words==before);
        }
        for(float strength:{0.f,.5f,1.f})for(float dark:{0.f,.5f}) {
            const auto root=panel.Root(q,layout,layout+8,sp,10,6,100,228,.8f,dark,{.2f,.4f,.6f},strength);
            assert(q.words[root+0x18]==4u+unsigned(dark>0)+unsigned(strength>0));
            assert(q.words[root+0x140]==layout+8); // songs remain above overlay
            if(strength>0) {
                const auto overlay=q.words[root+0x144],g=q.words[overlay+0x28];
                assert(q.words[g+0xc]==0x100&&q.words[g+0x10]==0);
                for(unsigned c=0;c<3;++c)
                    assert(q.words[overlay+0x128+c*4]==std::bit_cast<U32>(std::array<float,3>{.2f,.4f,.6f}[c]));
                assert(q.words[overlay+0x134]==std::bit_cast<U32>(.8f*strength));
                assert(q.words[g+0x14]==std::bit_cast<U32>(13.f));
                assert(q.words[g+0x20]==std::bit_cast<U32>(94.f));
                assert(q.words[g+0x18]==std::bit_cast<U32>(6.f));
                assert(q.words[g+0x24]==std::bit_cast<U32>(228.f));
                const auto texture=q.words[root+0x148];
                assert(q.words[q.words[texture+0x28]+0x10]==0x123456);
            }
            panel.scratch.End(q);assert(q.words==before);
        }
        assert(panel.Root(q,layout,layout+8,sp,10,0,100,240,.8f,0,{1,1,1},NAN)==layout+8);
        panel.scratch.End(q);assert(q.words==before);
        auto music=q.Widget("btn_music_g");q.Children(all,{staff,music});
        q.words[music+0x134]=std::bit_cast<U32>(1.f);
        S::Hook fitted;fitted.panel=layout;fitted.pass=3;fitted.column={20,30,.5f};
        fitted.layout_pose.panel_left=-10.f;fitted.layout_pose.panel_right=130.f;
        for(float bars:{0.f,6.f,12.f}) {
            fitted.column.x=bars*10;fitted.layout_pose.banner.x=-bars*20;
            fitted.bar_height=bars;const auto before=q.words;
            const auto root=fitted.PanelRoot(q,layout,layout+8,sp);
            assert(root!=layout+8);
            for(unsigned i=0;i<3;++i) {
                const auto g=q.words[q.words[root+0x144+4*i]+0x28];
                assert(std::bit_cast<float>(q.words[g+0x18])==bars);
                assert(std::bit_cast<float>(q.words[g+0x24])==240-2*bars);
            }
            const auto left=q.words[q.words[root+0x144]+0x28];
            const auto right=q.words[q.words[root+0x14c]+0x28];
            assert(std::bit_cast<float>(q.words[left+0x14])==-10.f);
            assert(std::bit_cast<float>(q.words[right+0x14])+std::bit_cast<float>(q.words[right+0x20])==130.f);
            fitted.backdrop.scratch.End(q);assert(q.words==before);
        }
        q.words[geo+0x20]=0;const auto invalid=q.words;
        assert(panel.Root(q,layout,layout+8,sp,10,0,100,240,1)==layout+8);
        panel.scratch.End(q);assert(q.words==invalid);
    }
    {
        Memory q;S::Hook tint;tint.column={20,30,.5f};
        const auto stone=q.Widget("btn_song_of_time_pane"),geo=q.Alloc(0x7c);
        q.words[stone+0x28]=geo;
        for(unsigned c=0;c<4;++c)q.words[stone+0x128+c*4]=std::bit_cast<U32>(.8f);
        const auto before=q.words;
        tint.layout_pose.stone_darkness=.5f;std::vector<MM3D::NativeInventory::Hook::Write> writes;
        assert(tint.Move(q,stone,0,writes,true));
        for(auto w:writes)q.Write(w.address,w.after);
        for(unsigned c=0;c<3;++c)assert(q.words[stone+0x128+c*4]==std::bit_cast<U32>(.4f));
        assert(q.words[stone+0x134]==std::bit_cast<U32>(.8f));
        for(auto it=writes.rbegin();it!=writes.rend();++it)q.Write(it->address,it->before);
        assert(q.words==before);
    }
    {
        Memory q;S::Hook capture;
        const auto manager=q.Alloc(0x30),bottom=q.Alloc(0x848),top=q.Alloc(0x848),
            bgfrom=q.Alloc(0x848),bgto=q.Alloc(0x848),ocarina=q.Layout("MenuOcarina");
        q.words[manager+28]=bottom;q.words[manager+20]=top;
        q.words[manager+24]=bgfrom;q.words[manager+12]=bgto;
        q.Queue(bottom,{ocarina});q.Queue(top,{});q.Queue(bgfrom,{});q.Queue(bgto,{});
        capture.Pass(q,manager,4);assert(capture.header.source_layout==ocarina);
        q.Queue(bottom,{});capture.Pass(q,manager,4);
        assert(capture.header.source_layout==ocarina); // Retain across the song-list transition.
    }

    {
        Memory q;S::Hook shadow;shadow.panel=q.Layout("MenuMusicList");shadow.pass=3;
        shadow.column={20,30,.5f};shadow.gap=22;shadow.slide=-8;
        auto all=q.Widget("all"),music=q.Widget("btn_music_g"),pane=q.Widget("btn_song_of_time_pane"),geo=q.Alloc(0x7c);
        q.Children(shadow.panel+8,{all});q.Children(all,{music});q.Children(music,{pane});
        q.words[music+0x134]=std::bit_cast<U32>(.8f);q.words[pane+0x28]=geo;q.words[geo+4]=6;
        q.words[geo+0x14]=std::bit_cast<U32>(9.f);q.words[geo+0x18]=std::bit_cast<U32>(94.f);
        std::vector<U32> buttons{pane};
        for(auto name:S::Names) {
            auto button=q.Widget(name);q.words[button+0x134]=std::bit_cast<U32>(.8f);buttons.push_back(button);
        }
        q.Children(music,buttons);
        const auto sp=(q.Alloc(0xc000)+0xc000)&~7u;auto before=q.words;
        auto root=shadow.ShadowRoot(q,shadow.panel,sp);assert(root!=shadow.panel+8);
        assert(q.words[root+0x18]==40&&q.words[root+0x140]==shadow.panel+8);
        for(unsigned layer=0;layer<3;++layer)for(unsigned slot=0;slot<13;++slot) {
            const U32 n=root+0x200+(layer*13+slot)*0x200;
            auto f=[&](U32 at){return std::bit_cast<float>(q.words[at]);};
            assert(f(n+0x128)==0&&std::abs(f(n+0x134)-.8f*(.32f-.09f*layer))<.0001f);
            assert(f(n+0xec)==12+(S::Column(slot)*62+2.f-9)*.5f);
            assert(f(n+0xfc)==30+22*S::Row(slot)+(4.f+2*layer-94)*.5f);
        }
        assert(shadow.shadow_scratch.End(q)==sp&&q.words==before);
        // Only Time/Healing visible: unknown note slots have no shadow.
        for(unsigned i=3;i<buttons.size();++i)q.words[buttons[i]+0xd4]&=~1u;
        before=q.words;root=shadow.ShadowRoot(q,shadow.panel,sp);
        assert(root!=shadow.panel+8&&q.words[root+0x18]==7);
        for(unsigned i=1;i<7;++i) {
            auto n=q.words[root+0x140+4*i];
            assert(((n-root-0x200)/0x200)%13<2);
        }
        shadow.shadow_scratch.End(q);assert(q.words==before);
        for(unsigned i=1;i<3;++i)q.words[buttons[i]+0x134]=0;
        before=q.words;assert(shadow.ShadowRoot(q,shadow.panel,sp)==shadow.panel+8);
        shadow.shadow_scratch.End(q);assert(q.words==before);
        shadow.pass=5;assert(shadow.ShadowRoot(q,shadow.panel,sp)==shadow.panel+8);
        shadow.shadow_scratch.End(q);assert(q.words==before);
    }

    {
        Memory t;S::Hook transition;transition.panel=t.Layout("MenuMusicList");
        transition.column={24,12,.35f};
        auto players=t.Alloc(4),player=t.Alloc(0x18),anim=t.Alloc(0x18);
        t.words[transition.panel+0x14c]=players;t.words[transition.panel+0x150]=1;
        t.words[players]=player;t.words[player+4]=t.String("main");t.words[player+0xc]=anim;
        for(bool entering:{true,false}) {
            t.words[anim+8]=t.String(entering?"in_menu_music_list_anim":"out_menu_music_list_anim");
            float full=0;
            for(float f:{0.f,2.f,4.f,6.f}) {
                t.words[player+0x10]=std::bit_cast<U32>(f);transition.ReadTransition(t);
                if(entering&&f==0)full=transition.slide;
                if(entering&&f==2)assert(std::abs(transition.slide-full*.5f)<.001f);
                if(entering&&f>=4)assert(transition.slide==0);
                if(!entering&&f==0)assert(transition.slide==0);
                if(!entering&&f>=4)assert(transition.slide< -64);
            }
        }
        t.words[anim+8]=t.String("switch_btn_inst_image_anim");transition.ReadTransition(t);assert(transition.slide==0);
    }

    auto panel=m.Layout("MenuMusicList"),all=m.Widget("all"),music=m.Widget("btn_music_g"),anchors=m.Widget("frame_set_pos_g");
    auto notes=m.Widget("notes"),staff=m.Widget("four_line_staff_g"),back=m.Widget("btn_quit_g"),instrument=m.Widget("btn_inst_g");
    m.Children(panel+8,{all});m.Children(all,{notes,anchors,staff,music,instrument,back});
    std::vector<U32> buttons,positions;
    for(unsigned i=0;i<14;++i){auto button=m.Widget(S::Names[i]),pane=m.Widget("pane");m.Children(button,{pane});buttons.push_back(button);}
    const U32 song_bank=m.Alloc(0x300);m.words[0x5a80fc]=song_bank;m.Write(song_bank+0x2f8,1u<<8);
    m.Write(panel+0x1b0+13*4,buttons.back());
    m.Write(buttons.back()+0x80,std::bit_cast<U32>(1.f));
    m.Children(music,buttons);
    for(unsigned i=0;i<13;++i){auto a=S::Anchor(i);positions.push_back(m.Widget("anchor",a[0],a[1]));}m.Children(anchors,positions);
    auto bg=m.Layout("CommonBottomBg");m.Brown(bg);
    auto bgall=h.Child(m,bg+8,"all");
    for(const char* name:{"common_bottom_bg_pane0","common_bottom_bg_pane1"}){
        U32 node=h.Child(m,bgall,name),geo=m.Alloc(0x7c);m.words[node+0x28]=geo;
        m.words[geo+4]=6;m.words[geo+0x24]=std::bit_cast<U32>(240.f);m.words[geo+0x34]=std::bit_cast<U32>(1.f);m.words[node+0x120]=std::bit_cast<U32>(1.f);
    }
    auto manager=m.Alloc(0x30),bottom=m.Alloc(0x848),top=m.Alloc(0x848),bgfrom=m.Alloc(0x848),bgto=m.Alloc(0x848);
    auto context=m.Alloc(0x170),game=m.Alloc(0xccb0),bar_state=m.Alloc(4);
    m.words[0x173c18]=0x6a0148;m.words[0x173af4]=0xe1d040d1;
    m.words[0x72f5c0]=context;m.words[context+0x16c]=game;m.words[game+0xccac]=1;
    m.words[0x6a0154]=bar_state;m.words[bar_state]=18u<<8;m.words[0x6a0148]=std::bit_cast<U32>(.75f);
    h.ReadBars(m);assert(h.bar_height==18&&h.bar_alpha==.75f);
    m.words[game+0xccac]=0;h.ReadBars(m);assert(h.bar_height==0);m.words[game+0xccac]=1;
    m.words[manager+28]=bottom;m.words[manager+20]=top;m.words[manager+24]=bgfrom;m.words[manager+12]=bgto;
    m.Queue(bottom,{panel});m.Queue(bgfrom,{bg});auto native_bar=m.Layout("native_bar");m.words[bgto+4]=native_bar;m.words[bgto+0x804]=1;m.words[bgto+0x844]=1;auto original=m.words;
    h.Pass(m,manager,4);assert(h.panel==panel&&h.background==bg&&m.words[top+0x844]==1&&m.words[bgto+0x844]==29);
    assert(m.words[bgto+4]==bg&&m.words[bgto+4+28*4]==native_bar);
    auto routed=m.words;h.Pass(m,manager,3);h.Begin(m,panel);
    for(unsigned i=0;i<14;++i){auto a=S::Anchor(S::Slot(i));float xx=std::bit_cast<float>(m.words[buttons[i]+0xec]);float yy=std::bit_cast<float>(m.words[buttons[i]+0xfc]);
        assert(std::abs(xx+.35f*(a[0]-13)-(24+h.slide+S::Column(S::Slot(i))*62*.35f))<.001f);
        assert(std::abs(yy+.35f*(a[1]-13)-(12+16*S::Row(S::Slot(i))))<.001f);
    }
    assert(!(m.words[back+0xd4]&1));h.End(m);assert(m.words==routed);
    h.Pass(m,manager,5);h.Begin(m,panel);assert(!(m.words[music+0xd4]&1)&&!(m.words[staff+0xd4]&1));assert(m.words[back+0xd4]&1);h.End(m);assert(m.words==routed);
    h.Pass(m,manager,1);
    for(unsigned i=0;i<28;++i){h.Begin(m,bg);
        U32 node=h.Child(m,bgall,"common_bottom_bg_pane1");
        float yy=std::bit_cast<float>(m.words[node+0xf4]),y=std::bit_cast<float>(m.words[node+0xfc]);
        if(i==24||i==25)assert(std::abs(yy-h.helper.frame_background.scale)<.0001f); // Full tiles, never clipped.
        if(i>=26){assert(std::abs(yy*240-18)<.0001f);assert(y==(i==26?0:222));assert(std::bit_cast<float>(m.words[node+0x134])==.75f);}
        h.End(m);assert(m.words==routed);
    }
    // Native animation retracts bars without changing the underlying background.
    for(unsigned height:{12u,3u,0u}){
        m.words[bar_state]=height<<8;h.ReadBars(m);assert(h.bar_height==height);
        std::vector<Hook::Write> writes;assert(h.Bar(m,false,writes));
        auto before=m.words;for(auto w:writes)m.Write(w.address,w.after);
        if(!height)assert(!(m.words[bg+8+0xd4]&1));
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);assert(m.words==before);
    }
    m.words=original;S::enabled=false;h.Pass(m,manager,4);assert(!h.panel&&m.words==original);S::enabled=true;
    S::Options profiles;profiles.songs.y=14;profiles.without_scarecrow.songs.y=29;S::Apply(profiles);
    h.panel=panel;
    for(bool acquired:{false,true})for(bool recorded:{false,true}) {
        m.Write(song_bank+0x2f8,recorded?1u<<8:0);
        m.Write(buttons.back()+0x80,std::bit_cast<U32>(acquired?1.f:0.f));
        h.SelectLayout(m);const bool present=acquired&&recorded;
        assert(h.show_scarecrow==present && h.layout_pose.songs.y==(present?14:29));
        std::vector<Hook::Write> writes;assert(h.Prepare(m,panel,true,writes));
        assert(std::any_of(writes.begin(),writes.end(),[&](auto w){
            return w.address==buttons.back()+0xd4 && !(w.after&1);
        })==!present);
    }
    S::Apply({});
    unsigned column = 0;
    for (bool full : {false,true}) {
        const auto id = [full](unsigned slot) { return slot < 6 ? slot : slot == 6 && full ? 6u : slot + 1; };
        for (unsigned slot = 0; slot < 12; ++slot) {
            assert(S::Row(slot) == slot / 2 && S::Column(slot) == .5f + slot % 2);
            assert(S::Selection(id(slot),0x20,full,column) == id(slot - slot % 2));
            assert(S::Selection(id(slot),0x10,full,column) == id(slot - slot % 2 + 1));
            assert(S::Selection(id(slot),0x40,full,column) == id(slot < 2 ? slot : slot - 2));
            assert(S::Selection(id(slot),0x80,full,column) == id(std::min(slot + 2,12u)));
            if (slot >= 10) assert(S::Selection(id(slot),0x80,full,column,false)==id(slot));
            if (slot >= 10) assert(S::Selection(13,0x40,full,column) == id(slot));
        }
        assert(S::Row(12) == 6 && S::Column(12) == (S::Column(10) + S::Column(11)) / 2);
        for (auto buttons : {0x20u,0x10u,0x80u}) assert(S::Selection(13,buttons,full,column) == 13);
    }
}
void DungeonMapShadowChecks() {
    // Without brown panels the original background pass owns the shadow.
    const bool sides=MM3D::DungeonMap::side_panels.exchange(false);
    const bool strip=MM3D::DungeonMap::top_strip.exchange(false);
    Memory m;MM3D::DungeonMap::Hook hook;
    auto map=m.Layout("BackGround"),group=m.Widget("backGround"),pane=m.Widget("map_base",40,12);
    auto brown=m.Layout("CommonBottomBg"),geometry=m.Alloc(0x7c);
    m.Children(map+8,{group});m.Children(group,{pane});m.words[pane+0x28]=geometry;
    m.words[geometry+4]=6;m.words[geometry+0x20]=std::bit_cast<U32>(320.f);
    m.words[geometry+0x24]=std::bit_cast<U32>(240.f);
    m.words[geometry+0x2c]=std::bit_cast<U32>(.8f);
    m.words[geometry+0x34]=std::bit_cast<U32>(-.6f);
    hook.valid=hook.dungeon=true;hook.pass=1;hook.backgrounds={brown,map};hook.routed={brown,map};
    const auto sp=(m.Alloc(0x8000)+0x8000)&~7u;
    const float previous_extension=MM3D::DungeonMap::shadow_extension_up.load();
    for(float extension:{0.f,6.f,36.f})for(float scale:{.5f,1.f,1.5f})for(float opacity:{.25f,1.f}) {
        MM3D::DungeonMap::shadow_extension_up=extension;
        m.words[pane+0xe0]=m.words[pane+0xf4]=std::bit_cast<U32>(scale);
        m.words[pane+0x134]=std::bit_cast<U32>(opacity);
        auto before=m.words;auto root=hook.ShadowRoot(m,map,sp);
        assert(root!=map+8&&m.words[root+0x18]==26);
        auto children=m.words[root+0x14];assert(m.words[children]==map+8);
        const auto strip_node=m.words.at(children+25*4),strip_geo=m.words.at(strip_node+0x28);
        const auto f=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
        assert(f(strip_node+0x134)==opacity && f(strip_node+0xec)==40.f);
        assert(std::abs(12.f+scale*f(strip_geo+0x18))<.0001f);
        assert(std::abs(scale*f(strip_geo+0x24)-12.f)<.0001f);
        assert(std::abs(f(strip_geo+0x2c)-(.8f-.6f*12.f/(scale*240.f)))<.00001f);
        assert(std::abs(f(strip_geo+0x2c)+f(strip_geo+0x34)-.8f)<.00001f);
        for(unsigned side=0;side<2;++side) {
        float previous=opacity;
        for(unsigned band=0;band<12;++band) {
            auto node=m.words[children+4+(side*12+band)*4],geo=m.words[node+0x28];
            const float x=std::bit_cast<float>(m.words[node+0xec]);
            const float width=16*scale/12;
            const float expected=side?40-(band+1)*width:40+320*scale+band*width;
            assert(std::abs(x-expected)<.001f);
            if(side)assert(x+width<=40.001f);else assert(x>=40+320*scale-.001f);
            auto opposite=m.words[children+4+(band+(1-side)*12)*4];
            assert(m.words[node+0x134]==m.words[opposite+0x134]);
            assert(m.words[node+0xfc]==m.words[pane+0xfc]&&m.words[node+0xf4]==m.words[pane+0xf4]);
            const float top=f(node+0xfc)+scale*f(geo+0x18);
            assert(std::abs(top-std::max(0.f,12.f-extension))<.001f);
            assert(std::abs(top+scale*f(geo+0x24)-(12.f+240.f*scale))<.001f);
            float alpha=std::bit_cast<float>(m.words[node+0x134]);assert(alpha>0&&alpha<previous);previous=alpha;
        }
        }
        assert(hook.shadow_scratch.End(m)==sp&&m.words==before);
        assert(hook.ShadowRoot(m,brown,sp)==brown+8);hook.shadow_scratch.End(m);assert(m.words==before);
    }
    // The cover shares its top texels with the reflection and reaches zero
    // opacity inside the actual floor artwork, even with the panels disabled.
    const float previous_blend=MM3D::DungeonMap::top_blend.load();
    hook.border_overlay=true;hook.pass=2;
    m.Write(geometry+0xc,0x00ff0000);m.Write(geometry+0x48,std::bit_cast<U32>(.8f));
    const auto f=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
    for(float height:{0.f,12.f,48.f}) {
        MM3D::DungeonMap::top_blend=height;
        const auto original=m.words;
        const U32 root=hook.ShadowRoot(m,map,sp),children=m.words.at(root+0x14);
        assert(root!=map+8 && m.words.at(root+0x18)==25+unsigned(height>0));
        const U32 side=m.words.at(children),side_geo=m.words.at(side+0x28);
        assert(std::abs(f(side+0xfc)+f(side+0xf4)*f(side_geo+0x18))<.001f);
        const U32 strip_node=m.words.at(children+24*4),sg=m.words.at(strip_node+0x28);
        if(height>0) {
            const U32 cover=m.words.at(children+25*4),cg=m.words.at(cover+0x28);
            assert(std::abs(f(sg+0x2c)+f(sg+0x34)-f(cg+0x2c))<.00001f);
            assert(std::abs(f(cover+0xf4)*f(cg+0x24)-height)<.0001f);
            assert(f(cg+0x18)==f(geometry+0x18) && f(cover+0xfc)==f(pane+0xfc));
            assert(f(cg+0x48)==.8f && f(cg+0x58)==.8f && !f(cg+0x68) && !f(cg+0x78));
            assert(f(cg+0x3c)==1.f && f(cg+0x6c)==1.f && f(cover+0x134)==f(pane+0x134));
            assert(m.words.at(cg+0x10)==m.words.at(geometry+0x10));
        }
        assert(hook.shadow_scratch.End(m)==sp && m.words==original);
    }
    MM3D::DungeonMap::shadow_extension_up=previous_extension;
    MM3D::DungeonMap::top_blend=previous_blend;hook.border_overlay=false;
    auto before=m.words;hook.pass=5;
    assert(hook.ShadowRoot(m,map,sp)==map+8);hook.shadow_scratch.End(m);assert(m.words==before);
    hook.pass=1;m.words.erase(sp-0x3400);before=m.words;
    assert(hook.ShadowRoot(m,map,sp)==map+8);hook.shadow_scratch.End(m);assert(m.words==before);
    MM3D::DungeonMap::side_panels=sides;MM3D::DungeonMap::top_strip=strip;
}
void DungeonMapChecks() {
    namespace D=MM3D::DungeonMap;namespace Q=MM3D::NativeMinimap;
    Memory m;D::Hook h;D::Options o;D::Apply(o);
    const auto owner=m.Alloc(0x2100),panel=m.Layout("MenuMapDungeon",0,0,0x300),all=m.Widget("all");
    m.words[owner+0x18]=panel;m.Children(panel+8,{all});
    {
        // Overview movement is suppressed without clearing shared input or
        // modifying cursor coordinates, floor selection, or the A zoom toggle.
        assert(D::FirstSVC+D::PCs.size()<=MM3D::SongEffect::FirstSVC);
        assert(D::Instruction(D::PCs[7],D::Words[7])==0xefffffa7);
        assert(D::Instruction(D::PCs[7],D::Words[7]^1)==(D::Words[7]^1));
        for(U32 zoom:{0u,1u,2u,3u,4u}) {
            m.words[0x7786f8]=(zoom<<24)|0x011234;
            const auto before=m.words;
            assert(D::OverviewCursorNext(m,owner)==(zoom==3?D::OverviewCursorEnd:D::PCs[7]+4));
            assert(D::FilterA(m,owner,0xffffffff)==0xffffffff&&m.words==before);
        }
        m.words[0x7786f8]=0x03011234;
        for(U32 mode:{0x100u,0x10000u,0x200u}) {
            m.words[owner+0x78c]=mode;
            assert(D::OverviewCursorNext(m,owner)==D::PCs[7]+4);
        }
        m.words[owner+0x78c]=0;
        D::enabled=false;assert(D::OverviewCursorNext(m,owner)==D::PCs[7]+4);D::enabled=true;
        assert(D::OverviewCursorNext(m,0)==D::PCs[7]+4);
        m.words.erase(0x7786f8);
        assert(D::OverviewCursorNext(m,owner)==D::PCs[7]+4);
    }
    {
        // Only an accepted A toggle becomes a remembered preference. Native
        // exit restores gameplay mode 2; re-entry must still select mode 3.
        const auto game=m.Alloc(0x170),other_game=m.Alloc(0x170);
        for(auto g:{game,other_game}){m.words[g+0x13c]=0x0402;m.words[g+0x148]=0x44;}
        assert(h.EntryZoom(m,game)==1);
        h.RememberZoom(m,owner,game,3);const auto selected=m.words;
        assert(h.EntryZoom(m,game)==3&&m.words==selected);
        m.words[0x7786f8]=0x02011234; // native exit and other-tab state
        assert(h.EntryZoom(m,game)==3&&h.EntryZoom(m,game)==3);
        m.words[0x7786f8]=0x03011234; // temporary gameplay minimap overview
        assert(h.EntryZoom(m,game)==3);
        h.RememberZoom(m,owner,game,1);assert(h.EntryZoom(m,game)==1);
        h.RememberZoom(m,owner,game,3);assert(h.EntryZoom(m,game)==3);
        for(unsigned invalid:{0u,2u,4u})h.RememberZoom(m,owner,game,invalid);
        assert(h.EntryZoom(m,game)==3);
        for(U32 mode:{0x100u,0x10000u}) { // overworld and soaring cannot overwrite it
            m.words[owner+0x78c]=mode;h.RememberZoom(m,owner,game,1);
            assert(h.EntryZoom(m,game)==3);
        }
        m.words[owner+0x78c]=0;
        assert(h.EntryZoom(m,other_game)==1&&h.EntryZoom(m,0)==1);
        m.words[game+0x148]=0x45;assert(h.EntryZoom(m,game)==1); // unrelated scene
        m.words[game+0x148]=0x44;m.words[game+0x13c]=0x0302;
        assert(h.EntryZoom(m,game)==1);
        m.words[game+0x13c]=0x0402;D::enabled=false;assert(h.EntryZoom(m,game)==1);
        h.RememberZoom(m,owner,game,1);D::enabled=true;assert(h.EntryZoom(m,game)==3);
        h.zoom_choice.reset();
    }
    m.words[owner+0xc]=m.Layout("UpWorldMapBG");m.words[owner+0x1c]=m.Layout("UpWorldMapHud");
    std::vector<U32> groups;
    for(const char* n:{"icon_touch_direct","cursor_loupe_g","disp_no_map_g","disp_wing_g","item_set_base_g","slide_gauge_g","btn_place_name_g","btn_expansion_g","btn_reduction_g","btn_return_l","bb_map_area_g"})groups.push_back(m.Widget(n,80,60));
    std::vector<U32> shadow_groups,shadow_panes;
    for(const char* name:{"bb_map_area_right","bb_map_area_left"}) {
        const U32 group=m.Widget(name),pane=m.Widget((std::string(name)+"_pane").c_str(),0,0);
        const U32 geo=m.Alloc(0x7c);m.Write(geo+4,6);m.Write(geo+0x20,std::bit_cast<U32>(64.f));
        m.Write(geo+0x24,std::bit_cast<U32>(240.f));m.Write(pane+0x28,geo);m.Children(group,{pane});
        shadow_groups.push_back(group);shadow_panes.push_back(pane);
    }
    m.Children(groups[10],shadow_groups);
    m.Children(all,groups);
    auto bg=m.Layout("CommonBottomBg"),base=m.Layout("BackGround"),cursor=m.Layout("CursorItemCollect",80,60);
    m.words[owner+0x10]=bg;m.words[owner+0x14]=base;m.words[owner+0x2c]=cursor;
    auto manager=m.Alloc(0x30);std::array<U32,6> q;
    for(unsigned i=0;i<6;++i){q[i]=m.Alloc(0x848);m.words[manager+8+4*i]=q[i];}
    auto unrelated=m.Layout("Unrelated");m.Queue(q[4],{bg,base});m.Queue(q[5],{panel,cursor,unrelated});
    const auto initial=m.words;
    for(bool dungeon:{false,true}) {
        m.words=initial;m.words[owner+0x78c]=dungeon?0:0x100;
        for(unsigned i=0;i<D::Count;++i)o.poses[i]={float(10+i),float(-20+i),.5f+float(i)*.1f};D::Apply(o);
        h.Capture(m,owner);assert(h.valid&&h.dungeon==dungeon);
        const auto before_skip=m.words;assert(h.SkipWorld(m,owner)==dungeon&&m.words==before_skip);
        // A zoom is native in dungeons and remains disabled on the world map.
        assert(D::FilterA(m,owner,0x403)==(dungeon?0x403u:0x402u));
        h.Pass(m,manager,4);
        assert(m.words[q[4]+0x844]==0&&m.words[q[5]+0x844]==1);
        assert(m.words[q[1]+0x844]==unsigned(dungeon)*2&&m.words[q[3]+0x844]==unsigned(dungeon)*2);
        const auto routed=m.words;
        if(dungeon){
            h.Pass(m,manager,3);h.Begin(m,panel);
            constexpr std::array<unsigned,11> parts{D::Map,D::Loupe,D::Map,D::Map,D::Items,D::Floors,D::Nameplate,D::Zoom,D::Zoom,D::Return,D::Map};
            for(unsigned i=0;i<groups.size();++i){auto p=o.poses[parts[i]];
                assert(std::abs(std::bit_cast<float>(m.words[groups[i]+0xec])-(80*p.scale+p.x))<.001f);
                assert(std::abs(std::bit_cast<float>(m.words[groups[i]+0xfc])-(60*p.scale+p.y))<.001f);}
            h.End(m);assert(m.words==routed);
            for(float height:{0.f,12.f,64.f})for(unsigned mode:{1u,2u,3u})for(unsigned pass:{2u,3u}) {
                h.Pass(m,manager,pass);
                m.words[0x36e2a0]=0x7781d8;m.words[0x7781d8+0x520]=mode<<24;
                o.item_floor_shadow_up=height;D::Apply(o);const auto before=m.words;
                h.Begin(m,panel);
                assert(bool(m.words.at(groups[10]+0xd4)&1)==(mode==3 && pass==2));
                for(U32 pane:shadow_panes) {
                    const float y=std::bit_cast<float>(m.words.at(pane+0xfc)),scale=std::bit_cast<float>(m.words.at(pane+0xf4));
                    const auto pose=o.poses[D::Map];
                    assert(std::abs(y-(pose.y-(mode==3 && pass==2?height:0.f)))<.001f);
                    assert(std::abs(y+240.f*scale-(pose.y+240.f*pose.scale))<.001f);
                }
                h.End(m);assert(before==m.words);
            }
            m.words=routed;
            h.Begin(m,cursor);assert(std::abs(std::bit_cast<float>(m.words[cursor+8+0xec])-(80*o.poses[D::Items].scale+o.poses[D::Items].x))<.001f);h.End(m);assert(m.words==routed);
        }
    }
    {
        m.words=initial;
        const auto pane=m.Widget("disp_no_map_pane"), geo=m.Alloc(0x7c);
        m.Children(groups[2],{pane});m.words[pane+0x28]=geo;m.words[geo+4]=6;
        const auto bits=[](float value){return std::bit_cast<U32>(value);};
        m.words[geo+0x14]=bits(-8);m.words[geo+0x18]=bits(4);
        m.words[geo+0x20]=bits(96);m.words[geo+0x24]=bits(24);
        const auto title=m.Layout("SubMenuTitle"),title_all=m.Widget("all");
        m.Children(title+8,{title_all});m.words[owner+0x20]=title;
        m.words[title_all+0x134]=bits(.625f);
        o.no_map_label={12,-7,.5f};D::Apply(o);
        const auto fixture=m.words;
        for(bool dungeon:{false,true})for(U32 region:{0u,5u,6u})for(bool native_visible:{false,true}) {
            m.words=fixture;m.words[owner+0x78c]=dungeon?0:0x100;
            m.words[owner+0x74c]=region;
            m.words[groups[2]+0xd4]=m.words[pane+0xd4]=native_visible?15:14;
            h.Capture(m,owner);h.Pass(m,manager,4);h.Pass(m,manager,3);
            const auto before=m.words;
            const bool show=!dungeon && region==6;
            assert((std::ranges::find(h.routed,panel)!=h.routed.end())==(dungeon||show));
            h.Begin(m,panel);
            if(show) {
                assert(m.words.at(m.words.at(panel+8+0x14))==pane);
                assert(m.words.at(panel+8+0x18)==1 && (m.words.at(pane+0xd4)&1));
                assert(m.words.at(pane+0xe0)==bits(.5f) && m.words.at(pane+0xf4)==bits(.5f));
                assert(m.words.at(pane+0xec)==bits(192) && m.words.at(pane+0xfc)==bits(105));
                assert(m.words.at(pane+0x134)==bits(.625f));
                h.Begin(m,unrelated);h.End(m);
                assert(m.words.at(m.words.at(panel+8+0x14))==pane);
            } else if(dungeon) {
                assert(!(m.words.at(groups[2]+0xd4)&1));
            } else {
                assert(m.words==before);
            }
            h.End(m);assert(m.words==before);
        }
        m.words=fixture;m.words[owner+0x78c]=0x100;m.words[owner+0x74c]=6;
        const auto players=m.Alloc(4),player=m.Alloc(0x18),clip=m.Alloc(0x18);
        m.Write(title+0x14c,players);m.Write(title+0x150,1);m.Write(players,player);
        m.Write(player+4,m.String("in_out_anim_player"));m.Write(player+0xc,clip);m.Write(clip+0xc,3);
        const auto opening=m.String("in_sub_title_anim"),closing=m.String("out_sub_title_anim");
        h.Capture(m,owner);h.Pass(m,manager,4);h.Pass(m,manager,3);
        for(auto animation:{closing,opening})for(float time:{0.f,1.5f,3.f}) {
            m.Write(clip+8,animation);m.Write(player+0x10,bits(time));
            const auto before=m.words;h.Begin(m,panel);
            const float alpha=.625f*(animation==closing?1.f-time/3.f:1.f);
            assert(m.words.at(pane+0x134)==bits(alpha));
            h.End(m);assert(m.words==before);
        }
        o.no_map_label={0,0,1};D::Apply(o);
    }
    // The same standalone cursor selects either the item strip or floor tab.
    m.words=initial;h.Capture(m,owner);h.Pass(m,manager,4);h.Pass(m,manager,3);
    for(unsigned mode:{0u,2u,0u}){
        m.words[panel+0x2c0]=mode<<8;const auto before=m.words;
        h.Begin(m,cursor);const auto p=o.poses[mode==2?D::Floors:D::Items];
        assert(std::abs(std::bit_cast<float>(m.words[cursor+8+0xec])-(80*p.scale+p.x))<.001f);
        assert(std::abs(std::bit_cast<float>(m.words[cursor+8+0xfc])-(60*p.scale+p.y))<.001f);
        assert(std::abs(std::bit_cast<float>(m.words[cursor+8+0xe0])-p.scale)<.001f);
        h.End(m);assert(m.words==before);
    }
    // Preview and description ownership expires as soon as the active page changes.
    m.words=initial;auto controller=m.Alloc(0x14),context=m.Alloc(0x178),state=m.Alloc(0x200);
    m.words[controller+4]=context;m.words[controller+8]=owner;m.words[context+0x16c]=state;
    auto message=m.Layout("MessageWindow",0,0,0x450);
    m.words[message+0x444]=state;m.words[message+0x3f4]=0x17af;
    h.Capture(m,owner,controller);assert(h.IsDescription(m,message));
    for(U32 id:{0x174cu,0x1234u,0x17b3u}){m.words[message+0x3f4]=id;assert(!h.IsDescription(m,message));}
    m.words[message+0x3f4]=0x17af;m.words[message+0x444]=state+4;assert(!h.IsDescription(m,message));m.words[message+0x444]=state;
    o.poses[D::Model]={3,2,.5f};D::Apply(o);
    const auto matrix=m.Alloc(48);constexpr std::array<float,12> map_model{0,-2,0,0,2,0,0,1.25f,0,0,2,105.8f};
    for(unsigned i=0;i<12;++i)m.words[matrix+i*4]=std::bit_cast<U32>(map_model[i]);
    const auto original_model=m.words;
    h.ModelFrame(m,context);h.preview.ModelBegin(m,context,matrix);
    assert(std::bit_cast<float>(m.words[matrix+4])==-1&&std::bit_cast<float>(m.words[matrix+12])==3);
    assert(std::bit_cast<float>(m.words[matrix+28])==-.75f&&std::bit_cast<float>(m.words[matrix+44])==105.8f);
    h.preview.ModelEnd(m);assert(m.words==original_model);
    m.words[0x72f5c0]=context;m.words[0x72f5c4]=owner;m.words[owner]=0x639de4;
    for(U32 flags:{0u,0x100u,0x10000u,0x10100u}){
        m.words[owner+0x78c]=flags;
        assert(D::HideWorldItemModel(m,context)==(flags==0x100));
        assert(!D::HideWorldItemModel(m,context+4));
    }
    m.words[owner+0x78c]=0x100;m.words[owner]=0x639ec4;
    assert(!D::HideWorldItemModel(m,context));
    for(unsigned i=0;i<D::MarkerSites.size();++i){
        const auto [load,ret]=D::MarkerSites[i];
        assert(D::Instruction(load,D::MarkerLoad)==(0xef000000u|(D::MarkerSVC+i)));
        for(bool precise:{false,true})for(bool matching:{false,true}){
            std::array<U32,8> fp{};
            fp[1]=std::bit_cast<U32>(-7.75f);fp[2]=std::bit_cast<U32>(23.375f);
            fp[6]=std::bit_cast<U32>(-7.f);fp[5]=std::bit_cast<U32>(23.f);
            h.precise_markers=precise;h.RememberMarker(i,fp);h.RestoreMarker(matching?ret:ret+8,fp);
            assert((fp[6]==fp[1])==(precise&&matching));
            assert((fp[5]==fp[2])==(precise&&matching));
        }
    }
    {
        h.precise_markers=true;
        h.player_projection_frame=32;
        h.player_xy={std::bit_cast<U32>(92.25f),std::bit_cast<U32>(-21.625f)};
        for(bool rotated:{false,true})for(bool current:{false,true}) {
            std::array<U32,8> fp{};
            const auto x=rotated?2:6;
            fp[x]=std::bit_cast<U32>(92.f);fp[5]=std::bit_cast<U32>(-21.f);
            h.RestorePlayerMarker(current?33:34,rotated?0x59c8a0:0x59c954,fp,rotated);
            assert((fp[x]==h.player_xy[0])==current&&(fp[5]==h.player_xy[1])==current);
        }
        const U32 matrix=m.Alloc(48);
        h.armed=h.valid=h.dungeon=true;
        m.words[matrix]=std::bit_cast<U32>(16.f/128);
        m.words[matrix+12]=std::bit_cast<U32>(32.f/128);
        m.words[matrix+20]=std::bit_cast<U32>(16.f/64);
        m.words[matrix+28]=std::bit_cast<U32>(1.25f);
        h.InsetRadarCell(m,matrix);
        assert(m.words[matrix]==std::bit_cast<U32>(15.f/128)&&m.words[matrix+12]==std::bit_cast<U32>(32.5f/128));
        assert(m.words[matrix+20]==std::bit_cast<U32>(15.f/64)&&m.words[matrix+28]==std::bit_cast<U32>(1.25f+.5f/64));
    }
    for(unsigned bits:{0x100u,0x10000u}){
        m.words[owner+0x78c]=bits;assert(!h.IsDescription(m,message));h.ModelFrame(m,context);assert(!h.preview.drawing);
    }
    m.words[owner+0x78c]=0;m.words[controller+8]=owner+4;
    assert(!h.IsDescription(m,message));h.ModelFrame(m,context);assert(!h.preview.drawing);
    // Special Soaring mode and disabled setting leave both queues and A alone.
    for(unsigned bits:{0x10000u,0x10100u}){
        m.words=initial;m.words[owner+0x78c]=bits;const auto before=m.words;
        h.Capture(m,owner);h.Pass(m,manager,4);assert(!h.valid&&m.words==before&&D::FilterA(m,owner,1)==1&&!h.SkipWorld(m,owner));
    }
    m.words=initial;D::enabled=false;h.Capture(m,owner);h.Pass(m,manager,4);assert(m.words==initial&&D::FilterA(m,owner,1)==1&&!h.SkipWorld(m,owner));D::enabled=true;
    // Bad pane trees fail without partially moving the background or foreground.
    m.words=initial;m.words[all+0x18]=10;h.Capture(m,owner);const auto bad=m.words;h.Pass(m,manager,4);assert(m.words==bad);
    // Native map batches include the floor artwork and radar/actor markers.
    m.words=initial;
    for(unsigned i=0;i<8;++i){m.words[Q::Count(i)]=0;for(unsigned j=0;j<4;++j){m.words[Q::Pointer(i,j)]=0;m.words[Q::Priority(i,j)]=0;}}
    auto batch=m.Alloc(0x3a8),pos=m.Alloc(12),size=m.Alloc(12);
    m.words[batch+0x2b8]=pos;m.words[batch+0x2c0]=size;m.words[batch+0x2c4]=1;m.words[batch+0x2c8]=1;
    m.words[pos]=std::bit_cast<U32>(120.f);m.words[pos+4]=std::bit_cast<U32>(100.f);
    m.words[size]=std::bit_cast<U32>(20.f);m.words[size+4]=std::bit_cast<U32>(30.f);
    m.words[0x6890ec]=batch;m.words[0x6890f0]=0;m.words[0x727970+0x828]=0;
    const auto native=m.words;
    for(bool dungeon:{false,true}){
        m.words=native;m.words[owner+0x78c]=dungeon?0:0x100;
        h.Capture(m,owner);h.BeforeMap(m);assert(h.armed);
        m.words[Q::Count(6)]=1;m.words[Q::Pointer(6,0)]=batch;m.words[Q::Priority(6,0)]=1;
        h.AfterMap(m);assert(m.words[Q::Count(6)]==0&&m.words[Q::Count(4)]==unsigned(dungeon));
        assert(std::bit_cast<float>(m.words[pos])==(dungeon?120*o.poses[D::Map].scale+o.poses[D::Map].x:120));
        assert(std::bit_cast<float>(m.words[size])==(dungeon?20*o.poses[D::Map].scale:20));
    }
    m.words=native;h.Capture(m,owner);h.BeforeMap(m);
    m.words[Q::Count(6)]=1;m.words[Q::Pointer(6,0)]=batch;m.words[Q::Priority(6,0)]=1;m.words[batch+0x2c8]=2;
    const auto invalid=m.words;h.AfterMap(m);assert(m.words==invalid);
    for(unsigned i=0;i<D::PCs.size();++i){auto inst=D::Instruction(D::PCs[i],D::Words[i]);assert((inst>>28)==(D::Words[i]>>28));assert((inst&0xffffff)==D::FirstSVC+i);}
    D::Apply(D::Options{});
}
void HeaderShadowChecks() {
    namespace Header = MM3D::SubmenuHeader;
    const bool previous = bar_header_shadow.exchange(true);
    const float depth = bar_shadow_depth.exchange(6), opacity = bar_shadow_opacity.exchange(.5f);
    for (const char* name : {"MenuItem", "MenuMask"}) {
        Memory m;
        Hook inv;
        const auto set = [&](U32 at, float v) { m.words[at] = std::bit_cast<U32>(v); };
        const auto get = [&](U32 at) { return std::bit_cast<float>(m.words.at(at)); };
        const auto plate = [&](const char* label, float x, float y, float w, float h) {
            const auto node = m.Widget(label, x, y), geo = m.Alloc(0x7c);
            m.words[node + 0x28] = geo;
            m.words[geo + 4] = 6;
            set(geo + 0x20, w);
            set(geo + 0x24, h);
            set(node + 0x134, .8f);
            return node;
        };
        inv.inventory_page = inv.frame_bar = inv.bar_ready = true;
        inv.panel = m.Layout(name);
        inv.routed = {inv.panel};
        inv.pass = 3;
        inv.row_x = 10;
        inv.row_y = 26;
        inv.row_scale = .5f;
        const auto all = m.Widget("all"), attach = m.Widget("right_item_set_l");
        m.Children(inv.panel + 8, {all});
        std::vector<U32> branches{attach};
        while (branches.size() < 9)
            branches.push_back(m.Widget("unused"));
        m.Children(all, branches);
        const auto strip = m.Layout("ItemIconSet2"), group = m.Widget("all");
        m.words[attach + 0x20] = strip;
        m.Children(strip + 8, {group});
        const auto left = plate("panel_base_r0", 256, 0, 64, 120);
        const auto right = plate("panel_base_r1", 256, 120, 64, 120);
        const auto shadow = plate("shadow_pane01", 240, 0, 16, 240);
        const auto stone = m.Widget("btn_corner01_g"), icon = m.Widget("disp_1_pane");
        m.Children(group, {icon, stone, left, right, shadow});
        const auto list = m.words[group + 0x14];
        const auto header = m.Layout("SubMenuTitle"), title = m.Widget("all");
        const auto base = plate("menu_title_base", 0, 0, 400, 26);
        m.Children(header + 8, {title});
        m.Children(title, {base});
        const auto manager = m.Alloc(0x24), queue = m.Alloc(0x848);
        m.words[manager + 8] = queue;
        m.Queue(queue, {header});
        m.words[header + 0x154] = m.words[title + 0x14];
        m.words[header + 0x158] = 1;
        inv.ReadHeaderTransition(m, manager);
        assert(inv.transition_header == header);
        for (bool on : {true, false}) {
            bar_header_shadow = on;
            for (float slide : {0.f, -10.f}) {
                inv.slide_active = slide != 0;
                inv.bar_slide_y = slide;
                const auto original = m.words;
                inv.Begin(m, inv.panel);
                assert(!(m.words.at(shadow + 0xd4) & 1));
                const auto before = m.words;
                Header::Draw(m, inv, inv.panel);
                if (on) {
                    assert(m.words.at(shadow + 0xd4) & 1);
                    assert(m.words.at(list) == icon && m.words.at(list + 4) == stone);
                    assert(m.words.at(list + 8) == shadow && m.words.at(list + 12) == left &&
                           m.words.at(list + 16) == right);
                    assert(get(shadow + 0xfc) == 26 + slide && get(shadow + 0xf0) == 6);
                    assert(get(shadow + 0x134) == .4f);
                } else {
                    assert(m.words == before);
                }
                inv.End(m);
                assert(m.words == original);
            }
        }
        bar_header_shadow = true;
    }
    bar_header_shadow = previous;
    bar_shadow_depth = depth;
    bar_shadow_opacity = opacity;
}

void InventoryShadowChecks() {
    namespace Tabs=MM3D::MenuTabs;
    for(const std::string_view name:{"MenuItem","MenuMask","MenuCollect"}) {
        Memory m;MM3D::InventoryShadow::Hook shadow;Hook inv;
        const bool gear=name=="MenuCollect",masks=name=="MenuMask";
        enabled=true;MM3D::GearMenu::enabled=true;
        inv.gear=gear;inv.gear_horizontal=gear;inv.inventory_page=!gear;inv.frame_bar=true;
        inv.panel=m.Layout(name.data());inv.routed={inv.panel};
        inv.background=inv.routed_background=m.Layout("CommonBottomBg");
        const U32 all=m.Widget("all"),grid=m.Widget(gear?"left_base_g":masks?"mask_panel_g":"item_panel_g");
        const U32 slots=m.Widget(gear?"right_base_g":"right_item_set_l");
        m.Children(inv.panel+8,{all});m.Children(all,{grid,slots});
        const auto f=[&](U32 at,float v){m.words[at]=std::bit_cast<U32>(v);};
        const auto get=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
        const auto geometry=[&](U32 node,float w,float h) {
            const auto geo=m.Alloc(0x7c);m.words[node+0x28]=geo;m.words[geo+4]=6;
            f(geo+0x20,w);f(geo+0x24,h);f(node+0x134,.8f);
        };
        if(gear) {
            const auto main=m.Widget("left_base_pane",10,50),bar=m.Widget("right_base_pane",20,38);
            m.Children(grid,{main});m.Children(slots,{bar});geometry(main,60,40);geometry(bar,8,40);
            f(bar+0xe0,0);f(bar+0xe4,1);f(bar+0xf0,-1);f(bar+0xf4,0);
        } else {
            const auto a=m.Widget(masks?"mask_panel_pane00":"item_panel_pane00",10,50);
            const auto b=m.Widget(masks?"mask_panel_pane01":"item_panel_pane01",40,50);
            m.Children(grid,{a,b});geometry(a,30,40);geometry(b,30,40);
            const auto strip=m.Layout("ItemIconSet2"),group=m.Widget("all");
            m.words[slots+0x20]=strip;m.Children(strip+8,{group});
            const auto left=m.Widget("panel_base_r0",20,38),right=m.Widget("panel_base_r1",40,38);
            m.Children(group,{left,right});
            for(auto n:{left,right}) {
                geometry(n,8,20);f(n+0xe0,0);f(n+0xe4,1);f(n+0xf0,-1);f(n+0xf4,0);
            }
        }
        const auto groups=m.Alloc(4),entries=m.Alloc(21*4),record=m.Alloc(0x60);
        m.words[0x13ace8]=0x7cdc9c;m.words[0x7cdc9c+0x28]=groups;m.words[0x7cdc9c+0x2c]=entries;
        m.words[groups]=21;m.words[entries+14*4]=record;m.words[record+4]=14u<<16;
        for(unsigned id:{15u,20u}) {
            const auto atlas=m.Alloc(0x60);m.words[entries+4*id]=atlas;m.words[atlas+4]=id<<16;
        }
        f(all+0x134,.8f);
        // Submit the actual backdrop path with translated and scaled native panes.
        const auto lower=m.Brown(inv.background);
        const auto upper=VisiblePath(m,inv.background+8,{"all","common_bottom_bg_pane0"});
        geometry(upper,160,240);geometry(lower,160,240);f(lower+0xec,160);
        inv.frame_background={4,55,.25f};inv.pass=inv.background_pass;
        const auto sp=(m.Alloc(0x8008)+0x8008)&~7u;
        const auto original=m.words;
        for(int i=0;i<2;++i){inv.Begin(m,inv.background);inv.End(m);}
        assert(m.words==original);
        inv.pass=3;
        Tabs::Hook tabs;
        std::array<U32,3> faces{};
        const bool saved_buttons=buttons_enabled.exchange(true);
        std::array<ButtonPose,3> old_poses{};
        for(unsigned i=0;i<3;++i) {
            auto& pose=i?buttons[i]:Tabs::gear_pose;
            old_poses[i]={pose.x.load(),pose.y.load(),pose.scale.load()};
            pose.x=std::array{10.f,-24.f,-84.f}[i];pose.y=-104;pose.scale=.2f;
        }
        const auto content=tabs.Root(m,inv,inv.panel,sp,inv.panel+8,faces);
        assert(content!=inv.panel+8);
        const auto root=shadow.PauseRoot(m,inv,inv.panel,content,content,faces);
        assert(root!=content);
        const auto list=m.words.at(root+0x14),count=m.words.at(root+0x18);
        assert(m.words.at(list)==content && count>9);
        const PanelRect brown{4,-5,84,115},main{10,50,70,90},bar{20,30,60,38};
        // Each edge and corner casts once. The two-piece plates have no seam,
        // and the left shadow is truncated at X=4 without restarting its falloff.
        auto sample=[&](float x,float y) {
            unsigned hits=0;float texel=-1;
            for(unsigned i=1;i<count;++i) {
                const auto n=m.words.at(list+4*i),g=m.words.at(n+0x28);
                const float sx=get(n+0xe0),sy=get(n+0xf4),l=get(n+0xec),t=get(n+0xfc);
                const PanelRect q{l,t,l+sx,t+sy};
                assert(l>=brown.left && q.right<=brown.right && t>=brown.top && q.bottom<=brown.bottom);
                assert(!q.Intersect(main).Visible() && !q.Intersect(bar).Visible());
                assert(m.words.at(g+0x10)==record+0xc && std::abs(get(n+0x134)-.6f)<.0001f);
                if(x>=l && x<q.right && y>=t && y<q.bottom) {
                    ++hits;texel=256*(get(n+0x118)+get(n+0x110)*(x-l)/sx+get(n+0x114)*(y-t)/sy);
                }
            }
            assert(hits<=1);return texel;
        };
        for(const auto b:{main}) {
            const float x=(b.left+b.right)/2,y=(b.top+b.bottom)/2;
            for(const auto value:{sample(b.left-1,y),sample(b.right+1,y),sample(x,b.top-1),sample(x,b.bottom+1)})
                assert(std::abs(value-4.f)<.001f);
            assert(std::abs(sample(b.left-1,b.top-1)-5.5f)<.001f && sample(x,y)<0);
        }
        assert(std::abs(sample(40,bar.bottom+1)-4.f)<.001f);
        assert(sample(40,bar.top-1)<0);
        for(float x:{bar.left-1,bar.right+1}) {
            assert(std::abs(sample(x,35)-(gear?4.f:-1.f))<.001f);
            assert(std::abs(sample(x,bar.bottom+1)-(gear?5.5f:-1.f))<.001f);
        }
        for(unsigned i=0;i<faces.size();++i) {
            assert(faces[i]);
            const auto card=ReadPanelFace(m,faces[i]).box;
            const float x=(card.left+card.right)*.5f,y=(card.top+card.bottom)*.5f;
            const bool selected=i==(gear?0u:masks?1u:2u);
            assert(std::abs(card.top-(100.f-(selected?1.4f:0.f)))<.001f);
            for(float texel:{sample(x,card.top-.2f),sample(x,card.bottom+.2f),
                             sample(card.left-.2f,y),sample(card.right+.2f,y)})
                assert(std::abs(texel-4.f)<.001f);
            assert(sample(x,y)<0);
        }
        assert(std::abs(sample(4,60)-11.5f)<.001f && sample(3,60)<0);
        assert(shadow.pause_scratch.End(m)==content);
        assert(tabs.scratch.End(m)==sp && m.words==original);
        for(unsigned i=0;i<3;++i) {
            auto& pose=i?buttons[i]:Tabs::gear_pose;
            pose.x=old_poses[i].x;pose.y=old_poses[i].y;pose.scale=old_poses[i].scale;
        }
        buttons_enabled=saved_buttons;
        inv.drawn_brown_tiles={};
        assert(shadow.PauseRoot(m,inv,inv.panel,sp,inv.panel+8,{})==inv.panel+8);
        shadow.pause_scratch.End(m);assert(m.words==original);

        if (!gear)
            continue;
        const auto plate = VisiblePath(m, slots, {"right_base_pane"});
        const auto icons = std::array{m.Widget("icon_event00_l"), m.Widget("icon_event01_l"),
                                      m.Widget("icon_event02_l"), m.Widget("icon_event03_l")};
        m.Children(slots, {icons[0], icons[1], icons[2], icons[3], plate});
        const auto header = m.Layout("SubMenuTitle"), title = m.Widget("all");
        const auto base = m.Widget("menu_title_base");
        geometry(base, 400, 28);
        m.Children(header + 8, {title});
        m.Children(title, {base});
        const auto manager = m.Alloc(0x24), queue = m.Alloc(0x848);
        m.words[manager + 8] = queue;
        m.Queue(queue, {header});
        m.words[header + 0x154] = m.words[title + 0x14];
        m.words[header + 0x158] = 1;
        const bool old_horizontal = MM3D::GearMenu::horizontal.exchange(true);
        const bool old_shadow = bar_header_shadow.exchange(true);
        const float old_depth = bar_shadow_depth.exchange(6);
        const float old_opacity = bar_shadow_opacity.exchange(.5f);
        inv.frame_bar = false;
        inv.ReadHeaderTransition(m, manager);
        assert(inv.transition_header == header);
        const auto before = m.words;
        // The panel starts two pixels below the header. Keep the remaining
        // four pixels of the fade, without restarting it or shading the icons.
        assert(shadow.PauseRoot(m, inv, inv.panel, sp, inv.panel + 8, {}) != inv.panel + 8);
        const auto children = m.words.at(slots + 0x14);
        assert(m.words.at(slots + 0x18) == 6 && m.words.at(children + 20) == plate);
        for (unsigned i = 0; i < icons.size(); ++i)
            assert(m.words.at(children + i * 4) == icons[i]);
        const auto fade = m.words.at(children + 16);
        assert(get(fade + 0xec) == 20 && get(fade + 0xe0) == 40);
        assert(get(fade + 0xfc) == 30 && get(fade + 0xf4) == 4);
        assert(get(fade + 0x118) * 256 == 6.5f && get(fade + 0x114) * 256 == 8);
        assert(get(fade + 0x134) == .4f);
        assert(shadow.pause_scratch.End(m) == sp && m.words == before);
        const auto no_fade = [&] {
            assert(shadow.PauseRoot(m, inv, inv.panel, sp, inv.panel + 8, {}) == inv.panel + 8);
            assert(!shadow.pause_scratch.End(m) && m.words == before);
        };
        bar_header_shadow = false;
        no_fade();
        bar_header_shadow = true;
        inv.gear_horizontal = false;
        no_fade();
        inv.gear_horizontal = true;
        bar_shadow_depth = 2;
        no_fade();
        bar_header_shadow = old_shadow;
        bar_shadow_depth = old_depth;
        bar_shadow_opacity = old_opacity;
        MM3D::GearMenu::horizontal = old_horizontal;
    }
}
void ExpandedPanelShadowChecks() {
    namespace S=MM3D::InventoryShadow;namespace P=MM3D::NativeItemPresent;
    for(const char* name:{"MenuItemPresen","MenuMaskPresen"})
    for(bool horizontal:{false,true})for(float scale:{.5f,1.f,1.5f})for(float fade:{0.f,.4f,1.f}) {
        Memory m;S::Hook shadow;Hook inventory;P::Hook present;
        auto panel=m.Layout(name);inventory.panel=present.panel=panel;inventory.pass=present.pass=3;
        inventory.routed=present.routed={panel};
        const bool giving_masks=std::string_view(name)=="MenuMaskPresen";
        present.mask_menu=giving_masks;
        constexpr unsigned count=3;
        const char* names[3]={giving_masks?"mask_panel_pane00":"item_panel_pane00",
                             giving_masks?"mask_panel_pane01":"item_panel_pane01",giving_masks?"mask_panel_pane02":"right_base_pane"};
        std::vector<U32> panes;std::array<float,3> left{},bottom{},width{};
        const auto f=[&](U32 at,float v){m.words[at]=std::bit_cast<U32>(v);};
        const auto get=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
        for(unsigned i=0;i<count;++i) {
            const bool strip=!giving_masks&&i==2;
            auto node=m.Widget(names[i],20.f+30*i,40.f+20*i),geo=m.Alloc(0x7c);panes.push_back(node);
            m.words[node+0x28]=geo;m.words[geo+4]=6;
            f(node+0x134,fade);f(node+0xe0,scale);f(node+0xf4,scale);
            f(geo+0x14,2);f(geo+0x18,3);f(geo+0x20,strip?56:120);f(geo+0x24,strip?200:96);
            left[i]=20+30*i+2*scale;bottom[i]=40+20*i+(strip?203:99)*scale;width[i]=(strip?56:120)*scale;
            if(strip&&horizontal) {
                f(node+0xe0,0);f(node+0xe4,scale);f(node+0xf0,-scale);f(node+0xf4,0);
                left[i]=20+30*i+3*scale;bottom[i]=40+20*i-2*scale;width[i]=200*scale;
            }
        }
        auto all=m.Widget("all");m.Children(panel+8,{all});m.Children(all,panes);
        const auto sp=(m.Alloc(0x19000)+0x19000)&~7u;const auto before=m.words;
        auto root=shadow.GiveRoot(m,inventory,panel,sp,&present);
        {
            if(fade==0){assert(root==panel+8);shadow.scratch.End(m);assert(m.words==before);continue;}
            assert(root!=panel+8);
            const unsigned children=m.words[root+0x18];assert(children>24&&children<=97);
            if(giving_masks)assert(children==97); // One finely sampled halo for the whole panel.
            assert(m.words[root+0x140+4*(children-1)]==panel+8);
            const unsigned per_panel=(children-1)/(giving_masks?1:2);
            for(unsigned i=0;i<children-1;++i) {
                const auto n=m.words[root+0x140+4*i],g=m.words[n+0x28];
                const unsigned part=i<per_panel?0:2;
                const float l=giving_masks?std::min({left[0],left[1],left[2]}):part?left[2]:std::min(left[0],left[1]);
                const float r=giving_masks?std::max({left[0]+width[0],left[1]+width[1],left[2]+width[2]}):part?left[2]+width[2]:std::max(left[0]+width[0],left[1]+width[1]);
                const float actual_top=part? (horizontal?bottom[2]-56*scale:80+3*scale):40+3*scale;
                const float bottom_edge=giving_masks?std::max({bottom[0],bottom[1],bottom[2]}):part?bottom[2]:std::max(bottom[0],bottom[1]);
                const float x=get(n+0xec),y=get(n+0xfc),w=get(g+0x20),h=get(g+0x24);
                assert(w>0&&h>0&&get(n+0x134)>0&&get(n+0x134)<=fade*(giving_masks?.6f:.38f));
                assert(x+w<=l+.001f||x>=r-.001f||y+h<=actual_top+.001f||y>=bottom_edge-.001f);
            }
            if(giving_masks) {
                for(unsigned ring=0;ring<24;++ring) {
                    const auto child=[&](unsigned edge){return m.words[root+0x140+4*(ring*4+edge)];};
                    const auto l=child(0),r=child(1),t=child(2),b=child(3);
                    const auto lg=m.words[l+0x28],rg=m.words[r+0x28],tg=m.words[t+0x28],bg=m.words[b+0x28];
                    const float a=get(l+0x134);
                    assert(a==get(r+0x134)&&a==get(t+0x134)&&a==get(b+0x134));
                    if(ring)assert(a<get(m.words[root+0x140+4*((ring-1)*4)]+0x134));
                    assert(std::abs(get(t+0xfc)+get(tg+0x24)-get(l+0xfc))<.0001f);
                    assert(std::abs(get(l+0xfc)+get(lg+0x24)-get(b+0xfc))<.0001f);
                    assert(get(t+0xec)==get(l+0xec)&&get(b+0xec)==get(l+0xec));
                    assert(std::abs(get(tg+0x20)-(get(r+0xec)+get(rg+0x20)-get(l+0xec)))<.0001f);
                    assert(get(tg+0x20)==get(bg+0x20));
                }
            }
        }
        assert(shadow.scratch.End(m)==sp&&m.words==before);
        // Routing and material guards fail without touching guest memory.
        inventory.routed.clear();present.routed.clear();
        assert(shadow.GiveRoot(m,inventory,panel,sp,&present)==panel+8);shadow.scratch.End(m);assert(m.words==before);
        inventory.routed=present.routed={panel};m.words[m.words[panes[0]+0x28]+4]=5;
        const auto invalid=m.words;assert(shadow.GiveRoot(m,inventory,panel,sp,&present)==panel+8);
        shadow.scratch.End(m);assert(m.words==invalid);
    }
}
void NotebookMixedRowsChecks() {
    // Recycled slots without an authored X track must leave with the active
    // exit animation at every list size, even if only the spare slot is bound.
    for(unsigned count=1;count<=9;++count) {
        Memory m;MM3D::NotebookRows::Hook rows;Hook helper;
        const U32 up=m.Layout("UpQuestlist"),owner=m.Alloc(0x800),players=m.Alloc(4);
        const U32 player=m.Alloc(0x18),animation=m.Alloc(0x18);
        rows.layout=up;rows.observed_owner=owner;rows.full_nine=true;
        m.Write(owner+0x70,count<<24);m.Write(up+0x14c,players);m.Write(up+0x150,1);
        m.Write(players,player);m.Write(player+0xc,animation);m.Write(player+0x10,std::bit_cast<U32>(11.f));
        m.Write(animation+8,m.String("out_up_questlist_anim"));
        for(unsigned i=0;i<9;++i) {
            const U32 slot=m.Widget("slot",212,51+38.f*i);
            rows.anchors[i]=slot;rows.positions[i]=i;
            if(i>=9-count)m.Write(slot+0x20,m.Layout("QuestPlate"));
        }
        std::vector<Hook::Write> writes;
        assert(rows.Expand(m,up,helper,writes));for(auto w:writes)m.Write(w.address,w.after);
        for(unsigned i=9-count;i<9;++i)
            assert(std::bit_cast<float>(m.words.at(rows.anchors[i]+0xec))==-176.f);
    }
    // Category headings consume the same vertical space as selectable events.
    for(unsigned total:{9u,10u,20u})for(int start:{-2,0,int(total)-7}) {
        Memory m;MM3D::NotebookRows::Hook hook;Hook helper;
        auto owner=m.Alloc(0x800),layout=m.Layout("UpQuestlist");
        m.words[owner+0x34]=layout;m.words[owner+0x70]=total<<24;
        constexpr std::array<unsigned,9> order{7,5,3,1,0,2,4,6,8};
        std::array<U32,9> anchors{};
        for(unsigned i=0;i<9;++i) {
            anchors[i]=m.Widget("slot",212,51+38.f*i);
            m.words[anchors[i]+0x134]=std::bit_cast<U32>(1.f);
            m.words[owner+0x138+4*order[i]]=anchors[i];
        }
        const int first=std::clamp(start,0,int(total)-9);
        // Visit both ends and reverse direction without rebuilding the window.
        for(int selected:{first+1,first+7,first+8,first+7,first+1}) {
            m.words[owner+0x254]=(unsigned(selected)<<8)|unsigned(start&255);
            hook.Enter(m,owner);hook.Leave(m);
            for(unsigned i=0;i<9;++i) {
                const int rank=start+hook.positions[i]-first;
                m.words[anchors[i]+0x20]=m.Layout(rank==0||rank==2||rank==5?"Category":"QuestPlate");
            }
            auto cursor=m.Layout("CursorQuestPlate",212,89);
            const auto before=m.words;
            std::vector<Hook::Write> writes;
            assert(hook.Expand(m,layout,helper,writes));
            for(auto w:writes)m.Write(w.address,w.after);
            unsigned visible=0;float selected_y=-1;
            for(unsigned i=0;i<9;++i)if(m.words[anchors[i]+0xd4]&1) {
                ++visible;const float y=std::bit_cast<float>(m.words[anchors[i]+0xfc]);
                assert(y>=51&&y<=317);
                if(start+hook.positions[i]==selected)selected_y=y;
            }
            assert(visible==8&&selected_y>=51&&selected_y<=317);
            for(unsigned i=0;i<9;++i)if(start+hook.positions[i]==first) {
                assert(bool(m.words[anchors[i]+0xd4]&1)==(selected!=first+8));
                if(selected==first+1)
                    assert(std::bit_cast<float>(m.words[anchors[i]+0xfc])==51.f);
            }
            for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
            assert(m.words==before);writes.clear();
            assert(hook.Expand(m,cursor,helper,writes));
            for(auto w:writes)m.Write(w.address,w.after);
            assert(std::bit_cast<float>(m.words[cursor+8+0xfc])==selected_y);
            for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
            assert(m.words==before);
        }
    }
}
// Drive the actual auxiliary/primary bind entry points. The extra caption must
// survive recycling its source plate, and the draw must restore every stack word.
void NotebookExtendedRowsChecks() {
    using Rows=MM3D::NotebookRows::Hook;
    for(int start:{-2,0,1,3,9}) {
        Memory m;Rows rows;Hook helper;std::array<U32,16> regs{};
        U32 owner=m.Alloc(0x800),layout=m.Layout("UpQuestlist");
        U32 sp=(m.Alloc(0x10000)+0xc000)&~7u,s0=0;
        const unsigned total=start==0||start==1?10:16;
        constexpr std::array<unsigned,9> order{7,5,3,1,0,2,4,6,8};
        std::array<U32,9> slots{},plates{};
        const int first=std::clamp(start,0,int(total)-9);
        const bool extra_first=first==int(total)-9;
        const U32 state=(U32(first+2)<<8)|U32(start&255);
        m.Write(owner+0x34,layout);m.Write(owner+0x254,state);m.Write(owner+0x70,total<<24);
        for(unsigned i=0;i<9;++i) {
            slots[i]=m.Widget("slot",212,51+i*38);plates[i]=m.Layout("QuestPlate");
            m.Write(owner+0x138+4*order[i],slots[i]);m.Write(owner+0x7c+4*i,plates[i]);
            m.Write(plates[i]+0x178,0x100+i);m.Write(slots[i]+0x20,plates[i]);
            for(U32 node:{slots[i],plates[i]+8})m.Write(node+0x134,std::bit_cast<U32>(1.f));
        }
        regs[0]=owner;regs[13]=sp;
        MM3D::NotebookRows::show_tenth_row=false;
        rows.Bind(m,regs,true);
        const U32 header=m.Layout("QuestCategoryPlate"),header_geo=m.Alloc(0x7c);
        m.Write(header+8+0x28,header_geo);m.Write(header_geo+4,6);
        m.Write(header+8+0x134,std::bit_cast<U32>(1.f));
        if(first>0) {
            assert(rows.phase==Rows::BindPhase::Binding && (m.words[owner+0x254]&255)==unsigned(first-1));
            m.Write(slots[0]+0x20,header);
            rows.FinishBind(m,regs,s0);assert(regs[15]==0x161ae8);
            rows.FinishBind(m,regs,s0);assert(regs[15]==MM3D::NotebookRows::EnterPC);
            m.Write(slots[0]+0x20,plates[0]);rows.Bind(m,regs,true);
        }
        assert(rows.phase==Rows::BindPhase::Idle && rows.full_nine && rows.extra_art.words.empty());
        rows.Leave(m);
        std::vector<Hook::Write> nine;
        assert(rows.Expand(m,layout,helper,nine));
        for(auto w:nine)m.Write(w.address,w.after);
        for(unsigned i=0;i<9;++i) {
            assert(m.words[slots[i]+0xd4]&1);
            const int rank=start+rows.positions[i]-first;
            assert(std::bit_cast<float>(m.words[slots[i]+0xfc])==51+38*rank);
        }
        for(auto it=nine.rbegin();it!=nine.rend();++it)m.Write(it->address,it->before);
        const U32 players=m.Alloc(4),player=m.Alloc(0x18),animation=m.Alloc(0x18);
        m.Write(layout+0x14c,players);m.Write(layout+0x150,1);
        m.Write(players,player);m.Write(player+0xc,animation);
        for(const char* name:{"in_up_questlist_anim","out_up_questlist_anim","out_update_anim","in_update_anim","idle"}) {
            const bool update=std::string_view(name).ends_with("_update_anim");
            rows.updating_events=update;
            for(auto plate:plates)m.Write(plate+8+0x134,std::bit_cast<U32>(update?.5f:1.f));
            m.Write(animation+8,m.String(name));m.Write(player+0x10,std::bit_cast<U32>(2.5f));
            const auto before=m.words;
            nine.clear();assert(rows.Expand(m,layout,helper,nine));
            for(auto w:nine)m.Write(w.address,w.after);
            MM3D::NotebookPrompt::Hook scratch;scratch.frames.emplace_back();
            const U32 root=rows.DrawExtra(m,scratch.frames.back(),layout+8,sp,1);
            if(first>0 && (update || std::string_view(name)=="out_up_questlist_anim")) {
                assert(root!=layout+8);
                const U32 pane=m.words[m.words[root+0x14]+4];
                const U32 neighbor=m.words[rows.exit_reference+0x20]+8;
                const auto f=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
                assert(std::abs(f(pane+0xec)-(f(neighbor+0xec)-(update?0.f:388.f/6)))<.001f);
                assert(f(pane+0x134)==f(neighbor+0x134));
                assert(f(pane+0xfc)==f(neighbor+0xfc)-38);
            } else assert(root==layout+8);
            scratch.End(m);
            for(auto it=nine.rbegin();it!=nine.rend();++it)m.Write(it->address,it->before);
            assert(before==m.words);
        }
        m.Write(layout+0x150,0);
        MM3D::NotebookRows::show_tenth_row=true;
        rows.Bind(m,regs,true);
        const U32 index=extra_first?first-1:first+9;
        assert((m.words[owner+0x254]&255)==index && m.words[owner+0x70]>>24==index+1);
        auto geom=m.Alloc(0x30c),glyph=m.Alloc(60);
        m.Write(plates[0]+8+0x28,geom);m.Write(geom+4,3);m.Write(geom+0x2fc,glyph);
        m.Write(geom+0x300,1);m.Write(geom+0x304,64);m.Write(geom+0x308,1);
        m.Write(glyph,0x12345000+index);
        const U32 color=m.Widget("category_color_sheet_pane"),sheet=m.Alloc(0x7c);
        m.Write(color+0x28,sheet);m.Write(sheet+4,4);m.Write(color+0x134,std::bit_cast<U32>(1.f));
        m.Write(sheet+0x18,std::bit_cast<U32>(-19.f));m.Write(sheet+0x24,std::bit_cast<U32>(38.f));
        m.Children(plates[0]+8,{color});
        const U32 members=m.Alloc(8),attachments=m.Alloc(4);
        m.Write(plates[0]+0x154,members);m.Write(plates[0]+0x158,2);
        m.Write(members,plates[0]+8);m.Write(members+4,color);
        m.Write(layout+0x154,attachments);m.Write(layout+0x158,1);m.Write(attachments,slots[0]);
        rows.FinishBind(m,regs,s0);assert(regs[15]==0x161ae8);
        rows.FinishBind(m,regs,s0);
        const bool predecessor=first>int(extra_first);
        if(predecessor) {
            assert(regs[15]==MM3D::NotebookRows::EnterPC+4);
            assert((m.words[owner+0x254]&255)==unsigned(first-int(extra_first)-1));
            m.Write(slots[0]+0x20,header);rows.FinishBind(m,regs,s0);
            assert(regs[15]==0x161ae8);rows.FinishBind(m,regs,s0);
            m.Write(slots[0]+0x20,plates[0]);
        }
        assert(regs[15]==MM3D::NotebookRows::EnterPC);
        assert(m.words[owner+0x254]==state && m.words[owner+0x70]==total<<24 && !m.words[sp+60]);
        m.Write(glyph,0xdeadbeef); // Native primary bind recycles this glyph buffer.
        rows.Bind(m,regs,true);rows.FinishBind(m,regs,s0);rows.Leave(m);
        assert(regs[13]==sp+68 && m.words[owner+0x254]==state);
        std::vector<Hook::Write> writes;
        assert(rows.Expand(m,layout,helper,writes));for(auto w:writes)m.Write(w.address,w.after);
        for(unsigned i=0;i<9;++i) {
            assert(m.words[slots[i]+0xd4]&1);
            const int rank=start+rows.positions[i]-first+extra_first;
            assert(std::bit_cast<float>(m.words[slots[i]+0xfc])==51+38*rank);
        }
        // The cached plate gets the first or last rank, including when native
        // buffer slots have already snapped to rest during the entrance.
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
        m.Write(layout+0x14c,players);m.Write(layout+0x150,1);
        m.Write(players,player);m.Write(player+0xc,animation);
        // Category fades must coexist with the extra row on either end.
        for (bool update : {true, false}) {
            rows.updating_events = update;
            m.Write(animation+8, m.String(update ? "out_update_anim" : "idle"));
            const auto before = m.words;
            writes.clear();
            assert(rows.Expand(m, layout, helper, writes));
            for (auto w : writes) m.Write(w.address, w.after);
            MM3D::NotebookPrompt::Hook scratch;
            scratch.frames.emplace_back();
            const U32 root = rows.DrawExtra(m, scratch.frames.back(), layout+8, sp, 1.f);
            const U32 inner = m.words[m.words[root+0x14]];
            assert(root != layout+8 && (inner != layout+8) == (update && predecessor));
            if (update && predecessor) {
                const U32 above = m.words[m.words[inner+0x14]+4];
                const U32 neighbor = m.words[rows.exit_reference+0x20]+8;
                const auto y = [&](U32 pane){ return std::bit_cast<float>(m.words.at(pane+0xfc)); };
                assert(y(above) == y(neighbor)-38*(1+int(extra_first)));
                assert(m.words.at(above+0xec) == m.words.at(neighbor+0xec));
            }
            assert(scratch.End(m) == sp);
            for (auto i=writes.rbegin(); i!=writes.rend(); ++i) m.Write(i->address, i->before);
            assert(before == m.words);
        }
        for(bool opening:{false,true}) {
            m.Write(animation+8,m.String(opening?"in_up_questlist_anim":"out_up_questlist_anim"));
            const float frame=extra_first?(opening?1.5f:3.5f):9.f;
            m.Write(player+0x10,std::bit_cast<U32>(frame));
            const auto before=m.words;
            writes.clear();assert(rows.Expand(m,layout,helper,writes));
            for(auto w:writes)m.Write(w.address,w.after);
            const auto x=[&](unsigned rank) {
                const unsigned above=unsigned(predecessor && !opening);
                const float delay=opening?8.f*rank/9.f:2.f+6.f*(rank+above)/(9.f+above);
                const float t=std::clamp((frame-delay)/3.f,0.f,1.f);
                return -388.f*(opening?1.f-t:t);
            };
            for(unsigned i=0;i<9;++i) {
                const unsigned rank=start+rows.positions[i]-first+extra_first;
                assert(std::abs(std::bit_cast<float>(m.words[slots[i]+0xec])-212.f-x(rank))<.001f);
            }
            MM3D::NotebookPrompt::Hook scratch;scratch.frames.emplace_back();
            const auto root=rows.DrawExtra(m,scratch.frames.back(),layout+8,sp,1.f);
            const U32 caption=m.words[m.words[root+0x14]+4];
            assert(std::abs(std::bit_cast<float>(m.words[caption+0xec])-x(extra_first?0:9))<.001f);
            assert(scratch.End(m)==sp);
            for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
            assert(m.words==before);
        }
        m.Write(layout+0x150,0);writes.clear();
        assert(rows.Expand(m,layout,helper,writes));for(auto w:writes)m.Write(w.address,w.after);
        // Place the reference at a scaled list position with room below it.
        const U32 ref_plate=m.words[rows.reference+0x20];
        m.Write(ref_plate+8+0xfc,std::bit_cast<U32>(100.4f));
        m.Write(rows.reference+0xfc,std::bit_cast<U32>(100.f));
        const auto before=m.words;
        MM3D::NativeNotebook::Hook notebook;notebook.pass=2;
        for (bool hide:{false,true,false}) {
            MM3D::NotebookRows::hide_event_colors=hide;
            for (U32 submitted:{layout,plates[0]}) {
                notebook.Begin(m,submitted);
                assert(bool(m.words[color+0xd4]&1)==!hide && (m.words[plates[0]+8+0xd4]&1));
                notebook.End(m);assert(m.words==before);
            }
            MM3D::NotebookPrompt::Hook scratch;scratch.frames.emplace_back();
            MM3D::NotebookRows::extend_last_event_color=true;
            auto root=rows.DrawExtra(m,scratch.frames.back(),layout+8,sp,1.f);
            assert(root<sp && root!=layout+8 && m.words[root+0x18]==3);
            const U32 children=m.words[root+0x14],caption=m.words[children+4],bg=m.words[children+8];
            assert(bool(m.words[bg+0xd4]&1)==!hide && (m.words[caption+0xd4]&1));
            assert(m.words[m.words[m.words[caption+0x28]+0x2fc]]==0x12345000+index);
            const float sy=std::bit_cast<float>(m.words[bg+0xf4]),ty=std::bit_cast<float>(m.words[bg+0xfc]);
            if (total==10 && !extra_first && !hide) assert(std::abs(ty+19*sy-240)<.001f);
            else {
                const float top=ty-19*sy,bottom=ty+19*sy;
                if (extra_first) assert(std::abs(bottom-81)<.0001f && std::abs(top-43)<.001f);
                else assert(std::abs(top-119)<.0001f && std::abs(bottom-157)<.001f);
            }
            assert(scratch.End(m)==sp && m.words==before);
            MM3D::NotebookRows::fade_last_event_color=true;
            scratch.frames.emplace_back();
            const U32 faded=rows.DrawExtra(m,scratch.frames.back(),layout+8,sp,1.f);
            if (total==10 && !extra_first && !hide) {
                const U32 children=m.words[faded+0x14],cached=m.words[children],strip=m.words[children+4];
                assert(faded<cached && cached<sp && m.words[cached+0x18]==3);
                const U32 cached_sheet=m.words[m.words[cached+0x14]+8];
                const U32 solid=m.words[cached_sheet+0x28],fade_geo=m.words[strip+0x28];
                assert(m.words[m.words[cached_sheet+0x14]]==strip);
                const auto f=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
                assert(f(solid+0x18)+f(solid+0x24)==f(fade_geo+0x18));
                assert(std::abs(f(fade_geo+0x24)*f(strip+0xf4)-19.f)<.1f);
            } else assert(m.words[faded+0x18]==3);
            assert(scratch.End(m)==sp && m.words==before);
            MM3D::NotebookRows::fade_last_event_color=false;
            MM3D::NotebookRows::extend_last_event_color=false;
        }
    }
}
void NotebookLastColorChecks() {
    namespace Rows=MM3D::NotebookRows;
    Memory m; MM3D::NativeNotebook::Hook h;
    const U32 owner=m.Alloc(0x800),up=m.Layout("UpQuestlist");
    h.notebook_owner=owner;h.active=true;h.pass=2;
    h.frame[0]={12,6,.7f};h.list={up};h.row_window.layout=up;h.row_window.observed_owner=owner;
    m.Write(owner+0x34,up);
    std::vector<U32> slots,plates,sheets;
    const auto number=[](float x){return std::bit_cast<U32>(x);};
    for (unsigned i=0;i<9;++i) {
        const float y=51.f+38.f*i;
        const U32 slot=m.Widget("slot",212,y);slots.push_back(slot);
        h.row_window.anchors[i]=slot;m.Write(owner+0x138+i*4,slot);
        if (i>=3) continue;
        const U32 plate=m.Layout(i?"QuestPlate":"QuestCategoryPlate",212,y);
        plates.push_back(plate);m.Write(slot+0x20,plate);h.list.push_back(plate);
        const U32 pane=m.Widget("category_color_sheet_pane",212,y),geo=m.Alloc(0x7c);
        m.Write(pane+0x28,geo);m.Write(geo+4,4);m.Write(geo+0x18,number(-19));m.Write(geo+0x24,number(38));
        m.Write(geo+0x14,number(-190.f));m.Write(geo+0x20,number(380.f));
        m.Children(plate+8,{pane});sheets.push_back(pane);
        m.Write(plate+0x154,m.words[plate+8+0x14]);m.Write(plate+0x158,1);
    }
    m.Children(up+8,slots);
    m.Write(up+0x154,m.words[up+8+0x14]);m.Write(up+0x158,9);
    const U32 sp=m.Alloc(0x4000)+0x4000;
    const U32 sheet=sheets.back(),geometry=m.words[sheet+0x28];
    m.Write(sheet+0xfc,number(127.55f)); // A recycled pane is offset from its row anchor.
    m.Write(sheet+0x134,number(.75f));m.Write(geometry+0xc,0x100);
    for (unsigned i=0;i<4;++i) m.Write(geometry+0x3c+4*i,number(float(i+1)/5));
    for (bool expanded:{true,false}) for (unsigned total:{3,12}) for (bool hide:{false,true}) {
        Rows::enabled=expanded;
        if (!expanded) h.row_window.layout=0;
        m.Write(owner+0x70,total<<24);
        Rows::hide_event_colors=hide;
        for (U32 layout:{up,plates[1],plates[2]}) {
            const auto before=m.words;
            Rows::extend_last_event_color=false;h.Begin(m,layout);
            if (expanded && !hide && layout==up) {
                const auto read=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
                const float upper_end=read(sheets[1]+0xfc)+19*read(sheets[1]+0xf4);
                const float lower_start=read(sheet+0xfc)-19*read(sheet+0xf4);
                assert(std::abs(upper_end-lower_start)<.0001f && std::abs(upper_end-std::round(upper_end))<.0001f);
            }
            const auto normal=m.words;h.End(m);assert(m.words==before);
            Rows::extend_last_event_color=true;h.Begin(m,layout);
            auto expected=normal;
            if (total==3 && !hide && layout!=plates[1]) {
                const U32 pane=sheets.back();
                const float top=std::bit_cast<float>(normal.at(pane+0xfc))-19*std::bit_cast<float>(normal.at(pane+0xf4));
                const float sy=std::bit_cast<float>(m.words[pane+0xf4]),ty=std::bit_cast<float>(m.words[pane+0xfc]);
                assert(std::abs(ty-19*sy-top)<.001f && std::abs(ty+19*sy-240)<.001f);
                expected[pane+0xf4]=number(sy);expected[pane+0xfc]=number(ty);
            }
            assert(expected==m.words);h.End(m);assert(m.words==before);
            Rows::fade_last_event_color=true;
            for (float length:{0.f,.5f,4.f}) {
                Rows::event_fade_rows=length;
                h.Begin(m,layout);assert(m.words==normal);
                const U32 root=h.PromptRoot(m,layout,sp);
                if (length>0 && total==3 && !hide && layout!=plates[1]) {
                    const U32 children=m.words[root+0x14],solid_node=sheet,strip=m.words[children+4];
                    const U32 solid=m.words[solid_node+0x28],g=m.words[strip+0x28];
                    assert(root<sp && m.words[children]==layout+8 && m.words[root+0x18]==1);
                    const auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
                    assert(m.words[m.words[sheet+0x14]]==strip);
                    for(U32 field:{0xe0u,0xecu,0xf4u,0xfcu,0x134u}) {
                        assert(m.words[solid_node+field]==normal.at(sheet+field));
                        assert(m.words[strip+field]==normal.at(sheet+field));
                    }
                    assert(f(solid+0x14)==f(g+0x14) && f(solid+0x20)==f(g+0x20));
                    assert(f(solid+0x18)+f(solid+0x24)==f(g+0x18));
                    const float end=f(strip+0xfc)+f(strip+0xf4)*(f(g+0x18)+f(g+0x24));
                    assert(std::abs(end-std::min(f(strip+0xfc)+(19+38*length)*f(strip+0xf4),240.f))<.001f);
                    assert(m.words[solid+0xc]==m.words[geometry+0xc] && !(m.words[g+0xc]&0xffff00));
                    for(unsigned i=0;i<16;++i)
                        assert(m.words[g+0x3c+4*i]==((i==11 || i==15)?0:m.words[geometry+0x3c+4*(i%4)]));
                    assert(h.prompt_hook.End(m)==sp);
                } else {
                    assert(root==layout+8 && !h.prompt_hook.End(m));
                }
                assert(m.words==normal);h.End(m);assert(m.words==before);
            }
            Rows::fade_last_event_color=false;Rows::event_fade_rows=.5f;
        }
    }
    Rows::enabled=true;Rows::hide_event_colors=false;Rows::extend_last_event_color=false;
    // A scrolled nine-row window ends at 238.75 at this list pose. It is
    // the last visible event, even though more events exist in the notebook.
    h.row_window.layout=up;h.row_window.full_nine=true;
    h.frame[0]={0,5,.625f};m.Write(owner+0x70,30u<<24);m.Write(owner+0x254,4|(9u<<8));
    for(unsigned i=3;i<9;++i) {
        const float y=51.f+38.f*i;
        const U32 row=m.Layout("QuestPlate",212,y),pane=m.Widget(Rows::EventColorPane,212,y);
        m.Children(row+8,{pane});m.Write(row+0x154,m.words[row+8+0x14]);m.Write(row+0x158,1);
        m.Write(pane+0x28,geometry);m.Write(slots[i]+0x20,row);
        h.list.push_back(row);plates.push_back(row);sheets.push_back(pane);
    }
    for(bool fade:{false,true})for(U32 submitted:{up,plates.back()}) {
        Rows::fade_last_event_color=fade;
        const auto before=m.words;
        h.Begin(m,submitted);
        const auto f=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
        const U32 backing=sheets.back();
        assert(std::abs(f(backing+0xfc)+19*f(backing+0xf4)-240.f)<.001f);
        assert(std::abs(f(backing+0xfc)-19*f(backing+0xf4)-(5+336*.625f))<.001f);
        assert(std::abs(f(plates.back()+8+0xfc)-(5+355*.625f))<.001f);
        assert(m.words[geometry+0x3c]==before.at(geometry+0x3c));
        h.End(m);assert(m.words==before);
    }
    Rows::fade_last_event_color=false;
}
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
void NotebookReplayChecks() {
    namespace Rows = MM3D::NotebookRows;
    Memory m;
    Rows::Hook rows;
    const U32 owner = m.Alloc(0x800), sp = m.Alloc(128);
    rows.observed_owner = owner;
    rows.layout = m.Layout("UpQuestlist");
    m.Write(owner + 0x34, rows.layout);
    m.Write(owner + 0x70, 14u << 24);
    m.Write(owner + 0x254, 0x703); // row seven selected, window starts at three
    const auto idle = [&](long long now, bool active = true) {
        std::array<U32, 16> r{};
        r[4] = owner;
        r[13] = sp;
        const auto before = m.words;
        rows.ReplayIdle(m, r, active, now);
        assert(m.words == before && r[4] == owner && r[13] == sp);
        if (r[15] == Rows::IdleResume) {
            assert(r[14] == 0 && r[0] == 0);
            return -1;
        }
        assert(r[15] == Rows::EnterPC - 8 && r[14] == Rows::IdleResume);
        assert(r[0] == owner && r[2] == 255);
        return int(r[1]);
    };
    assert(idle(1000) == -1);
    Rows::replay_until = 16000;
    assert(idle(1000, false) == -1);
    m.Write(owner + 0x254, 0x700);
    assert(idle(1000) == -1); // no row behind the banner
    m.Write(owner + 0x254, 0x703);
    m.Write(owner + 0x258, 1);
    assert(idle(1000) == -1); // still scrolling
    m.Write(owner + 0x258, 0);
    assert(idle(1000) == 1 && idle(1349) == -1 && idle(1350) == 0);
    assert(idle(1700) == 1 && idle(16000) == -1 && Rows::replay_count == 3);
    Rows::replay_until = 0;
    Rows::replay_count = 0;
    // Neither acknowledgement may run on a replay, even after the timeout.
    for (const bool replay : {true, false}) {
        const U32 caller = replay ? Rows::IdleResume : 0x5b3790;
        m.Write(sp + 100, caller);
        assert(rows.CanMark(m, sp) == !replay);
        std::array<U32, 16> r{};
        r[13] = sp + 104 - 16; // tail call after popping the binder frame
        r[15] = Rows::AcknowledgePC + 4;
        rows.Acknowledge(m, r);
        assert(r[15] == (replay ? Rows::AcknowledgePC + 4 : 0x5b4f5c));
        assert(r[14] == (replay ? 0 : Rows::AcknowledgePC + 4));
    }
    rows.phase = Rows::Hook::BindPhase::Binding;
    rows.bind_sp = sp;
    assert(!rows.CanMark(m, sp));
}
#endif

void NotebookVerticalSelectionChecks() {
    using Rows=MM3D::NotebookRows::Hook;
    Memory m;
    const U32 owner=m.Alloc(0x800),layout=m.Layout("UpQuestlist"),entries=m.Alloc(16);
    m.Write(owner+0x34,layout);m.Write(owner+0x68,entries);m.Write(owner+0x70,8u<<24);
    // Heading, event, heading, heading, event, event, heading, event.
    m.Write(entries,0x10010000);m.Write(entries+4,0);
    m.Write(entries+8,0x10051004);m.Write(entries+12,0x10070000);
    for(auto [heading,direction,dest]:std::array<std::array<unsigned,3>,4>{{
            {2,2,4},{3,1,1},{6,2,7},{6,1,5}}}) {
        m.Write(owner+0x254,(direction<<24)|0x5a0000|(heading<<8)|0xfe);
        m.Write(owner+0x258,0xaabbcc01);
        std::array<U32,16> r{};r[0]=owner;r[14]=0x5b11f0;r[2]=0x27;r[3]=0x123400;
        assert(Rows::SyncVerticalSelection(m,r));
        assert(((m.words[owner+0x254]>>8)&255)==dest && m.words[owner+0x258]==0xaabbcc00);
        assert(r[2]==0x3f && r[3]==0);
        const auto settled=m.words;
        assert(!Rows::SyncVerticalSelection(m,r) && m.words==settled);
        r[2]=0x26;r[14]=0x5ab12c;
        assert(!Rows::SyncVerticalSelection(m,r) && m.words==settled);
    }
    // Seven visible entries: heading, Business Scrub Scramble, Deku Flower,
    // heading, Ghost, Great Fairy of Clock Town, Code. Native input has
    // already moved one index and (when scrolling) shifted the window.
    m.Write(owner+0x70,7u<<24);
    m.Write(entries,0x10010000);m.Write(entries+4,0x00001002);
    m.Write(entries+8,0x10051004);m.Write(entries+12,0x00001006);
    struct Move { unsigned index,direction,phase; int start; unsigned dest; int final_start; };
    for(const auto move:std::array<Move,7>{{
            {1,1,2,-2,1,-2},{2,2,2,-2,2,-2},{3,2,2,-2,4,-1},
            {5,2,1,0,5,0},{6,2,2,0,6,0},{5,1,2,0,5,0},{3,1,2,0,2,-1}}}) {
        const U32 upper=(move.direction<<24)|0x5a0000;
        m.Write(owner+0x254,upper|(move.index<<8)|(U32(move.start)&255));
        m.Write(owner+0x258,0xaabbcc00|move.phase);
        std::array<U32,16> r{};
        r[0]=owner;r[14]=0x5b11f0;
        r[2]=move.phase==1?0x27:0x26;r[3]=move.phase==1?0x5b121c:0;
        assert(Rows::SyncVerticalSelection(m,r));
        assert(m.words[owner+0x254]==(upper|(move.dest<<8)|(U32(move.final_start)&255)));
        assert(m.words[owner+0x258]==0xaabbcc00 && r[3]==0);
        const bool scrollbar=move.phase==1 || move.start!=move.final_start;
        assert(r[2]==(scrollbar?0x3f:0x3e));
    }
    const auto ignored=[&](unsigned index,unsigned direction,U32 phase,U32 flags,U32 caller) {
        m.Write(owner+0x254,(direction<<24)|(index<<8)|0xfe);
        m.Write(owner+0x258,phase);
        std::array<U32,16> r{};
        r[0]=owner;r[14]=caller;r[2]=flags;
        const auto regs=r;
        const auto before=m.words;
        assert(!Rows::SyncVerticalSelection(m,r) && r==regs && m.words==before);
    };
    ignored(1,1,2,0,0x5b11f0);       // Already at the first event.
    ignored(5,1,2,0xff,0x5b11f0);    // Page jump.
    ignored(5,1,2,0x26,0x5ab12c);   // Deferred native update.
    ignored(5,1,0,0x26,0x5b11f0);    // Already settled.
    ignored(7,2,2,0x26,0x5b11f0);    // Outside the list.
    m.Write(entries+12,0);
    ignored(6,2,2,0x26,0x5b11f0);    // No event following the heading.
}
void NotebookCategoryArrowChecks() {
    Memory m;
    const U32 header=m.Layout("QuestCategoryPlate"),all=m.Widget("all");
    const U32 group=m.Widget("category_plate_g"),plate=m.Widget("plate_g");
    const U32 left=m.Widget("category_plate_pane00"),middle=m.Widget("category_plate_pane01");
    m.Children(header+8,{all});m.Children(all,{group});m.Children(group,{plate});m.Children(plate,{left,middle});
    const auto section=[&](U32 node,float x,float width,float u,float uv_width) {
        U32 g=m.Alloc(0x7c);m.Write(node+0x28,g);m.Write(g+4,6);
        for(auto [at,v]:{std::pair{0x14u,x},{0x20u,width},{0x28u,u},{0x30u,uv_width}})
            m.Write(g+at,std::bit_cast<U32>(v));
        return g;
    };
    const U32 cap=section(left,-184,32,0,32.f/512),strip=section(middle,-152,304,32.f/512,0);
    auto expected=m.words;
    expected[cap+0x20]=std::bit_cast<U32>(16.f);expected[cap+0x30]=std::bit_cast<U32>(16.f/512);
    expected[strip+0x14]=std::bit_cast<U32>(-168.f);expected[strip+0x20]=std::bit_cast<U32>(320.f);
    for(int bind=0;bind<2;++bind) {
        MM3D::NotebookRows::Hook::RemoveCategoryArrow(m,header);
        assert(m.words==expected);
    }
}
void NotebookScrollbarChecks() {
    // Exercise the complete Events path, including row expansion, track
    // normalization and final screen pose. Testing Resize alone missed the
    // additional 320/296 stretch applied to Events' shorter native track.
    for(float list_scale:{.5f,.69f,1.f}) {
        Memory m;MM3D::NativeNotebook::Hook h;
        auto owner=m.Alloc(0x800),up=m.Layout("UpQuestlist"),all=m.Widget("all");
        auto attachment=m.Widget("scroll_bar_l"),bar=m.Layout("ScrollBar");
        m.Children(up+8,{all});m.words[attachment+0x20]=bar;
        m.words[owner+0x78]=bar;m.words[owner+0x70]=6u<<24;m.words[owner+0x254]=0;
        h.row_window.observed_owner=owner;h.row_window.layout=up;
        std::vector<U32> children{attachment};
        for(unsigned i=0;i<9;++i) {
            auto slot=m.Widget("slot",212,51+38.f*i);children.push_back(slot);
            h.row_window.anchors[i]=slot;
            if(i<6)m.words[slot+0x20]=m.Layout(i==0||i==2?"QuestCategoryPlate":"QuestPlate",212,51+38.f*i);
        }
        m.Children(all,children);
        auto upper=m.Widget("bb_pane00"),middle=m.Widget("bb_pane01"),lower=m.Widget("bb_pane02");
        auto top=m.Widget("bar00",388,41),strip=m.Widget("bar01",388,43),bottom=m.Widget("bar02",388,232);
        m.Children(bar+8,{upper,middle,lower,top,strip,bottom});
        const auto put=[&](U32 at,float value){m.words[at]=std::bit_cast<U32>(value);};
        for(auto pane:{upper,lower}) {
            auto geo=m.Alloc(0x40);m.words[pane+0x28]=geo;
            put(geo+0x14,384);put(geo+0x18,pane==upper?36:228);
            put(geo+0x20,16);put(geo+0x24,8);
        }
        const U32 upper_geo=m.words[upper+0x28];
        put(upper_geo+0x28,432.f/512);put(upper_geo+0x2c,64.f/128);
        put(upper_geo+0x30,16.f/512);put(upper_geo+0x34,8.f/128);
        std::array<U32,3> thumbs{};
        unsigned part=0;
        for(auto [parent,name]:{std::pair{top,"bar00_pane"},std::pair{strip,"bar01_pane"},std::pair{bottom,"bar02_pane"}}) {
            const U32 pane=m.Widget(name,388,41),geo=m.Alloc(0x40);
            m.words[pane+0x28]=geo;put(geo+0x20,8);
            m.Children(parent,{pane});thumbs[part++]=pane;
        }
        put(strip+0xf4,186);
        h.active=true;h.pass=2;h.list={up};
        h.frame[0]={-47.6f,9.6f,list_scale};h.frame[3]={-7.8f,18.6f,.6f};h.frame[8]={179.6f,0,1};
        auto before=m.words;h.Begin(m,up);
        const auto value=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
        const float first_texel=MM3D::HudSampling::active==MM3D::HudSampling::Mode::Nearest?64.f:64.5f;
        assert(value(upper_geo+0x2c)*128==first_texel);
        assert((value(upper_geo+0x2c)+value(upper_geo+0x34))*128==72.f);
        const float track_top=value(upper+0xfc)+36*value(upper+0xf4);
        const float track_bottom=value(lower+0xfc)+236*value(lower+0xf4);
        const float thumb_end=value(bottom+0xfc)-value(bottom+0xf4);
        const float track_middle_top=value(middle+0xfc)+44*value(middle+0xf4);
        const float track_middle_bottom=value(middle+0xfc)+228*value(middle+0xf4);
        assert(track_middle_top<track_top+8*value(upper+0xf4) && track_middle_top>track_top);
        assert(track_middle_bottom>track_bottom-8*value(lower+0xf4) && track_middle_bottom<track_bottom);
        assert(std::abs(track_top-40.2f)<.001f&&std::abs(track_bottom-232.2f)<.001f);
        assert(std::abs(value(top+0xfc)-43.2f)<.001f&&std::abs(thumb_end-229.2f)<.001f);
        assert(std::abs(value(top+0xf4)-.6f)<.001f&&std::abs(value(bottom+0xf4)-.6f)<.001f);
        const float x=value(upper+0xec)+384*value(upper+0xe0);
        const float right=std::floor(x+16*value(upper+0xe0));
        for(auto pane:thumbs) {
            const float left_gap=std::floor(value(pane+0xec))-std::floor(x);
            const float right_gap=right-std::floor(value(pane+0xec)+8*value(pane+0xe0));
            assert(left_gap==right_gap && left_gap>=2);
        }
        h.End(m);assert(m.words==before);

        // Follow the same row easing in both directions, at the final screen pose.
        namespace Rows=MM3D::NotebookRows;
        const bool old_smooth=Rows::smooth_scroll.exchange(true);
        const float old_seconds=Rows::scroll_seconds.exchange(.1f);
        h.notebook_owner=owner;
        h.row_window.full_nine=true;
        m.Write(owner+0x68,m.Alloc(20*4));
        m.Write(owner+0x70,20u<<24);
        for(unsigned i=6;i<9;++i)m.Write(h.row_window.anchors[i]+0x20,m.Layout("QuestPlate"));
        const auto thumb_y=[&](int first,std::int64_t now) {
            m.Write(owner+0x254,U32(first)|(U32(first+4)<<8));
            ++h.event_pass;
            h.TrackEventScroll(m,now);
            const auto saved=m.words;
            h.Begin(m,up);
            const float y=value(top+0xfc);
            h.End(m);
            assert(m.words==saved);
            return y;
        };
        const auto close=[](float a,float b){return std::abs(a-b)<.001f;};
        const float start=thumb_y(2,0);
        assert(close(thumb_y(3,10000),start));
        const float midpoint=thumb_y(3,60000),end=thumb_y(3,110000);
        assert(end>start && close(midpoint,(start+end)*.5f));
        assert(close(thumb_y(2,120000),end) && close(thumb_y(2,170000),midpoint));
        Rows::smooth_scroll=false;
        assert(close(thumb_y(2,180000),start) && close(thumb_y(3,190000),end));
        Rows::smooth_scroll=old_smooth;
        Rows::scroll_seconds=old_seconds;
    }
    for(float scale:{.6f,1.f})for(unsigned total:{3u,8u,9u,10u,20u,61u,67u})
        for(float progress:{0.f,.5f,47.f/53.f,48.f/53.f,49.f/53.f,1.f})
        for(float native_height:{1.f,40.f,186.f}) {
            Memory m;MM3D::NotebookRows::Hook hook;Hook helper;
            hook.observed_owner=m.Alloc(0x800);
            constexpr float base=17.f;
            auto bar=m.Layout("ScrollBar",0,base),track=m.Widget("bb_pane01",0,base+44*scale);
            auto lower=m.Widget("bb_pane02",0,base+228*scale),group=m.Widget("bar_g");
            auto top=m.Widget("bar00",388,base+41*scale),middle=m.Widget("bar01",388,base+43*scale);
            auto bottom=m.Widget("bar02",388,base+(46+native_height-1)*scale);
            auto strip=m.Widget("bar01_pane",388,base+43*scale);
            auto cap_pane=m.Widget("bar02_pane",388,base+(46+native_height-1)*scale);
            m.words[hook.observed_owner+0x78]=bar;
            m.Children(bar+8,{track,lower,group});m.Children(group,{top,middle,bottom});
            m.Children(middle,{strip});m.Children(bottom,{cap_pane});
            for(auto node:{bar+8,track,lower,top,middle,bottom})m.words[node+0xf4]=std::bit_cast<U32>(scale);
            m.words[middle+0xf4]=m.words[strip+0xf4]=std::bit_cast<U32>(scale*native_height);
            m.words[cap_pane+0xf4]=std::bit_cast<U32>(scale);
            const auto before=m.words;std::vector<Hook::Write> writes;
            const float coverage=float(std::min(8u,total))/float(total);
            assert(hook.Scrollbar(m,helper,writes,base+332*scale,progress,coverage));
            for(auto w:writes)m.Write(w.address,w.after);
            const auto y=[&](U32 p){return std::bit_cast<float>(m.words[p+0xfc]);};
            const float start=base+41*scale,end=base+327*scale;
            const float height=(end-start)*coverage;
            assert(std::abs(y(top)-(start+progress*((end-start)-height)))<.001f);
            // Native lower cap geometry spans local Y=-3..-1, not its anchor.
            const float cap_top=y(cap_pane)-3*scale,cap_bottom=y(cap_pane)-scale;
            assert(std::abs(cap_bottom-y(top)-height)<.001f);
            assert(y(top)>=start-.001f&&cap_bottom<=end+.001f);
            if(total<=8) {
                // Filled tracks have equal five-unit insets at both ends,
                // including the lower background cap's eight-unit height.
                assert(std::abs((base+332*scale-cap_bottom)-5*scale)<.001f);
                assert(std::abs(y(top)-(base+36*scale)-5*scale)<.001f);
            }
            // Include the captured 61-entry list's four/five/six steps from
            // the bottom. Inner joins overlap even at fractional positions;
            // the strip must stay clear of both rounded outside edges.
            assert(std::abs(y(strip)-y(top)-1.5f*scale)<.001f);
            const float strip_end=y(strip)+std::bit_cast<float>(m.words[strip+0xf4]);
            assert(std::abs(strip_end-cap_top-.5f*scale)<.001f);
            assert(y(strip)>y(top)&&strip_end<cap_bottom);
            // The real layout shader floors positions before projection.
            // Tiny floating-point errors at an exact join can lose a pixel.
            assert(std::floor(y(strip))<=std::floor(y(top)+2.f*scale));
            assert(std::floor(strip_end)>=std::floor(cap_top));
            assert(m.words[top+0xf4]==before.at(top+0xf4)&&m.words[bottom+0xf4]==before.at(bottom+0xf4));
            for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
            assert(m.words==before);
        }
}
void CutsceneFovChecks() {
    namespace C=MM3D::CameraLive;Memory m;
    auto ctx=m.Alloc(0x178),game=m.Alloc(0xb00),projection=m.Alloc(0x100);
    m.words[0x72f5c0]=ctx;m.words[ctx+0x16c]=game;m.words[game+0x13c]=4<<8;
    m.words[C::CameraPointer]=projection;m.words[projection+8]=400;m.words[projection+16]=240;
    C::desired_fov=65;
    for(unsigned index=0;index<4;++index){
        auto camera=game+0x408+index*0x198;m.words[game+0xa78]=index<<16;m.words[camera+0xa0]=game;
        for(unsigned state:{1u,9u,10u,0x13u,0x11u}){
            m.words[camera+0x154]=state<<16;const bool scripted=state==9||state==10;
            assert(C::ConfiguredFov(m,projection)==(scripted?49.f:65.f));
            assert(C::ConfiguredFov(m,projection+4)==65);
        }
    }
    m.words[game+0xa78]=4<<16;assert(C::ConfiguredFov(m,projection)==65);
    C::desired_fov=45;
}
void CursorInterpolationChecks() {
    namespace L=MM3D::MessageLayout;namespace C=MM3D::CursorInterpolation;
    Memory m;auto layout=m.Layout("CursorItemCollect"),pane=m.Widget("frame_def_pane00");
    m.Children(layout+8,{pane});const auto geo=m.Alloc(0x80);m.words[pane+0x28]=geo;m.words[geo+4]=6;
    const auto put=[&](U32 at,float f){m.words[at]=std::bit_cast<U32>(f);};
    put(layout+8+0x134,1);put(pane+0x134,1);
    for(unsigned r=0;r<3;++r)put(pane+0xe0+r*16+r*4,1);
    put(pane+0xec,103.123f);put(pane+0xfc,50);put(geo+0x20,16);put(geo+0x24,16);
    put(geo+0x28,.25f);put(geo+0x2c,.5f);put(geo+0x30,.125f);put(geo+0x34,.125f);
    put(pane+0x110,1);put(pane+0x120,1);
    const auto before=m.words;const auto panels=L::ReadCursors(m,layout);
    assert(panels.size()==1&&m.words==before);
    C::Values u{};u[10]={0,3,90,1};u[14]={0,3,90,1};
    for(unsigned r=0;r<3;++r){u[11+r]=panels[0].transform[r];u[15+r]=u[11+r];}
    u[15][0]+=30; // Same atlas, different pane in the same batch.
    for(unsigned r=0;r<2;++r)u[90+r]=panels[0].uv[r];
    C::Publish(10,99,panels);assert(C::Mask(10,99,u,12)==1);
    assert(C::Mask(11,99,u,12)==1&&C::Mask(12,99,u,12)==0&&C::Mask(10,100,u,12)==0);
    auto rounded=u;for(auto& row:rounded)for(float& f:row)f=std::bit_cast<float>(std::bit_cast<U32>(f)&~127u);
    assert(C::Mask(10,99,rounded,12)==1);
    auto wrong=u;wrong[90][1]+=.125f;assert(C::Mask(10,99,wrong,12)==0);
    MM3D::InventoryInterpolation::Pose inv;inv.values=u;inv.rows.fill(true);inv.alpha=.75f;
    inv.values[11][0]-=10;inv.values[15][0]-=10;C::Snap(inv,u,1);
    assert(inv.values[11]==u[11]&&inv.values[15][0]==u[15][0]-10&&inv.alpha==.75f);
    MM3D::FileSelectInterpolation::Pose file;file.count=2;file.x={1,2};file.y={3,4};file.alpha=.5f;file.rectangles.emplace();
    C::Snap(file,u,1);assert(file.x[0]==u[11][0]&&file.x[1]==2&&file.y[0]==u[12][0]&&file.y[1]==4&&file.alpha==.5f);
    assert((*file.rectangles)[0]==u[11]&&(*file.rectangles)[1]==u[12]&&(*file.rectangles)[2][0]==0);
    MM3D::ItemSlideInterpolation::Pose item;item.count=2;item.x={1,2};C::Snap(item,u,1);
    assert(item.x[0]==u[11][0]&&item.x[1]==2);
    m.words[pane+0xd4]&=~1u;assert(L::ReadCursors(m,layout).empty());m.words=before;
    m.Children(pane,{pane});assert(L::ReadCursors(m,layout).empty());m.words=before;
    auto unrelated=m.Layout("MenuItem");m.Children(unrelated+8,{pane});assert(L::ReadCursors(m,unrelated).empty());
    auto menu=m.Layout("FileSelect"),group=m.Widget("cursor_g"),art=m.Widget("file_plate");
    m.Children(menu+8,{group,art});m.Children(group,{pane});put(group+0x134,1);
    const auto file_panels=L::ReadCursors(m,menu);assert(file_panels.size()==1&&file_panels[0].source[1]==pane);
    C::Publish(1,100,file_panels);assert(C::Mask(10,99,u,12)==0);
}
void ShopCursorChecks(const char* binary) {
    namespace S=MM3D::ShopCursor;
    if(binary) {
        struct Code {
            std::ifstream file;
            std::optional<U32> Read(U32 address) {
                U32 word;
                file.seekg(address-0x100000);
                if(file.read(reinterpret_cast<char*>(&word),4))return word;
                return {};
            }
        } code{std::ifstream(binary,std::ios::binary)};
        assert(S::Matches(code));
        assert(S::Instruction(S::Draw,*code.Read(S::Draw))==(0xef000000|S::FirstSVC));
        for(unsigned i=0;i<S::Shelves.size();++i) {
            const auto& shelf=S::Shelves[i];
            assert(S::Instruction(shelf.axes_pc,*code.Read(shelf.axes_pc))==(0xef000000|(S::FirstSVC+1+2*i)));
            assert(S::Instruction(shelf.y_pc,*code.Read(shelf.y_pc))==(0xef000000|(S::FirstSVC+2+2*i)));
        }
    }
    for(const auto& [call,owner]:S::DrawCalls) {
        S::Reset();
        Memory m;m.next=0x08010000;
        const U32 actor=m.Alloc(0x1200),game=m.Alloc(0xb00),ui=m.Alloc(0x170);
        const U32 first=m.Alloc(0x100),second=m.Alloc(0x100),matrix=m.Alloc(48);
        const auto& shelf=S::Shelves[owner];
        m.words[0x72f5c0]=ui;m.words[ui+0x16c]=m.words[game+0x4a8]=game;
        m.words[0x72f5c4]=m.words[0x656b04]=0x08001000;
        const auto put=[&](U32 at,float value){m.words[at]=std::bit_cast<U32>(value);};
        put(game+0x228,80.f);put(second+0x3c,32.f);
        m.words[actor+shelf.slots]=first;m.words[actor+shelf.slots+4]=second;
        std::array<U32,16> r{};
        r[0]=game;r[1]=actor+shelf.models;r[2]=actor+shelf.anchor;r[4]=actor;r[14]=call+4;
        m.words[actor+shelf.action]=shelf.keeper;
        S::Navigation nav;
        nav.Drawn(m,r,4,12,1000);
        short x=0,y=0;U32 buttons=0x80;
        nav.Poll(m,buttons,x,y,4,1010);
        assert(y==-154 && !(buttons&0xf0) && (buttons&0x80000000));
        m.words[actor+shelf.action]=shelf.browse;r[3]=255;
        nav.Drawn(m,r,5,12,1100);
        buttons=0x10;x=y=0;nav.Poll(m,buttons,x,y,5,1140);
        assert(x==154 && !y && !(buttons&0xf0));
        buttons=0;x=0;nav.Poll(m,buttons,x,y,5,1150);
        assert(std::bit_cast<float>(nav.Axis(m,owner,false,actor,game,5))>30);
        if(owner==2)nav.Axis(m,owner,false,actor,game,5); // action reads last tick's axes
        const unsigned shift=(shelf.selected%4)*8;
        m.words[actor+(shelf.selected&~3u)]=1u<<shift;
        nav.Drawn(m,r,6,12,1200);
        const auto step=S::steps[6%S::steps.size()];
        assert(step && std::abs(step->phase-.4f)<.001f && step->previous[0]==0 && step->center[0]>0);
        assert(S::Recent(7) && !S::Recent(8));
        assert(std::bit_cast<float>(*m.Read(r[2]))>0);
        assert(std::bit_cast<float>(nav.Axis(m,owner,false,actor,game,6))==0);
        auto world=MM3D::CameraMidpoint::Identity();
        for(unsigned i=0;i<3;++i)world[i][3]=step->center[i];
        for(unsigned i=0;i<12;++i)put(matrix+4*i,float(world[i/4][i%4]));
        S::CaptureMatrix(m,r[1],0,matrix,6);
        const unsigned submitted=call%8?6:7;
        assert(!S::Resolve(submitted,13,world));
        assert(S::Resolve(submitted,12,world)->phase==step->phase);
        assert(!S::Resolve(submitted+1,12,world));
        world[0][3]+=2;assert(!S::Resolve(submitted,12,world));
        m.words[actor+shelf.action]=0x111111;buttons=0x10;x=0;
        nav.Poll(m,buttons,x,y,6,1210);
        assert(buttons==0x10 && x==0 && !nav.actor);
    }
    S::Reset();
}
void SharedMessageChecks() {
    namespace L=MM3D::MessageLayout;namespace I=MM3D::MessageInterpolation;
    Memory m;auto layout=m.Layout("MessageWindow",0,0,0x500),all=m.Widget("all"),plate=m.Widget("plate"),pane=m.Widget("window_plate");
    m.Children(layout+8,{all});m.Children(all,{plate});m.Children(plate,{pane});
    auto geo=m.Alloc(0x7c);m.words[pane+0x28]=geo;m.words[geo+4]=6;m.words[layout+0x3f4]=42;
    const auto put=[&](U32 at,float f){m.words[at]=std::bit_cast<U32>(f);};
    put(plate+0x134,1);put(pane+0x134,1);
    for(unsigned r=0;r<3;++r)put(pane+0xe0+r*16+r*4,.7f);
    put(pane+0xec,200);put(pane+0xfc,160);put(pane+0x10c,3.5f);
    put(geo+0x14,-200);put(geo+0x18,-50);put(geo+0x20,400);put(geo+0x24,100);
    put(geo+0x28,.25f);put(geo+0x2c,.5f);put(geo+0x30,.5f);put(geo+0x34,.25f);
    put(pane+0x110,1);put(pane+0x120,1);
    const auto before=m.words;const auto panels=L::Read(m,layout);
    assert(panels.size()==1&&m.words==before);
    assert((panels[0].source==I::Source{layout,pane,geo,42}));
    const auto& p=panels[0];
    const std::array<std::array<float,4>,3> expected{{{60,0,0,280},{125,0,70,0},{3.5f,.7f,0,0}}};
    for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
        assert(I::Near(p.transform[r][c],expected[r][c]));
    I::Values a{};a[10]={0,3,94,-93};a[8]={.2f,.9f,.4f,.8f};a[93]={1,.5f,.2f,.6f};
    for(unsigned r=0;r<3;++r)a[11+r]=p.transform[r];
    for(unsigned r=0;r<2;++r)a[94+r]=p.uv[r];
    I::Publish(100,777,panels);
    auto owner=I::SourceFor(100,777,a);assert(owner&&*owner==p.source);
    assert(I::SourceFor(101,777,a)&&!I::SourceFor(102,777,a)&&!I::SourceFor(100,778,a));
    // Native float32 transforms are rounded on upload to the PICA float24
    // mantissa. Ownership must survive that conversion, but not another pane.
    auto rounded=a;
    for(unsigned r:{11u,12u,13u,94u,95u})for(float& f:rounded[r])
        f=std::bit_cast<float>(std::bit_cast<U32>(f)&~127u);
    assert(I::SourceFor(100,777,rounded)==owner);
    assert(!I::Recognized(a)&&I::OwnedPlate(a)); // Unlisted style accepted by native ownership.
    I::History history;const I::Key key{1,2,777};
    assert(!history.Apply(100,key,a,owner));
    auto b=a;b[11][0]+=10;b[11][3]+=40;b[12][2]+=10;b[8][0]+=.1f;b[93][3]+=.2f;
    auto half=history.Apply(101,key,b,owner);
    assert(half&&I::Near((*half)[1][0],65)&&I::Near((*half)[1][3],300)&&I::Near((*half)[4][3],.7f));
    auto unrelated=a;unrelated[11][0]+=1;assert(!I::SourceFor(100,777,unrelated));
    unrelated=a;unrelated[95][1]+=.25f;assert(!I::SourceFor(100,777,unrelated));
    auto changed=p.source;changed[3]++;assert(!history.Apply(102,key,b,changed));
    history.Reset();history.Apply(100,key,a,owner);b=a;b[95][1]+=.25f;
    assert(!history.Apply(101,key,b,owner)); // Atlas regions never blend.
    auto duplicate=panels;duplicate[0].source[1]++;
    I::Publish(100,777,duplicate);assert(!I::SourceFor(100,777,a));
    I::Publish(1,778,panels);assert(!I::SourceFor(100,777,a));
    m.words[plate+0xd4]&=~1u;assert(L::Read(m,layout).empty());m.words=before;
    m.words[geo+4]=3;assert(L::Read(m,layout).empty());m.words=before;
    m.Children(pane,{plate});assert(L::Read(m,layout).empty());m.words=before;
    put(pane+0xec,std::numeric_limits<float>::quiet_NaN());assert(L::Read(m,layout).empty());m.words=before;
    const auto other=m.Layout("Other",0,0,0x500);assert(L::Read(m,other).empty());
    // Indicators are siblings of plate. Their transforms match independently,
    // while text geometry remains excluded from snapshots.
    const auto wait=m.Widget("waitIcon"),arrow=m.Widget("branchArrow"),text=m.Widget("text");
    m.Children(all,{plate,wait,arrow,text});
    for(auto node:{wait,arrow,text}) {
        for(unsigned off=0;off<0x140;off+=4)
            if(off!=0x10)m.words[node+off]=m.words[pane+off];
    }
    const auto glyph=m.Alloc(0x7c);m.words[glyph+4]=3;m.words[text+0x28]=glyph;
    put(wait+0xfc,210);put(arrow+0xec,40);
    m.words[layout+0x430]=0;
    const auto icons=L::Read(m,layout);assert(icons.size()==3);
    I::Publish(200,888,icons);
    for(const auto& icon:icons) {
        auto u=a;
        for(unsigned r=0;r<3;++r)u[11+r]=icon.transform[r];
        for(unsigned r=0;r<2;++r)u[94+r]=icon.uv[r];
        assert(I::SourceFor(200,888,u)==icon.source);
    }
    // Changing the native option in either direction must never generate
    // an in-between row. The wait icon and the plate still have continuous poses.
    I::History arrow_history;
    auto arrow_pose=a;
    for(unsigned row=0;row<3;++row)arrow_pose[11+row]=icons[2].transform[row];
    assert(!arrow_history.Apply(200,key,arrow_pose,icons[2].source));
    for(unsigned frame=201;frame<=202;++frame) {
        const unsigned row=frame%2;
        m.words[layout+0x430]=row;
        put(arrow+0xfc,160+24.f*row);
        const auto moved=L::Read(m,layout);
        assert(moved.size()==3 && moved[0]==icons[0] && moved[1]==icons[1]);
        for(unsigned r=0;r<3;++r)arrow_pose[11+r]=moved[2].transform[r];
        assert(!arrow_history.Apply(frame,key,arrow_pose,moved[2].source));
    }
    arrow_pose[11][0]+=2;
    assert(arrow_history.Apply(203,key,arrow_pose,icons[2].source));
    m.words[wait+0xd4]&=~1u;assert(L::Read(m,layout).size()==2);
    auto icon=a;icon[10][3]=1;icon[93]={100,200,300,400};
    I::History icon_history;
    assert(!I::Recognized(icon)&&I::OwnedPlate(icon));
    assert(!icon_history.Apply(200,key,icon,icons[1].source));
    auto next_icon=icon;next_icon[12][0]+=2;next_icon[93][0]=900;
    const auto icon_half=icon_history.Apply(201,key,next_icon,icons[1].source);
    assert(icon_half&&I::Near((*icon_half)[2][0],icon[12][0]+1));
    assert((*icon_half)[4]==next_icon[93]); // Inactive color register is untouched.
    next_icon[94][1]+=.0625f;
    assert(!icon_history.Apply(202,key,next_icon,icons[1].source)); // Sprite changes never blend.
    assert(MM3D::CpuInterpolation::CaptureShader(0x9b343fea686d98e0ULL,0xac22b79e29209c01ULL,6,1,200,888));
    assert(!I::Active(202,888)&&!I::Active(200,889));
    // Real dialogue grows 6 -> 9 across the native eight-glyph draw boundary.
    // The private midpoint shows eight, with each shadow still paired with its face.
    const auto text_geo=m.Alloc(0x30c), records=m.Alloc(16*60);
    const U32 engine=layout+0x368;
    m.words[layout+0x364]=text_geo;
    m.words[text_geo+4]=3;
    m.words[text_geo+0x2fc]=records;
    m.words[text_geo+0x300]=16;
    m.words[engine+0x50]=1;
    for(unsigned i=0;i<16;++i) {
        put(records+i*60+40,i/16.f);
        put(records+i*60+44,.25f);
        put(records+i*60+48,1/16.f);
        put(records+i*60+52,18/256.f);
    }
    const auto publish=[&](unsigned frame,unsigned visible) {
        put(engine+0x18,float(visible)/30);
        m.words[text_geo+0x308]=m.words[engine+0x28]=visible;
        std::shared_ptr<const MM3D::DialogueReveal::Page> page;
        const auto panes=L::Read(m,layout,true,&page);
        assert(page && page->visible.size()==visible);
        I::Publish(frame,888,panes,page);
    };
    publish(300,6);
    publish(301,9);
    auto cursor=I::RevealFor(p.source,301,888,5);
    assert(cursor.page && cursor.midpoint==8 && !I::RevealFor(icons[1].source,301,888,5).page);
    // The render may receive the entire list after one top-screen swap.
    auto delayed=I::RevealFor(p.source,302,888,5);
    assert(delayed.page && delayed.midpoint==8 && delayed.frame==302);
    assert(!I::RevealFor(p.source,303,888,5).page);
    const auto batch=[&](unsigned first,unsigned count) {
        I::Values u{};
        for(unsigned i=0;i<count;++i) {
            const auto row=94-2*i;
            u[row]={0,(first+i)/16.f,0,1/16.f};
            u[row+1]={0,.25f,18/256.f,0};
            u[10+8*i]={1,3,float(row),-91};
            u[14+8*i]={1,3,float(row),-90};
        }
        return u;
    };
    const auto take=[](auto& run,const auto& u,unsigned vertices) {
        return run.Take(vertices,[&](unsigned r){return u[r];});
    };
    auto first=batch(0,8),last=batch(8,1);
    m.words[0x6b3724]=layout;
    const U32 glyph_pane=m.Widget("text");
    m.words[glyph_pane+0x28]=text_geo;
    assert(MM3D::DialogueScale::GameplayGlyph(m,glyph_pane));
    assert(!MM3D::DialogueScale::GameplayGlyph(m,p.source[1]));
    m.words[0x6b3724]=0;
    assert(!MM3D::DialogueScale::GameplayGlyph(m,glyph_pane));
    auto fractional_cursor=cursor;
    auto fractional_batch=first;
    for(unsigned q=0;q<16;++q)fractional_batch[10+q*4][0]=0;
    assert(take(fractional_cursor,fractional_batch,96)==96);
    auto mismatch=cursor;
    first[14][2]=92;
    assert(!take(mismatch,first,96) && !mismatch.page);
    first=batch(0,8);
    assert(take(cursor,first,96)==96 && take(cursor,last,12)==0 && !cursor.page);
    publish(302,12);
    cursor=I::RevealFor(p.source,302,888,5);
    assert(take(cursor,first,96)==96 && take(cursor,batch(8,4),48)==36);
    assert(!I::RevealFor(p.source,302,889,5).page);
    auto prev=L::ReadPage(m,layout);
    auto changed_page=*prev;
    changed_page.visible.resize(15);
    changed_page.clock+=3;
    assert(MM3D::DialogueReveal::Growing(*prev,changed_page));
    // MM3D can retain a large clock after an instant-text control. Validate
    // this tick's increment and permit the native glyph builder to append.
    put(engine+0x18,99999.3f);
    assert(L::ReadPage(m,layout));
    auto before_tick=*prev;
    before_tick.clock=3000000.5f;
    changed_page.clock=before_tick.clock+2.75f;
    ++changed_page.total;
    assert(MM3D::DialogueReveal::Growing(before_tick,changed_page));
    changed_page.clock=prev->clock+3;
    I::Publish(303,888,icons);
    assert(!I::RevealFor(p.source,303,888,5).page);
    auto skipped=changed_page;
    skipped.clock+=32768;
    assert(!MM3D::DialogueReveal::Growing(*prev,skipped));
    ++changed_page.index;
    assert(!MM3D::DialogueReveal::Growing(*prev,changed_page));
    --changed_page.index;
    changed_page.visible[0][0]+=.25f;
    assert(!MM3D::DialogueReveal::Growing(*prev,changed_page));
    m.words[engine+0x50] |= 1u<<16;
    assert(!L::ReadPage(m,layout));
    m.words[engine+0x50]=1;
    m.words[engine+0x58]=1;
    assert(!L::ReadPage(m,layout));



}

void GearPhotoPoseChecks() {
    Memory m;Hook h;const auto page=m.Alloc(0x200),photo=m.Layout("GearPhoto");
    const auto left=m.Widget("picture_left_pane",120,80),right=m.Widget("picture_right_pane",120,80);
    const auto border=m.Widget("frame_base_pane",116,76),corner=m.Widget("frame_corner",284,164);
    m.Children(photo+8,{left,right,border});m.Children(border,{corner});
    const auto geo=m.Alloc(0x7c);m.words[border+0x28]=geo;m.words[geo+4]=5;
    m.words[geo+0x14]=std::bit_cast<U32>(-104.f);m.words[geo+0x18]=std::bit_cast<U32>(-64.f);
    m.words[geo+0x20]=std::bit_cast<U32>(208.f);m.words[geo+0x24]=std::bit_cast<U32>(128.f);
    m.words[0x656b0c]=page;m.words[0x72f5bc+8]=page;
    m.words[page]=0x63a270;m.words[page+0x10]=photo;
    MM3D::GearMenu::Options options;options.poses[MM3D::GearMenu::Photo]={100,15,.5f};
    MM3D::GearMenu::Apply(options);const auto before=m.words;
    h.Begin(m,photo);
    for(auto node:{left,right,border,corner}) {
        const float x=std::bit_cast<float>(before.at(node+0xec));
        const float y=std::bit_cast<float>(before.at(node+0xfc));
        assert(std::abs(std::bit_cast<float>(*m.Read(node+0xec))-(100+200+.5f*(x-200)))<.001f);
        assert(std::abs(std::bit_cast<float>(*m.Read(node+0xfc))-(15+120+.5f*(y-120)))<.001f);
    }
    h.End(m);assert(m.words==before);
    MM3D::PhotoCapture::layout=photo;
    h.Begin(m,photo,true);
    assert(std::bit_cast<float>(*m.Read(geo+0x20))==207.5f);
    assert(std::bit_cast<float>(*m.Read(geo+0x14))==-103.75f);
    for(auto node:{left,right,border,corner}) {
        const float x=std::bit_cast<float>(before.at(node+0xec));
        assert(std::abs(std::bit_cast<float>(*m.Read(node+0xec))-(300+(8.f/15.f)*(x-200)))<.001f);
    }
    h.End(m);assert(m.words==before);
    // Shutter preview widens the full photo/frame without applying Gear controls.
    MM3D::PhotoCapture::layout=0;
    h.Begin(m,photo,true);
    assert(std::bit_cast<float>(*m.Read(geo+0x20))==208.f);
    for(auto node:{left,right,border,corner}) {
        const float x=std::bit_cast<float>(before.at(node+0xec));
        assert(std::abs(std::bit_cast<float>(*m.Read(node+0xec))-(300+.5f*(x-200)))<.001f);
    }
    h.End(m);assert(m.words==before);
    MM3D::PhotoCapture::layout=photo;
    m.words[0x72f5bc+8]=0;const auto preview=m.words;
    h.Begin(m,photo,true);
    assert(std::bit_cast<float>(*m.Read(geo+0x20))==207.5f);
    assert(std::bit_cast<float>(*m.Read(geo+0x14))==-103.75f);
    for(auto node:{left,right,border,corner}) {
        const float x=std::bit_cast<float>(preview.at(node+0xec));
        assert(std::abs(std::bit_cast<float>(*m.Read(node+0xec))-(200+(16.f/15.f)*(x-200)))<.001f);
    }
    h.End(m);assert(m.words==preview);
    h.Begin(m,photo,false);h.End(m);assert(m.words==preview);
    MM3D::PhotoCapture::layout=0;
    h.Begin(m,photo,true);assert(m.words==preview);h.End(m);

    // The shared photo layout must retain native placement outside Gear.
    m.words[0x72f5bc+8]=0;const auto outside=m.words;
    h.Begin(m,photo);h.End(m);assert(m.words==outside);
    // Gameplay owns the exit clip. Its native animation player and photo
    // geometry stay untouched while the renderer samples the intervening frames.
    namespace Pic=MM3D::ShowPictograph;
    const U32 list=m.Alloc(4),player=m.Alloc(0x18),clip=m.Alloc(0x18);
    m.words[photo+0x150]=1;m.words[photo+0x14c]=list;m.words[list]=player;m.words[player+12]=clip;
    Pic::Shutter shutter;shutter.layout=photo;
    for(const char* name:{"out_picture_checking_anim","out_picture_anim"}) {
        m.words[clip+8]=m.String(name);
        Pic::ResetSamples();h.Begin(m,photo);const auto native=m.words;
        shutter.Draw(m,h,photo,300000,9);
        auto sample=Pic::Sample(9);assert(sample && sample->closing && m.words==native);
        h.End(m);
        Pic::PhotoDrawHistory history;
        Pic::PhotoDraw old{{3,0,0,200},{24,0,120,0},{1,1,1,1},1};
        Pic::PhotoDraw next{{5,0,0,196},{30,0,117,0},{.75f,.75f,.75f,.75f},.75f};
        assert(!history.Observe(*sample,9,1,7,old));
        assert(!history.Observe(*sample,9,2,8,next)); // other eye
        const auto half=history.Observe(*sample,10,1,7,next);
        assert(half && half->x[3]==198 && half->y[0]==27 && half->opacity[0]==.875f);
        for(unsigned fps:{60u,120u}) {
            MM3D::InterpolationRate::Clock clock;
            const auto plan=clock.Next(10,fps);
            for(unsigned j=0;j<plan.IntermediateCount();++j) {
                const float t=plan.phases[j];
                assert(MM3D::InterpolationRate::Sample(next.y[0],half->y[0],t)==24+6*t);
                assert(MM3D::InterpolationRate::Sample(next.tint,half->tint,t)==1-.25f*t);
            }
        }
        assert(!history.Observe(*sample,12,1,7,old));
    }
    Pic::ResetSamples();
    MM3D::GearMenu::Apply(MM3D::GearMenu::Options{});
}

#include "prompt_localization_check.h"

static void MinimapParchmentChecks() {
    namespace P=MM3D::MinimapParchment;
    struct TestMemory : Memory {
        void ReadBlock(U32 at,void* out,size_t bytes) {
            for (unsigned i=0;i<bytes/4;++i) static_cast<U32*>(out)[i]=words.at(at+4*i);
        }
        void WriteBlock(U32 at,const void* in,size_t bytes) {
            for (unsigned i=0;i<bytes/4;++i) words.at(at+4*i)=static_cast<const U32*>(in)[i];
        }
    } m;
    const U32 manager=m.Alloc(0x30),bottom=m.Alloc(0x848),top=m.Alloc(0x848);
    m.words[manager+24]=bottom; m.words[manager+12]=top;
    const U32 layout=m.Layout("BackGround"),group=m.Widget("backGround"),pane=m.Widget("map_base");
    const U32 g=m.Alloc(0x7c),texture=m.Alloc(0x20);
    m.Children(layout+8,{group}); m.Children(group,{pane});
    m.words[pane+0x28]=g; m.words[g+4]=6; m.words[g+0x10]=texture;
    const auto set=[&](U32 p,float v){m.words[p]=std::bit_cast<U32>(v);};
    const auto get=[&](U32 p){return std::bit_cast<float>(m.words.at(p));};
    set(g+0x20,320); set(g+0x24,240); set(g+0x30,.625f); set(g+0x34,.9375f);
    for (unsigned i=0;i<16;++i) set(g+0x3c+4*i,(i%4==3)?1.f:.3f);
    m.Queue(bottom,{layout});
    const U32 sp=(m.Alloc(0x5000)+0x5000)&~7u;
    const auto previous=m.words;
    P::Hook hook;
    MM3D::NativeInventory::Hook reader;
    std::optional<MM3D::NativeMinimap::Placement> pending;
    for (float fade:{0.f,.25f,1.f}) {
        m.words=previous;
        P::Apply({true,.5f,2.f,fade,7.f,-3.f,2.f});
        pending=MM3D::NativeMinimap::Placement{layout,260,140,.25f,.6f};
        hook.Pass(m,reader,manager,4,pending);
        assert(!pending && !hook.Owns(layout) && m.words[bottom+0x844]==1);
        assert(m.words[top+0x844]==1 && m.words[top+4+15*0x80]==layout);
        hook.Pass(m,reader,manager,1,pending);
        const auto before=m.words;
        U32 root=hook.Root(m,layout,sp);
        assert(root && hook.Owns(layout) && !hook.Owns(group));
        const unsigned count=fade?9:1;
        assert(m.words[root+0x18]==count);
        const auto cell=[&](unsigned i){return m.words.at(m.words.at(root+0x14)+i*4);};
        const U32 first=m.words[cell(0)+0x28],last=m.words[cell(count-1)+0x28];
        assert(get(first+0x14)==247 && get(first+0x18)==107);
        assert(get(last+0x14)+get(last+0x20)==367 && get(last+0x18)+get(last+0x24)==227);
        assert(get(first+0x28)==80.f/512 && get(last+0x28)+get(last+0x30)==240.f/512);
        assert(get(first+0x2c)==40.f/256 && get(last+0x2c)+get(last+0x34)==200.f/256);
        assert(m.words[last+0x10]==texture);
        assert(get(cell(0)+0x134)==.3f && get(first+0x3c)==.6f);
        assert(get(first+0x48)==(fade?0:1) && get(last+0x78)==(fade?0:1));
        if (fade) {
            const U32 center=m.words[cell(4)+0x28];
            for (unsigned corner=0;corner<4;++corner) assert(get(center+0x48+16*corner)==1);
            assert(get(center+0x14)-get(first+0x14)==60*fade);
        }
        assert(hook.End(m)==sp && m.words==before);
        hook.Pass(m,reader,manager,4,pending);
        assert(!hook.map); // No fresh gameplay map on the next frame.
    }
    m.words=previous;
    P::Apply({});
    pending=MM3D::NativeMinimap::Placement{layout,260,140,.25f,1.f};
    hook.Pass(m,reader,manager,4,pending);
    assert(!hook.map && m.words==previous);
}

void NotebookIntroductionChecks() {
    namespace N = MM3D::NotebookPopups;
    namespace C = N::NpcClose;
    struct Guest : Memory {
        std::optional<U32> Read32OrNullopt(U32 p) { return Read(p); }
        U32 Read32(U32 p) { return words.at(p); }
        U32 Read16(U32 p) { return Read32(p) & 0xffff; }
        U32 Read8(U32 p) { return Read32(p) & 0xff; }
        void Write32(U32 p, U32 value) { Write(p, value); }
        void Write16(U32 p, std::uint16_t value) { Write(p, value); }
    } m;
    const U32 rows = m.Alloc(28 * 76), play = 0x900000, box = 0x920000;
    m.words[C::Schedule + 0x10] = rows;
    m.words[rows + 19 * 76] = 0x7b020000; // Swamp Shooting Gallery
    m.words[rows + 20 * 76] = 0x7b040000; // Honey and Darling
    m.words[box + 0x444] = play;
    std::array<U32, 16> r{};
    // A duplicate person must still bind an unowned quest update to its
    // item textbox. Ordinary dialogue, existing owners and empty queues stay intact.
    const auto receiptOwner = [&](U32 person, U32 receipt, U32 quest, U32 owner = 0xffff,
                                  U32 flags = 1, U32 owned = N::owned) {
        const U32 ctx = play + 0x8020;
        m.words[play + 0x8402] = owner;
        m.words[play + 0x83ed] = quest ? 2 : 0;
        m.words[play + 0x83ee] = quest;
        m.words[play + 0x83f0] = quest + 1;
        r[0] = ctx;
        r[1] = person;
        r[2] = receipt;
        r[3] = 0x7b01;
        r[4] = owned;
        r[12] = flags;
        N::Handle(m, r, N::QueueEvent, 0);
        assert(r[3] == (flags & 1) && m.Read16(play + 0x83ee) == quest);
        return m.Read16(play + 0x8402);
    };
    for (U32 item : {5, 7, 12, 35, 36}) {
        assert(receiptOwner(20, item, 106) == item);
        assert(receiptOwner(20, item, 244) == item);
        assert(receiptOwner(21, item, 108) == item);
    }
    assert(receiptOwner(20, 5, 106, 12) == 12);
    assert(receiptOwner(20, 5, 106, 0xffff, 2) == 0xffff);
    assert(receiptOwner(20, 5, 106, 0xffff, 1, 0) == 0xffff);
    assert(receiptOwner(20, 5, 0) == 0xffff);
    assert(receiptOwner(20, 5, 21) == 0xffff);
    assert(receiptOwner(20, 0x407, 106) == 0xffff);
    assert(receiptOwner(20, 0xffffffff, 106) == 0xffff);
    assert(receiptOwner(106, 5, 106) == 0xffff);
    r = {};
    r[5] = 0x689270;
    r[8] = play + 0x8020;
    r[13] = 0xb00000;
    m.words[r[13] + 0x54] = box;
    m.words[r[13] + 0x74] = 0x1d7874;
    // Replay the post-cycle-check hook. A known person must leave the native
    // path intact, even when another introduction shares the same queue.
    const auto record = [&](U32 id, U32 flag) {
        r[0] = id;
        r[1] = N::owned;
        m.words[r[5] + 2 * id] = N::notices[id];
        m.words[0x6894d4 + 2 * id] = flag;
        N::Handle(m, r, N::Record, 0);
        return r[1];
    };
    N::Reset();
    m.words[C::People + 2 * 20] = 0x17;
    m.words[C::People + 2 * 19] = 0x16;
    assert(record(22, 0x7b04) == N::owned && !N::q.count);
    assert(record(21, 0x7b02) == 0 && N::q.count == 1 && N::q.ids[0] == 0x2149);
    assert(record(22, 0x7b04) == N::owned && N::q.count == 1);
    N::Reset();
    m.words[C::People + 2 * 19] = 0x17;
    assert(record(21, 0x7b02) == N::owned && !N::q.count);
    // Declining a ticket records the attendant during dialogue. Buying one
    // records the same person after the shop has closed the textbox.
    namespace E = N::EventProcessor;
    constexpr U32 lottery = 23, lotteryFlag = 0x7b08, lotteryNotice = 0x214b;
    constexpr U32 attendant = C::People + 2 * 21, lotteryCall = 0x323e08;
    const U32 frame = r[13], notebook = m.Alloc(0x48);
    m.words[rows + 21 * 76] = lotteryFlag << 16;
    m.words[attendant] = 0;
    m.words[frame + E::Notebook] = notebook;
    m.words[notebook + E::LastNativeNotice] = 0xffff;
    m.words[frame + E::SavedPlay] = play;
    m.words[C::Window] = box;
    m.words[box + MM3D::MessageField::Phase] = 7;
    m.words[box + 0x3f4] = 0x2b5e;
    const auto processor = r;
    assert(record(lottery, lotteryFlag) == 0 && N::q.ids[0] == lotteryNotice);
    N::Handle(m, r, N::FinishEvents, 0);
    assert(r[0] == notebook && !N::q.current);
    r[0] = 0;
    r[4] = box;
    N::Handle(m, r, N::ProcessedA, 0);
    assert(r[1] == lotteryNotice && r[15] == 0x1d7840);
    N::Reset();

    r = processor;
    m.words[frame + E::SavedR4] = 0x930000; // shop actor
    m.words[frame + E::SavedReturn] = lotteryCall + 4;
    m.words[lotteryCall] = 0xebfaba41;
    m.words[lotteryCall + 4] = 0xe1a00004;
    assert(record(lottery, lotteryFlag) == N::owned && !N::q.count); // busy
    m.words[box + MM3D::MessageField::Phase] = 0;
    m.words[notebook + E::LastNativeNotice] = 0;
    assert(record(lottery, lotteryFlag) == N::owned && !N::q.count); // native notice pending
    m.words[notebook + E::LastNativeNotice] = 0xffff;
    m.words[E::FrogReturn - 4] = 0xebf1304d;
    m.words[E::FrogClose] = 0xebf1a30f;
    m.words[frame + E::SavedReturn] = E::FrogReturn; // no active dialogue
    assert(record(182, 0) == N::owned && !N::q.count);
    m.words[frame + E::SavedReturn] = lotteryCall + 4;
    m.words[attendant] = 1;
    assert(record(lottery, lotteryFlag) == N::owned && !N::q.count); // already met
    m.words[attendant] = 0;
    m.words[lotteryCall] ^= 1;
    assert(record(lottery, lotteryFlag) == N::owned && !N::q.count);
    m.words[lotteryCall] ^= 1;
    assert(record(lottery, lotteryFlag) == 0 && N::q.count == 1);
    assert(N::q.box == box && !N::q.current && m.words[attendant] == 0);
    N::Handle(m, r, N::FinishEvents, 100);
    assert(r[0] == play && r[1] == lotteryNotice && r[2] == 0);
    assert(r[14] == E::CheckPending && r[15] == E::StartTextbox);
    // Native StartTextbox passes the notice through the direct-message hook.
    r[4] = box;
    r[5] = 1;
    r[6] = lotteryNotice;
    N::Handle(m, r, N::NextMessage, 101);
    N::Handle(m, r, N::StartMessage, 102);
    assert(N::displayed.id == lotteryNotice && r[0] == N::cue && N::sent);
    r[15] = E::CheckPending + 4;
    N::Handle(m, r, N::FinishEvents, 103);
    assert(r[0] == notebook && r[15] == E::CheckPending + 4);
    m.words[box + 0x3f4] = lotteryNotice;
    N::Handle(m, r, N::CloseA, 104);
    assert(!N::q.count && !N::q.current);

    // The same route works for non-person events and leaves the native
    // dialogue queue in charge of subsequent notices.
    r = processor;
    m.words[frame + E::SavedReturn] = 0x2f84d8;
    m.words[0x2f84d4] = 0xebfb688e;
    m.words[0x2f84d8] = 0xe1d40cf2;
    assert(record(166, 0x7120) == 0 && record(168, 0x7180) == 0);
    N::Handle(m, r, N::FinishEvents, 200);
    assert(r[1] == 0x219d && r[15] == E::StartTextbox);
    m.words[box + 0x3f4] = r[1];
    r[4] = box;
    N::Handle(m, r, N::CloseA, 201);
    assert(r[1] == 0x219e && r[15] == 0x1d7840);
    N::Reset();

    // Frogs close their last line immediately. Pinnacle Rock can process
    // the event while the reward is still on screen. Both should wait for
    // the close hook rather than opening a new textbox during the actor call.
    m.words[E::SeaSnakeReturn - 4] = 0xe12fff32;
    m.words[E::SeaSnakeDispatch] = 0xeafa7319;
    const auto afterDialogue = [&](U32 caller, U32 id, U32 flag, U32 line, U32 notice) {
        r = processor;
        m.words[frame + E::SavedReturn] = caller;
        m.words[box + MM3D::MessageField::Phase] = 7;
        m.words[box + 0x3f4] = line;
        assert(record(id, flag) == 0);
        N::Handle(m, r, N::FinishEvents, 300);
        assert(r[0] == notebook && !N::q.current && N::q.count == 1);
        r[4] = box;
        N::Handle(m, r, N::CloseB, 301);
        assert(r[0] == notice && r[15] == 0x1d7cf4 && N::q.current == notice);
        m.words[box + 0x3f4] = notice;
        N::Handle(m, r, N::CloseB, 302);
        assert(!N::q.count);
    };
    afterDialogue(E::FrogReturn, 182, 0x7320, 0xd85, 0x21a5);
    afterDialogue(E::FrogReturn, 184, 0x7380, 0xd88, 0x21a6);
    afterDialogue(E::FrogReturn, 186, 0x7402, 0xd85, 0x21a7);
    afterDialogue(E::FrogReturn, 188, 0x7408, 0xd88, 0x21a8);
    for (U32 receipt : {4, 12, 197, 198, 199})
        afterDialogue(E::SeaSnakeReturn, 200, 0x7580, receipt, 0x21ae);
    r = processor;
    m.words[frame + E::SavedReturn] = E::FrogReturn;
    m.words[E::FrogClose] ^= 1;
    assert(record(182, 0x7320) == N::owned && !N::q.count);

    // A failed jumping game can introduce the fisherman and report the
    // failure in the same update. His initializer shares its caller with
    // other actors, so the return address alone must never be sufficient.
    const U32 fisherman = m.words[frame + E::SavedR4];
    const U32 jumpingEvents = m.Alloc(122 * 92);
    m.words[C::Schedule + 0xc] = jumpingEvents;
    m.words[jumpingEvents + 100 * 92 + 76] = 0x8120;
    m.words[rows + 26 * 76] = 0x7c020000;
    m.words[box + MM3D::MessageField::Phase] = 0;
    m.words[box + 0x3f4] = 0;
    m.words[E::FishermanDispatch] = 0xeaf5e071;
    for (const U32 caller : E::ActorInitReturns) {
        r = processor;
        m.words[frame + E::SavedReturn] = caller;
        m.words[caller - 4] = 0xe12fff32;
        m.words[fisherman + E::ActorInit] = 0;
        assert(record(301, 0x8120) == N::owned && !N::q.count);
        m.words[fisherman + E::ActorInit] = E::FishermanInit;
        m.words[C::People + 2 * 26] = 0;
        m.words[C::Events + 2 * 100] = 0;
        assert(record(29, 0x7c02) == 0 && record(301, 0x8120) == 0);
        N::Handle(m, r, N::FinishEvents, 400);
        assert(r[1] == 0x2151 && r[15] == E::StartTextbox);
        r[4] = box;
        m.words[box + 0x3f4] = r[1];
        N::Handle(m, r, N::CloseA, 401);
        assert(r[1] == 0x4e6f && N::expectedCue == N::failureCue);
        m.words[box + 0x3f4] = r[1];
        N::Handle(m, r, N::CloseA, 402);
        assert(!N::q.count);
        m.words[C::People + 2 * 26] = 1;
        m.words[C::Events + 2 * 100] = 0x40;
        assert(record(29, 0x7c02) == N::owned && record(301, 0x8120) == N::owned);
        assert(!N::q.count);
    }
    m.words[C::Schedule + 0xc] = 0;
    N::displayed = {};
    N::gate = 0;
    r = processor;
    m.words[frame + E::SavedR4] = box;
    m.words[frame + E::SavedReturn] = E::CloseReturnA;
    m.words[C::Schedule + 0x10] = 0;
    assert(record(22, 0x7b04) == N::owned && !N::q.count);
    assert(record(30, 0x4410) == 0 && N::q.count == 1);
    // Bomb Shop Lady. A skipped failure leaves the native register, any other
    // pending popup and the permanent record alone.
    constexpr U32 failure = 263, flag = 0x7d04, state = C::Events + 15 * 2;
    assert(record(failure, flag) == N::owned);
    const U32 events = m.Alloc(122 * 92);
    m.words[C::Schedule + 0xc] = events;
    m.words[events + 15 * 92 + 76] = 0xff000000 | flag;
    for (U32 completed : {0x40, 0x47, 0x10, 0x1f}) {
        m.words[state] = completed;
        assert(record(failure, flag) == N::owned && m.words[state] == completed);
        assert(N::q.count == 1 && N::q.ids[0] == N::notices[30]);
    }
    N::Reset();
    assert(record(failure, 0x7d08) == N::owned && !N::q.count);
    for (U32 unfinished : {0, 3, 0x20, 0x30}) {
        m.words[state] = unfinished;
        assert(record(failure, flag) == 0 && N::q.count == 1);
        assert(N::q.ids[0] == 0x4e4a && N::CueFor(N::q.ids[0]) == N::failureCue);
        N::Reset();
    }
    // Her actor must see the pending event after its CloseTextbox call.
    m.words[box + 0x3f4] = 0x2a32;
    m.words[box + 0x3f8] = m.words[box + 0x3fc] = ~0u;
    m.words[box + 0x42c] = m.words[box + 0x439] = 0;
    m.words[play + 0x34] = m.words[play + 0x83ed] = 1;
    m.words[play + 0x83ee] = failure;
    m.words[play + 0x8402] = 0xffff;
    m.words[0x7753d0] = N::owned;
    m.words[0x7751d8 + 0x1250 + (flag >> 8)] = 0;
    m.words[0x2b4b34] = 0xebfc73b7;
    m.words[0x25ac80] = 0xeb000000 | (((0x1d1a18u - 0x25ac88u) >> 2) & 0xffffff);
    r[0] = 7;
    r[4] = box;
    r[6] = 1;
    const auto early = [&](U32 lr) {
        r[14] = lr;
        return C::Eligible(m, r, {play, box, 0x2a32, 100}, 100, N::notices);
    };
    assert(early(0x25ac84) && !early(0x2b4b38));
    m.words[state] = 0x47;
    assert(!early(0x25ac84));
}

int main(int argc,char** argv) {
    if(argc==2 && std::string_view(argv[1])=="--localized-prompts") {
        PromptLocalizationChecks<Memory>();
        return 0;
    }
    NotebookIntroductionChecks();
    GearPhotoPoseChecks();
    CursorInterpolationChecks();
    SharedMessageChecks();
    MinimapParchmentChecks();
    ShopCursorChecks(argc>1?argv[1]:nullptr);
    {
        // Captured low/scaled Gear tabs must start hidden but be visible
        // during the first opening step, not only its final one or two steps.
        const float selected_top=219.36f,unselected_top=225.3f;
        const float travel=std::max(MM3D::MenuTabs::SlideClearance(19.7f,.62f,true),
                                    MM3D::MenuTabs::SlideClearance(21.3f,.64f,false));
        assert(selected_top+travel>=241.99f && unselected_top+travel>=242.f);
        assert(selected_top+.75f*travel<240.f);
        assert(unselected_top+.5f*travel<240.f);
        assert(selected_top+travel/3.f<240.f && unselected_top+travel/3.f<240.f);
        // Selected tabs need enough clearance for the lifted face and rim at
        // every supported scale, including a tab moved above the defaults.
        for(float scale:{.25f,1.f,2.f})for(float y:{-40.f,0.f,20.f}) {
            const float top=204.f+y-7.f*scale;
            assert(std::abs(top+MM3D::MenuTabs::SlideClearance(y,scale,true)-242.f)<.001f);
        }
        assert(MM3D::MenuTabs::SlideClearance(100.f,1.f,false)==0.f);
        MM3D::MenuTabs::SlideTiming timing;
        assert(timing.Apply(1,1)==1);
        const auto entering=timing.Apply(1,.5f);
        assert(entering<.5f && entering>.4f);
        assert(timing.Apply(1,.5f)==entering); // Repeated draw keeps direction.
        assert(timing.Apply(1,0)==0);
        const auto exiting=timing.Apply(1,.5f);
        assert(exiting>.5f && exiting<.6f);
        assert(timing.Apply(1,.5f)==exiting);
        assert(timing.Apply(1,1)==1);
        assert(timing.Apply(2,.5f)==entering); // New page starts opening.
    }
    {
        Memory m;Hook hook;
        const auto manager=m.Alloc(0x24);
        std::array<U32,6> queues{};
        for(unsigned i=0;i<6;++i){queues[i]=m.Alloc(0x848);m.words[manager+8+4*i]=queues[i];}
        const auto world=m.Layout("UpWorldMapHud"),background=m.Layout("UpWorldMapBG"),
            title=m.Layout("SubMenuTitle"),gear=m.Layout("MenuCollect");
        m.Queue(queues[2],{world,title});
        const auto before=m.words;
        assert(hook.SubmittedInterpolationOwner(m,manager)==world);
        assert(m.words==before); // Ownership inspection cannot mutate guest state.
        assert(hook.SubmittedInterpolationOwner(m,manager,true)==world);
        MM3D::InventoryInterpolation::Publish(42,3,hook.SubmittedInterpolationOwner(m,manager),
            hook.SubmittedInterpolationOwner(m,manager,true));
        assert(MM3D::InventoryInterpolation::Owner(42,3,true)==world);
        assert(MM3D::InventoryInterpolation::Owner(43,3,true)==world);
        assert(!MM3D::InventoryInterpolation::Owner(44,3,true));
        assert(!MM3D::InventoryInterpolation::Owner(42,4,true));
        assert(MM3D::CpuInterpolation::CaptureShader(0x9b343fea686d98e0ULL,
            0xac22b79e29209c01ULL,24,1,42,3)); // Map banner retains CPU replay inputs.
        m.Queue(queues[2],{background,title});
        assert(!hook.SubmittedInterpolationOwner(m,manager));
        MM3D::InventoryInterpolation::Publish(43,3,hook.SubmittedInterpolationOwner(m,manager));
        assert(!MM3D::InventoryInterpolation::Owner(43,3,true));
        assert(!MM3D::CpuInterpolation::CaptureShader(0x9b343fea686d98e0ULL,
            0xac22b79e29209c01ULL,24,1,43,3));
        m.Queue(queues[2],{gear}); // Wrong queue cannot leak into the next queue's scan.
        assert(!hook.SubmittedInterpolationOwner(m,manager));
        m.Queue(queues[2],{world});m.words[queues[2]+0x844]=2;
        assert(!hook.SubmittedInterpolationOwner(m,manager)); // Inconsistent queue rejected.
        m.Queue(queues[2],{});
        m.Queue(queues[3],{gear});
        assert(hook.SubmittedInterpolationOwner(m,manager)==gear);
        assert(!hook.SubmittedInterpolationOwner(m,manager,true));
        m.Queue(queues[3],{});m.Queue(queues[5],{m.Layout("MenuMapDungeon")});
        assert(hook.SubmittedInterpolationOwner(m,manager)!=0);
        assert(!hook.SubmittedInterpolationOwner(m,manager,true));
        m.Queue(queues[5],{});
        const auto double_time=m.Layout("LapTimeSong");
        m.Queue(queues[3],{double_time});
        assert(hook.SubmittedInterpolationOwner(m,manager)==double_time);
        assert(!hook.SubmittedInterpolationOwner(m,manager,true));
        m.Queue(queues[3],{});
        assert(!hook.SubmittedInterpolationOwner(m,manager));
        m.Queue(queues[1],{world});
        assert(!hook.SubmittedInterpolationOwner(m,manager)); // No stale or background-only owner.
    }
    if(argc>1){
        namespace H=MM3D::HudButtons;
        std::ifstream f(argv[1],std::ios::binary);Memory code;
        for(U32 pc=0x7d40e8;pc<=0x7d44e8;pc+=4){f.seekg(pc-0x100000);U32 word=0;f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[pc]=word;}
        assert(H::VisibilityCodeMatches(code));
        for(unsigned i=0;i<H::VisibilityPCs.size();++i){auto pc=H::VisibilityPCs[i],word=*code.Read(pc);
            assert(H::VisibilityInstruction(pc,word)==(i==1||i==4?0xe35c0002:0xe35c0001));
            assert(H::VisibilityInstruction(pc,word^1)==(word^1));}
        for(unsigned i=0;i<H::DisplayPCs.size();++i)
            assert(H::VisibilityInstruction(H::DisplayPCs[i],*code.Read(H::DisplayPCs[i]))==H::DisplayReplacements[i]);
        code.words[0x7d42f8]^=1;assert(!H::VisibilityCodeMatches(code));
    }

    PauseIconChecks();
    PauseTabSwitchFocusChecks();
    EquipFlashChecks();
    EmptyButtonOpacityChecks();
    ItemLabelOrderChecks();
    ItemNumberChecks();
    OpeningCursorChecks();
    OpeningLayerChecks();
    NotebookEventCardFocusChecks();
    ScheduleMotionChecks();BannerClockMotionChecks();
    NotebookEventScrollChecks();
    NotebookCloseStartChecks();
    PauseAtlasSeamChecks();
    NativeMenuRateChecks(argc > 1 ? argv[1] : nullptr);
    SmallGameplayMapChecks();
    FlipPeakChecks();
    HudButtonChecks();
    MirroredItemBackgroundChecks();
    FullscreenEffectsChecks();
    SongResetChecks();
    BannerChecks();
    DoubleTimeChecks();
    CutsceneFovChecks();
    MM3D::NotebookRows::show_tenth_row=true;
    NotebookMixedRowsChecks();
    NotebookExtendedRowsChecks();
    MM3D::NotebookRows::show_tenth_row=false;
    NotebookLastColorChecks();
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    NotebookReplayChecks();
#endif
    NotebookVerticalSelectionChecks();
    NotebookCategoryArrowChecks();
    NotebookScrollbarChecks();
    HeaderShadowChecks();
    InventoryShadowChecks();
    ExpandedPanelShadowChecks();
    DungeonMapShadowChecks();
    DungeonMapChecks();
    SharedHeaderChecks();
    MaskFlightChecks();
    MinigameHudChecks();
    MagicBorderChecks();
    SongEffectChecks();
    SongListChecks();
    GearTransitionChecks();
    FileSelectPresentationChecks();
    if(argc>1) {
        std::ifstream f(argv[1],std::ios::binary);Memory code;
        for(U32 at: {PCs[0],PCs[1],PCs[2],PCs[3],0x1262f8u,0x59e3f4u}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        for(auto [at,word]:std::array<std::pair<U32,U32>,4>{{{MM3D::SongList::NavPC,MM3D::SongList::NavWord},{MM3D::SongList::NavPC+4,0x0a000002},{MM3D::SongList::NavPC+8,0xe1a01007},{MM3D::SongList::NavPC+12,0xe1a00004}}}) {
            U32 value=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&value),4);assert(f&&value==word);code.words[at]=value;
        }
        assert(MM3D::SongList::CodeMatches(code));
        for(U32 at:{0x596c24u,0x596cb8u,0x596cbcu,0x594480u,0x596c20u,0x596cb4u,0x594484u,0x36e294u,0x175c30u,0x596cecu,0x596ce8u,0x596ff4u}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        for(U32 at:MM3D::DungeonMap::PCs) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        for(auto [at,expected]:MM3D::DungeonMap::ZoomGuards) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f&&word==expected);code.words[at]=word;
        }
        for(auto [at,expected]:MM3D::DungeonMap::OverviewCursorGuards) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f&&word==expected);code.words[at]=word;
        }
        for(const auto guards:{std::span<const std::pair<U32,U32>>(MM3D::DungeonMap::DetailSites),
                               std::span<const std::pair<U32,U32>>(MM3D::DungeonMap::DetailGuards)}) {
            for(auto [at,expected]:guards) {
                U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f&&word==expected);code.words[at]=word;
            }
        }
        for(auto [load,ret]:MM3D::DungeonMap::MarkerSites)for(U32 at:{load,ret-4}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        for(U32 at:{0x59d020u,0x59d024u,MM3D::DungeonMap::MarkerOutput}){
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::DungeonMap::CodeMatches(code));
        code.words[MM3D::DungeonMap::PCs[0]]^=1;assert(!MM3D::DungeonMap::CodeMatches(code));

        for(auto load:MM3D::SongEffect::Loads)for(U32 at:{load.pc,load.pc+4,load.literal}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::SongEffect::CodeMatches(code));
        assert(CodeMatches(code));
        for(U32 at:{OpeningCursorPC,0x5c2504u,0x59e750u,0x59e7a8u,0x59f960u,0x59f9bcu,
                    0x5c2650u,0x5c2654u,0x5c2658u,0x5c25d4u,0x5a15b8u,0x5a15c0u}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(CodeMatches(code,OpeningCursorPC));
        for(U32 at:{GearOpeningCursorPC,0x5a699cu,0x5a5f94u,0x5a5fa4u}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(CodeMatches(code,GearOpeningCursorPC));
        assert(Instruction(GearOpeningCursorPC,*code.Read(GearOpeningCursorPC))==(0xef000000u|GearOpeningCursorSVC));
        code.words[0x59f9bc]^=1;
        assert(!CodeMatches(code,OpeningCursorPC));
        for(auto [at,expected]:MM3D::InventoryNavigation::Guards) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::InventoryNavigation::CodeMatches(code));
        code.words[MM3D::InventoryNavigation::VerticalPC]^=1;assert(!MM3D::InventoryNavigation::CodeMatches(code));
        for(auto [at,expected]:MM3D::NotebookPrompt::AvailabilityCode) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::NotebookPrompt::AvailabilityCodeMatches(code));
        for(auto [at,expected]:MM3D::NativeStartup::FadeGuards) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::NativeStartup::FadeCodeMatches(code));
        for(U32 at: MM3D::ItemPreview::PCs) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        for(U32 at: {0x5c2510u,0x5c27e0u,0x1122e0u,0x1122e8u,0x112300u,MM3D::ItemPreview::NextModel,0x5a6b48u,0x5a5fccu}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::ItemPreview::CodeMatches(code));
        for(U32 at:{0x7cf16cu,0x7cf170u,0x7cf174u,0x7cf178u,0x7cf180u,0x7d08f8u}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::CameraLive::DialogueCameraCodeMatches(code));
        const auto patched=MM3D::CameraLive::DialogueCameraInstruction(0x7cf174,code.words[0x7cf174]);
        assert(patched==0x13530001);
        for(U32 mode=0;mode<64;++mode) {
            const bool before=mode==31||mode-9<=2;
            const bool after=mode==31||mode-9<=(patched&255);
            assert(mode==11?(before&&!after):(before==after));
        }
        code.words[0x7cf16c]^=1;assert(!MM3D::CameraLive::DialogueCameraCodeMatches(code));
        assert(MM3D::CameraLive::DialogueCameraInstruction(0x7cf174,0x13530003)==0x13530003);

        for(U32 at:{0x5bc790u,0x5bc78cu,0x5bc794u,0x5bc7a8u,0x5bc7b0u}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::NativeItemPresent::IntroCodeMatches(code));
        {
            namespace P=MM3D::NativeItemPresent;
            for (U32 at : {P::ShiroIntroPC, 0x569d28u, 0x569d2cu, 0x569d90u, 0x569f48u,
                           0x5bc710u, 0x5bc718u}) {
                U32 word = 0;
                f.seekg(at - 0x100000);
                f.read(reinterpret_cast<char*>(&word), 4);
                assert(f);
                code.words[at] = word;
            }
            assert(P::ShiroIntroInstruction(code, P::ShiroIntroPC, code.words.at(P::ShiroIntroPC)) == 0xe320f000u);
            for(U32 at:{P::MaskIntroBranch,0x63a64cu,0x5bd728u,0x5bd72cu,0x5bd740u,0x5bd744u,0x5bd83cu,0x5bd844u}) {
                U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
            }
            assert(P::MaskIntroInstruction(code,P::MaskIntroBranch,code.words.at(P::MaskIntroBranch))==0xe320f000);
            code.words.at(0x5bd844)^=1;
            assert(P::MaskIntroInstruction(code,P::MaskIntroBranch,P::MaskIntroWord)==P::MaskIntroWord);
        }
        code.words[0x5bc790]^=1;assert(!MM3D::NativeItemPresent::IntroCodeMatches(code));

        for(U32 at=MM3D::NativeNotebook::PC;at<=MM3D::NativeNotebook::PC+12;at+=4) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::NativeNotebook::CodeMatches(code));
        for(U32 at:{0x7d04b0u,0x7d04b8u,0x7d04c4u,0x7d04c8u,0x7d04ccu,0x7d04d0u,0x7d04dcu,0x7d04e0u,0x5ac8a4u,0x5ac8dcu,0x5ac93cu,0x7d04ecu,0x7d04f0u}) {
            U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;
        }
        assert(MM3D::NativeNotebook::MapCodeMatches(code));
        assert(MM3D::NativeNotebook::MapInstruction(0x7d04c4,0xe3130004)==0xefffffd2);
        code.words[0x7d04cc]^=1;
        assert(!MM3D::NativeNotebook::MapCodeMatches(code));
        code.words[0x7d04cc]^=1;
    }
    if(argc>1) {
        std::ifstream f(argv[1],std::ios::binary);Memory code;
        auto read=[&](U32 at){U32 word=0;f.seekg(at-0x100000);f.read(reinterpret_cast<char*>(&word),4);assert(f);code.words[at]=word;};
        namespace Rows=MM3D::NotebookRows;
        namespace Distance=MM3D::CameraDistance;
        for(U32 at=Distance::QueryPC-4;at<=Distance::ResultPC+24;at+=4)read(at);
        assert(Distance::OrbitQueryMatches(code));
        code.words[Distance::ResultPC+20]^=1;
        assert(!Distance::OrbitQueryMatches(code));
        for(U32 at:{Rows::RefreshPagePC-4,Rows::RefreshPagePC,Rows::RefreshPagePC+4,Rows::RefreshPagePC+8,0x5aa838u,0x161ae8u})read(at);
        for(U32 at:{0x5b11ecu,0x5b1198u,0x5b111cu,0x5b116cu,0x5ab144u,0x5b378cu,0x5b37a8u,
                    Rows::MarkPC,Rows::SyncPC-4,Rows::SyncPC,Rows::SyncPC+4,Rows::SyncPC+8,
                    Rows::EnterPC-8,Rows::EnterPC-4,Rows::EnterPC,Rows::EnterPC+4,
                    Rows::ExitPC-4,Rows::ExitPC,Rows::ExitPC+4})read(at);
        assert(Rows::CodeMatches(code));
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        for (U32 at : {Rows::IdlePC-4, Rows::IdlePC, Rows::IdleResume, 0x5ab494u,
                       0x5ab538u, Rows::ExitPC+8, 0x5b21c0u, Rows::AcknowledgePC})
            read(at);
        assert(Rows::CodeMatches(code, Rows::IdlePC));
        assert(Rows::Instruction(Rows::IdlePC, code.words[Rows::IdlePC]) == (0xef000000 | Rows::IdleSVC));
        assert(Rows::Instruction(Rows::AcknowledgePC, code.words[Rows::AcknowledgePC]) ==
               (0xef000000 | Rows::AcknowledgeSVC));
        code.words[Rows::AcknowledgePC] ^= 1;
        assert(!Rows::CodeMatches(code, Rows::IdlePC));
        assert(Rows::CodeMatches(code));
        code.words[Rows::AcknowledgePC] ^= 1;
#endif
        for(U32 at=Rows::CloseStartPC-8;at<=Rows::CloseStartPC+16;at+=4)read(at);
        assert(Rows::CodeMatches(code,Rows::CloseStartPC));
        code.words[Rows::CloseStartPC+16]^=1;assert(!Rows::CodeMatches(code,Rows::CloseStartPC));
        for(auto p:MM3D::ScheduleRows::Patches)read(p.pc);
        for(U32 at:{0x5abbf8u,0x5abc00u,0x5b24c0u,0x5b24c8u,0x5b2614u,0x5b261cu,0x5ac0a4u,0x5ac124u})read(at);
        assert(MM3D::ScheduleRows::CodeMatches(code));
        code.words[0x5b261c]^=1;assert(!MM3D::ScheduleRows::CodeMatches(code));
    }
    {
        using namespace MM3D::ScheduleRows;
        // Every selection and both ends, including short/empty character lists.
        for(int count=1;count<=28;++count)for(int selected=0;selected<count;++selected)
            for(int requested=-2;requested<=count+2;++requested) {
                int first=Window(requested,selected,count);
                assert(first>=0&&first<=std::max(0,count-8));
                assert(selected>=first&&selected<first+8);
                int attached=0;
                for(int i=0;i<count;++i)if(i>=first&&i<first+8){assert(i-first>=0&&i-first<8);++attached;}
                assert(attached==std::min(count,8));
            }
        Memory m;MM3D::ScheduleRows::Hook h;MM3D::NativeInventory::Hook helper;
        auto owner=m.Alloc(0x800),up=m.Layout("UpSchedule"),cursor=m.Layout("CursorScheFrame");
        auto all=m.Widget("all",37,74);m.words[all+0x40]=std::bit_cast<U32>(80.f);
        m.Children(cursor+8,{all});m.words[owner+0x54c]=all;m.words[owner+0x508]=cursor;m.words[owner+0x38]=up;
        for(unsigned i=0;i<8;++i)for(U32 offset:{0x4d8u,0x550u,0x570u})
            m.words[owner+offset+4*i]=offset==0x550?m.Layout("TextNew"):m.Widget("slot");
        m.words[owner+0xc]=0x1c180201;m.words[owner+0x10]=0x991b01;m.words[owner+0x14]=0x123400ff;
        h.Enter(m,owner);assert(h.owner==owner&&h.first==20&&h.selected==27);
        assert(m.words[owner+0xc]==0x1c140201&&m.words[owner+0x14]==0x123400ff);
        for(unsigned i=0;i<8;++i)assert(std::bit_cast<float>(m.words[m.words[owner+0x4d8+4*i]+0x40])==59.f+40.f*i);
        auto footer=m.Widget("display",0,0),ruler=m.Widget("current_time_pane1",46,54);
        m.Children(up+8,{footer,ruler});
        auto bar=m.Layout("ScrollBar"),middle=m.Widget("bb_pane01"),bottom=m.Widget("bb_pane02");
        auto thumb=m.Widget("bar_g"),top=m.Widget("bar00",388,41),strip=m.Widget("bar01",388,43),last=m.Widget("bar02",388,46);
        m.Children(bar+8,{middle,bottom,thumb});m.Children(thumb,{top,strip,last});m.words[owner+0x5c0]=bar;
        auto before=m.words;std::vector<MM3D::NativeInventory::Hook::Write> writes;
        assert(h.Expand(m,up,helper,writes));for(auto w:writes)m.Write(w.address,w.after);
        assert(std::bit_cast<float>(m.words[footer+0xfc])==160.f);
        assert(std::bit_cast<float>(m.words[bottom+0xfc])==160.f);
        assert(std::bit_cast<float>(m.words[last+0xfc])==392.f); // rendered cap ends one unit above anchor
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);assert(m.words==before);
        enlarge_selected=true;writes.clear();
        assert(h.Expand(m,up,helper,writes));for(auto w:writes)m.Write(w.address,w.after);
        assert(std::bit_cast<float>(m.words[footer+0xfc])==165.f);
        assert(std::bit_cast<float>(m.words[last+0xfc])==397.f);
        for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);assert(m.words==before);
        enlarge_selected=false;
        for(int count:{0,1,7,8,9,10,28})for(int first:{0,std::max(0,count-8)}) {
            h.total=count;h.first=first;writes.clear();
            assert(h.Expand(m,up,helper,writes));for(auto w:writes)m.Write(w.address,w.after);
            const float y=std::bit_cast<float>(m.words[top+0xfc]);
            const float end=std::bit_cast<float>(m.words[last+0xfc])-1.f;
            const float height=350.f*(count>8?8.f/float(count):1.f);
            assert(std::abs(end-y-height)<.001f);
            assert(std::abs(std::bit_cast<float>(m.words[strip+0xfc])+std::bit_cast<float>(m.words[strip+0xf4])-(end-1.5f))<.001f);
            if(first==0)assert(std::abs(y-41.f)<.001f);
            if(first==std::max(0,count-8))assert(std::abs(end-391.f)<.001f);
            for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
            assert(m.words==before);
        }
        // Recycling a New badge at the bottom of the expanded eight-row list
        // can leave its world matrix at its old/uninitialized origin. Badge
        // validation must never drop the footer/clock/scrollbar adjustments.
        for(int failure:{0,1,2,3}) {
            const auto original=m.words;
            const auto icon=m.words[owner+0x4d8+7*4],badge=m.words[owner+0x550+7*4];
            m.words[icon+0xfc]=std::bit_cast<U32>(299.f);
            if(failure==1)m.words[owner+0x550+7*4]=0;
            if(failure==2)m.words[badge+8+0xfc]=std::bit_cast<U32>(std::numeric_limits<float>::quiet_NaN());
            if(failure==3)m.Children(badge+8,{badge+8}); // failure after staging some writes
            before=m.words;writes.clear();
            assert(h.Expand(m,up,helper,writes));
            assert(m.words==before); // preparation is read-only
            for(auto w:writes)m.Write(w.address,w.after);
            assert(std::bit_cast<float>(m.words[footer+0xfc])==160.f);
            assert(std::abs(std::bit_cast<float>(m.words[ruler+0xf4])-337.f/177.f)<.0001f);
            if(failure==0)assert(std::bit_cast<float>(m.words[badge+8+0xfc])==299.f);
            else for(unsigned off=0xe0;off<0x100;off+=4)assert(m.words[badge+8+off]==before[badge+8+off]);
            for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
            assert(m.words==before);
            m.words=original;
        }
        h.total=28;h.first=20;
        // Schedule exit: all eight visible slots, including the untracked
        // native buffer slot, move left with badges/seals and restore exactly.
 auto player=m.Alloc(0x20),anim=m.Alloc(0x20);m.words[owner+0x5c4]=player;m.words[player+0xc]=anim;m.words[anim+8]=m.String("out_up_schedule_anim");
 for(float t:{2.f,3.f,4.5f,6.f,8.f,10.f}) {
  for(unsigned i=0;i<8;++i) {
   float x=i<7?400.f*std::clamp((t-float(i+2))/2.f,0.f,1.f):0.f;
   for(U32 off:{0x4d8u,0x550u,0x570u}) {auto p=m.words[owner+off+4*i]+(off==0x550?8:0);m.words[p+0x3c]=std::bit_cast<U32>(0.f);m.words[p+0xec]=std::bit_cast<U32>(x);}
  }
  before=m.words;writes.clear();assert(h.Expand(m,up,helper,writes));for(auto w:writes)m.Write(w.address,w.after);
  for(unsigned i=0;i<8;++i) for(U32 off:{0x4d8u,0x550u,0x570u}) {auto p=m.words[owner+off+4*i]+(off==0x550?8:0);float expected=-400.f*std::clamp((t-(2.f+6.f*i/7.f))/2.f,0.f,1.f);assert(std::abs(std::bit_cast<float>(m.words[p+0xec])-expected)<.001f);}
  for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);assert(m.words==before);
 }
        m.words[owner+0x5c4]=0;
        // Local cursor Y need not describe the rendered Y: native animation
        // bakes offsets into the base transform. Reproduce both directions of
        // the observed one-row error, including initial and last selections.
        for(int first:{0,20})for(int row=0;row<8;++row)for(int day:{0,1,3,5})
            for(float scale:{.6f,1.f})for(float drift:{-40.f,40.f,120.f}) {
                h.first=first;m.words[owner+0x10]=U32((first+row)<<8)|U32(day);
                const auto anchor=m.words[owner+0x4d8+4*row];
                const float row_y=30.f+(59.f+row*40.f)*scale;
                m.words[anchor+0xfc]=std::bit_cast<U32>(row_y);
                m.words[anchor+0xf4]=std::bit_cast<U32>(scale);
                m.words[all+0x40]=std::bit_cast<U32>(0.f);
                m.words[all+0xfc]=std::bit_cast<U32>(row_y+drift);
                before=m.words;writes.clear();assert(h.Expand(m,cursor,helper,writes));
                for(auto w:writes)m.Write(w.address,w.after);
                const float expected=row_y+(day==0?-3.f:-6.f)*scale;
                assert(std::abs(std::bit_cast<float>(m.words[all+0xfc])-expected)<.0001f);
                assert(m.words[all+0xec]==before[all+0xec]);
                for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
                assert(m.words==before);
            }
        // Pending top commits once, exact same positions on repeated population.
        m.words[owner+0x14]=0x12340003;m.words[owner+0x10]=0x00000601;h.Enter(m,owner);
        assert(h.first==3&&m.words[owner+0x14]==0x123400ff);before=m.words;h.Enter(m,owner);assert(m.words==before);
        m.words[owner+0xc]=0x00000201;m.words[owner+0x10]=0;h.Enter(m,owner);assert(h.total==0&&h.first==0);
        // Invalid ownership/partial slots must make no writes.
        m.words[owner+0x4dc]=0;before=m.words;h.Enter(m,owner);assert(!h.owner&&m.words==before);
    }
    // Both notebook pages share the Schedule track bounds and retain thumb fractions.
    {
 Memory m;MM3D::NativeNotebook::Hook h; h.frame[0]={-47.6f,9.6f,.69f};h.frame[3]={-7.8f,18.6f,.6f};h.frame[8]={179.6f,0,1}; h.schedule_rows.layout=1;
 for(bool events:{false,true})for(float fraction:{0.f,.5f,1.f}){
  auto l=m.Layout(events?"UpQuestlist":"UpSchedule"),all=m.Widget("all"),bar=m.Widget("scroll_bar_l");m.Children(l+8,{all});m.Children(all,{bar});
  auto a=m.Widget("bb_pane00"),b=m.Widget("bb_pane02"),thumb=m.Widget("bar_g");m.Children(bar,{a,b,thumb});
  auto put=[&](U32 at,float v){m.words[at]=std::bit_cast<U32>(v);};
  for(auto n:{a,b}){auto g=m.Alloc(0x40);m.words[n+0x28]=g;put(g+0x14,384);put(g+0x18,n==a?40:228);put(g+0x20,8);put(g+0x24,4);}
  float extension=events?87.f:160.f;put(b+0xfc,extension);put(thumb+0xec,388);put(thumb+0xfc,40+(192+extension)*fraction);
  auto original=m.words;std::vector<MM3D::NativeInventory::Hook::Write>writes;assert(h.ScrollbarPosition(m,l,writes));for(auto w:writes)m.Write(w.address,w.after);
  auto pose=h.Mapping(events?0:3);auto value=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
  assert(std::abs(pose.tx+pose.xx*(value(a+0xec)+384*value(a+0xe0))-402.2f)<.001f);
  assert(std::abs(pose.ty+pose.yy*(value(a+0xfc)+40*value(a+0xf4))-42.6f)<.001f);
  assert(std::abs(pose.ty+pose.yy*(value(b+0xfc)+232*value(b+0xf4))-229.8f)<.001f);
  assert(std::abs(pose.ty+pose.yy*value(thumb+0xfc)-(42.6f+187.2f*fraction))<.001f);
  for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);assert(m.words==original);
 }
    }
    Memory m;Hook hook;buttons_enabled=false;
    masks_x=7;masks_y=-3;masks_scale=1.2f; // Must not alter any Items checks below.
    auto page=m.Alloc(0x200),panel=m.Layout("MenuItem"),all=m.Widget("all");m.Children(panel+8,{all});
    std::vector<U32> branches;
    for(auto name:{"set_frame3_g","set_frame2_g","set_frame1_g","set_frame0_g","item_set_pos_g","btn_item_omen_g","btn_return_l","item_panel_g","right_item_set_l"})
        branches.push_back(m.Widget(name,100,60));
    m.Children(all,branches);m.words[page+0xc0]=panel;
    std::vector<U32> entries{panel};
    for(unsigned i=0;i<20;++i) {
        auto icon=m.Layout("ItemIconButton",32,28);m.words[page+0xd0+i*4]=icon;entries.push_back(icon);
        auto quantity=m.Widget("quantity",40,40);m.Children(icon+8,{quantity});
    }
    auto cursor=m.Layout("CursorItemCollect",32,28),sidebar_cursor=m.Layout("CursorItemCollect",280,28);
    m.words[page+8]=cursor;m.words[page+12]=sidebar_cursor;
    auto manager=m.Alloc(0x30),bottom=m.Alloc(0x848),top=m.Alloc(0x848);
    m.words[manager+28]=bottom;m.words[manager+20]=top;m.Queue(bottom,entries);
    // Native selection cursors use separate priority buckets from item icons.
    m.words[bottom+4+6*0x80]=cursor;m.words[bottom+0x804+6*4]=1;
    m.words[bottom+4+5*0x80]=sidebar_cursor;m.words[bottom+0x804+5*4]=1;
    m.words[bottom+0x844]+=2;
    hook.Capture(m,page);assert(hook.panel==panel);
    x=10;y=20;scale=.5f;const auto original=m.words;
    enabled=false;hook.Pass(m,manager,5);assert(m.words==original);
    enabled=true;hook.Pass(m,manager,5);assert(status==2&&routed_icons==20);
    assert(m.words[bottom+0x844]==2&&m.words[top+0x844]==22);
    assert(m.words[bottom+0x804+5*4]==1&&m.words[bottom+0x804+6*4]==0);
    assert(m.words[top+4+6*0x80]==cursor);
    const auto routed_memory=m.words;
    hook.Begin(m,panel);assert(m.words[branches[7]+0xd4]==14&&m.words[branches[8]+0xd4]==15);
    hook.End(m);assert(m.words==routed_memory);
    hook.Pass(m,manager,3);
    hook.Begin(m,cursor);assert(std::bit_cast<float>(m.words[cursor+8+0xec])==26.f);
    assert(std::bit_cast<float>(m.words[cursor+8+0xe0])==.5f);
    hook.End(m);assert(m.words==routed_memory);
    hook.Pass(m,manager,3);hook.Begin(m,panel);
    assert(m.words[branches[8]+0xd4]==14&&m.words[branches[7]+0xd4]==15);
    assert(std::bit_cast<float>(m.words[branches[7]+0xec])==60.f);
    assert(std::bit_cast<float>(m.words[branches[7]+0xfc])==50.f);
    hook.End(m);assert(m.words==routed_memory);
    hook.Begin(m,entries[1]);assert(std::bit_cast<float>(m.words[entries[1]+8+0xec])==26.f);
    hook.End(m);assert(m.words==routed_memory);
    // Moving focus to the sidebar retains both cursors on the original screen.
    m.words=original;m.words[cursor+0x44]=std::bit_cast<U32>(280.f);
    hook.Pass(m,manager,5);assert(status==2&&m.words[top+0x844]==21&&m.words[bottom+0x844]==3);
    // Insufficient native queue capacity must leave all original entries intact.
    m.words=original;auto unrelated=m.Layout("Other");m.Queue(top,std::vector<U32>(12,unrelated));
    const auto full=m.words;hook.Pass(m,manager,5);assert(status==3&&m.words==full);
    // An invalid render tree must not move icons off the original screen.
    m.words=original;m.words[all+0x18]=500;const auto invalid=m.words;
    hook.Pass(m,manager,5);assert(status==4&&m.words==invalid);
    // Horizontal sidebar: rotate background only, retain upright slots and cursor.
    m.words=original;
    std::array<U32,4> slots{};
    for(unsigned i=0;i<4;++i) {
        slots[i]=m.Layout("ItemIconButton",Hook::Anchors[i][0],Hook::Anchors[i][1]);
        m.words[page+0x2c+i*4]=slots[i];entries.push_back(slots[i]);
    }
    m.Queue(bottom,entries);m.words[bottom+0x844]+=2;
    m.words[sidebar_cursor+0x44]=std::bit_cast<U32>(292.f);
    m.words[sidebar_cursor+8+0xec]=std::bit_cast<U32>(292.f);
    auto background=m.Widget("panel_base_r0",256,0);
    auto frame=m.Widget("btn_x_g",276,78),label=m.Widget("disp_x_pane",267,67);
    m.Children(branches[8],{background,frame,label});
    hook.Capture(m,page);assert(hook.bar_ready);
    bar_enabled=true;bar_x=10;bar_y=20;bar_scale=.5f;bar_spacing=64;
    const auto row_original=m.words;
    hook.Pass(m,manager,5);assert(status==2);
    assert(m.words[top+0x844]==27&&m.words[bottom+0x844]==1);
    const auto row_routed=m.words;
    hook.Begin(m,panel);assert(m.words[branches[8]+0xd4]==14);hook.End(m);
    hook.Pass(m,manager,3);hook.Begin(m,panel);
    const auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
    assert(f(background+0xe0)==0&&f(background+0xf0)==-.5f);
    assert(f(background+0xec)==10&&f(background+0xfc)==52);
    assert(f(frame+0xe0)==.5f&&f(frame+0xe4)==0&&f(frame+0xf0)==0);
    assert(f(frame+0xec)==49.5f&&f(frame+0xfc)==27.5f);
    assert(f(label+0xec)==45&&f(label+0xfc)==22);
    hook.End(m);assert(m.words==row_routed);
    for(unsigned i=0;i<4;++i) {
        hook.Begin(m,slots[i]);assert(f(slots[i]+8+0xec)==26+i*32&&f(slots[i]+8+0xfc)==36);
        hook.End(m);assert(m.words==row_routed);
    }
    hook.Begin(m,sidebar_cursor);assert(f(sidebar_cursor+8+0xec)==26&&f(sidebar_cursor+8+0xfc)==36);
    hook.End(m);assert(m.words==row_routed);
    // Change content while the page is open. Only the letter and equipped items move.
    const U32 letter_geo=m.Alloc(0x7c);
    m.words[label+0x28]=letter_geo;
    m.words[letter_geo+0x20]=std::bit_cast<U32>(12.f);
    m.words[letter_geo+0x24]=std::bit_cast<U32>(10.f);
    const auto before_content=m.words;
    hook.bar_letters={4,-6,2};hook.bar_items={-6,8,1.5f};
    hook.Begin(m,panel);
    assert(f(letter_geo+0x20)==24 && f(letter_geo+0x24)==20 && f(letter_geo+0x14)==-6);
    assert(f(label+0xec)==47 && f(label+0xfc)==19 && f(frame+0xec)==49.5f && f(frame+0xe0)==.5f);
    hook.End(m);assert(m.words==before_content);
    for(unsigned i=0;i<4;++i) {
        hook.Begin(m,slots[i]);
        assert(f(slots[i]+8+0xec)==23+i*32 && f(slots[i]+8+0xfc)==40 && f(slots[i]+8+0xe0)==.75f);
        hook.End(m);
    }
    hook.Begin(m,sidebar_cursor);
    assert(f(sidebar_cursor+8+0xec)==26 && f(sidebar_cursor+8+0xfc)==36);
    hook.End(m);assert(m.words==before_content);
    hook.bar_letters={};hook.bar_items={};
    // Two independently queued equip-swap icons follow both visual endpoints.
    m.words=row_original;
    auto fly=entries[1],swap=slots[1];
    m.words[page+0xb4]=fly;m.words[page+0xb8]=swap;
    m.words[page+0x18]=0x00000105; // primary strip slot1, alternate grid col0/row0
    for(auto [at,value]:{std::pair{0x84u,292.f},{0x88u,95.f},{0x90u,32.f},{0x94u,28.f}})m.words[page+at]=std::bit_cast<U32>(value);
    m.words[bottom+4+7*0x80]=fly;m.words[bottom+8+7*0x80]=swap;m.words[bottom+0x804+7*4]=2;m.words[bottom+0x844]+=2;
    hook.Pass(m,manager,5);assert(status==2&&m.words[bottom+0x844]==1&&m.words[top+0x844]==27);
    hook.Pass(m,manager,3);
    for(float t:{0.f,.25f,.5f,1.f})for(auto icon:{fly,swap}) {
        const float px=292+t*(32-292),py=95+t*(28-95);
        m.words[icon+0x44]=m.words[icon+8+0xec]=std::bit_cast<U32>(px);
        m.words[icon+0x48]=m.words[icon+8+0xfc]=std::bit_cast<U32>(py);
        auto before=m.words;hook.Begin(m,icon);
        assert(std::abs(f(icon+8+0xec)-(58+t*(26-58)))<.001f);
        assert(std::abs(f(icon+8+0xfc)-(36+t*(34-36)))<.001f);
        hook.End(m);assert(m.words==before);
    }
    // A then X/Y uses a separate +6c ItemIcon copied into +b4 by 5c116c.
    // It is neither a grid/slot wrapper nor an embedded icon.
    for(unsigned slot:{1u,2u}) {
        m.words=row_original;
        auto button_fly=m.Layout("ItemIcon",32,28);
        m.words[page+0x6c]=button_fly;m.words[page+0xb4]=button_fly;m.words[page+0xb8]=0;
        m.words[page+0x18]=5|(slot<<8);
        const float ex=Hook::Anchors[slot][0],ey=Hook::Anchors[slot][1];
        for(auto [at,value]:{std::pair{0x84u,ex},{0x88u,ey},{0x90u,32.f},{0x94u,28.f}})
            m.words[page+at]=std::bit_cast<U32>(value);
        m.words[bottom+4+7*0x80]=button_fly;m.words[bottom+0x804+7*4]=1;++m.words[bottom+0x844];
        hook.Pass(m,manager,5);
        assert(status==2&&m.words[bottom+0x844]==1&&m.words[top+0x844]==28);
        assert(m.words[top+4+7*0x80]==button_fly);
        hook.Pass(m,manager,3);
        for(float t:{0.f,.25f,.5f,1.f}) {
            m.words[button_fly+0x44]=m.words[button_fly+8+0xec]=std::bit_cast<U32>(32+t*(ex-32));
            m.words[button_fly+0x48]=m.words[button_fly+8+0xfc]=std::bit_cast<U32>(28+t*(ey-28));
            auto before=m.words;hook.Begin(m,button_fly);
            assert(std::abs(f(button_fly+8+0xec)-(26+t*slot*32))<.001f);
            assert(std::abs(f(button_fly+8+0xfc)-(34+t*2))<.001f);
            hook.End(m);assert(m.words==before);
        }
    }
    m.words=row_original;bar_enabled=false;hook.Pass(m,manager,5);
    assert(status==2&&m.words[top+0x844]==22&&m.words[bottom+0x844]==6);
    // Independently transform the menu buttons, their backing art and nested Return layout.
    m.words=row_original;
    auto masks_button=m.Widget("btn_omen_l"),items_button=m.Widget("btn_item_l");
    auto masks_face=m.Widget("pressed",66,208),items_face=m.Widget("pressed",154,204);
    auto masks_back=m.Widget("bb_item_omen_pane00",64,206),items_back=m.Widget("bb_item_omen_pane01",160,206);
    m.Children(masks_button,{masks_face});m.Children(items_button,{items_face});
    m.Children(branches[5],{masks_button,items_button,items_back,masks_back});
    auto return_layout=m.Layout("Return",0,202);
    m.words[branches[6]+0x20]=return_layout;
    buttons_enabled=true;
    buttons[0].x=10;buttons[0].y=-20;buttons[0].scale=.75f;
    buttons[1].x=20;buttons[1].y=-10;buttons[1].scale=.5f;
    buttons[2].x=100;buttons[2].y=-30;buttons[2].scale=1.25f;
    const auto before_buttons=m.words;
    hook.Pass(m,manager,5);assert(status==2);
    const auto buttons_routed=m.words;
    hook.Begin(m,panel);
    assert(m.words[branches[5]+0xd4]==14&&m.words[branches[6]+0xd4]==14);
    hook.End(m);assert(m.words==buttons_routed);
    hook.Pass(m,manager,3);hook.Begin(m,panel);
    assert(m.words[branches[5]+0xd4]==15&&m.words[branches[6]+0xd4]==15);
    assert(f(masks_face+0xec)==85&&f(masks_face+0xfc)==197&&f(masks_face+0xe0)==.5f);
    assert(f(masks_back+0xec)==84&&f(masks_back+0xfc)==196);
    assert(f(items_face+0xec)==254&&f(items_face+0xfc)==174&&f(items_face+0xe0)==1.25f);
    assert(f(items_back+0xec)==261.5f&&f(items_back+0xfc)==176.5f);
    assert(f(return_layout+8+0xec)==10&&f(return_layout+8+0xfc)==182&&f(return_layout+8+0xe0)==.75f);
    hook.End(m);assert(m.words==buttons_routed);
    // Delayed native button motion is replaced by the grid phase, at both endpoints
    // and mid-transition; distinct button scales must cancel native Y correctly.
    for(float phase:{0.f,.25f,.5f,1.f})for(float native_y:{0.f,20.f,40.f}) {
        m.words=buttons_routed;
        for(auto node:{branches[5],masks_button,items_button,masks_back,items_back,masks_face,items_face})
            m.words[node+0xfc]=std::bit_cast<U32>(f(node+0xfc)+native_y);
        m.words[branches[5]+0xfc]=std::bit_cast<U32>(native_y);
        const auto before=m.words;
        hook.slide_active=true;hook.slide_remaining=phase;
        hook.Begin(m,panel);
        const float down=254*phase;
        assert(std::abs(f(masks_face+0xfc)-(197+down))<.001f);
        assert(std::abs(f(items_face+0xfc)-(174+down))<.001f);
        hook.End(m);assert(m.words==before);
    }
    hook.slide_active=false;hook.slide_remaining=0;
    // Unknown button trees fail before moving the grid or buttons between queues.
    m.words=before_buttons;m.words[branches[5]+0x18]=3;
    const auto invalid_buttons=m.words;hook.Pass(m,manager,5);
    assert(status==4&&m.words==invalid_buttons);
    m.words=before_buttons;buttons_enabled=false;hook.Pass(m,manager,5);
    assert(status==2);hook.Begin(m,panel);
    assert(m.words[branches[5]+0xd4]==15&&m.words[branches[6]+0xd4]==15);hook.End(m);
    // Shared brown backdrop moves from bottom pass 4 to early top pass 0,
    // only while this Items panel is actually submitted.
    m.words=original;
    auto bg=m.Layout("CommonBottomBg"),left=m.Widget("common_bottom_bg_pane0",0,0),right=m.Widget("common_bottom_bg_pane1",160,0);
    m.Children(bg+8,{left,right});m.words[page+4]=bg;
    auto bottom_bg=m.Alloc(0x848),top_bg=m.Alloc(0x848);
    m.words[manager+24]=bottom_bg;m.words[manager+8]=top_bg;
    m.Queue(bottom_bg,{bg});auto screenshot=m.Layout("CommonUpBg");m.Queue(top_bg,{screenshot});
    hook.Capture(m,page);assert(hook.background==bg);
    background_enabled=true;background_pose.x=12;background_pose.y=30;background_pose.scale=.75f;
    for (auto pane : {left,right}) {
        for (U32 off : {0x128u,0x12cu,0x130u}) m.words[pane+off]=std::bit_cast<U32>(.75f);
        m.words[pane+0x134]=std::bit_cast<U32>(.375f);
    }
    background_darkness=.5f;
    inventory_background_y_offset=-8.25f;
    const auto bg_original=m.words;
    hook.Pass(m,manager,4);assert(hook.routed_background==bg);
    assert(m.words[bottom_bg+0x844]==0&&m.words[top_bg+0x844]==3);
    assert(m.words[top_bg+4+15*0x80]==bg&&m.words[top_bg+4+0x80]==screenshot);
    hook.Pass(m,manager,5);hook.Pass(m,manager,0);
    const auto bg_and_grid=m.words;
    hook.Begin(m,bg);assert(f(left+0xec)==12&&f(left+0xfc)==21.75f);
    assert(f(right+0xec)==132&&f(right+0xfc)==21.75f&&f(right+0xe0)==.75f);
    for (auto pane : {left,right}) {
        for (U32 off : {0x128u,0x12cu,0x130u}) assert(f(pane+off)==.375f);
        assert(f(pane+0x134)==.375f);
    }
    hook.End(m);assert(m.words==bg_and_grid);
    hook.Begin(m,bg);assert(f(left+0xec)==12&&f(left+0xfc)==21.75f-240*.75f);
    assert(f(left+0x128)==.375f && f(right+0x128)==.375f);
    hook.End(m);assert(m.words==bg_and_grid);
    assert(background_pose.y.load()==30.f);
    inventory_background_y_offset=0.f;
    background_darkness=0.f;
    // Closing Items can recycle its panel address for Map. Even with that
    // address submitted again, the shared brown backdrop must remain native.
    m.words=bg_original;
    const auto map_resource=m.Alloc(0x20);
    m.words[map_resource+0x18]=m.String("MenuMap");
    m.words[panel+4]=map_resource;
    const auto map_frame=m.words;
    hook.Pass(m,manager,4);
    assert(!hook.routed_background&&!hook.shadow_layout&&m.words==map_frame);
    hook.Pass(m,manager,5);
    assert(hook.routed.empty()&&m.words==map_frame);
    hook.Pass(m,manager,0);hook.Begin(m,bg);hook.End(m);
    assert(m.words==map_frame);
    m.words=bg_original;background_enabled=false;hook.Pass(m,manager,4);
    assert(!hook.routed_background&&m.words==bg_original);
    background_enabled=true;m.Queue(bottom,{});m.words[bottom+0x844]=2; // only the two cursors remain
    const auto no_items=m.words;hook.Pass(m,manager,4);assert(!hook.routed_background&&m.words==no_items);
    m.words=bg_original;m.words[top_bg+0x804+15*4]=32;m.words[top_bg+0x844]+=32;
    for(unsigned i=0;i<32;++i)m.words[top_bg+4+15*0x80+i*4]=screenshot;
    const auto bg_full=m.words;hook.Pass(m,manager,4);assert(!hook.routed_background&&m.words==bg_full);
    m.words=bg_original;m.words[bg+8+0x18]=500;
    const auto bg_invalid=m.words;hook.Pass(m,manager,4);assert(!hook.routed_background&&m.words==bg_invalid);
    m.words=bg_original;
    // Widen the captured-scene backdrop equally at both edges, without touching
    // height, alpha/visibility, ordinary layouts or the non-widescreen path.
    auto capture=m.Layout("UpCommonBG"),capture_all=m.Widget("all");
    auto left_group=m.Widget("picture_left_g"),right_group=m.Widget("picture_right_g");
    auto left_picture=m.Widget("picture_left_pane"),right_picture=m.Widget("picture_right_pane");
    m.Children(capture+8,{capture_all});m.Children(capture_all,{left_group,right_group});
    m.Children(left_group,{left_picture});m.Children(right_group,{right_picture});
    m.words[right_group+0xd4]=14; // native right-eye visibility stays hidden
    const auto capture_original=m.words;
    hook.Pass(m,manager,0);hook.Begin(m,capture,false);hook.End(m);assert(m.words==capture_original);
    hook.Begin(m,capture,true);
    for(U32 pane:{left_picture,right_picture}) {
        assert(std::abs(f(pane+0xec)+13.333333f)<.0001f);
        assert(std::abs(400*f(pane+0xe0)+f(pane+0xec)-413.333333f)<.0001f);
        assert(f(pane+0xf4)==1&&f(pane+0xfc)==0);
    }
    assert(m.words[right_group+0xd4]==14);
    hook.End(m);assert(m.words==capture_original);
    hook.Pass(m,manager,3);hook.Begin(m,capture,true);hook.End(m);assert(m.words==capture_original);
    // Scope previews to Items, with a shared model anchor for multipart items.
    MM3D::ItemPreview::Hook preview;
    auto controller=m.Alloc(16),owner=m.Alloc(0x180),context=m.Alloc(0x200);
    m.words[controller+4]=owner;m.words[owner+0x16c]=context;
    preview.Enter(m,page,controller);assert(preview.page==page&&preview.owner==owner);
    auto message=m.Layout("MessageWindow",0,0,0xa34),composition=m.Widget("all");
    m.Children(message+8,{composition});m.words[composition+8]=message+8;
    auto plate=m.Widget("plate"),text=m.Widget("text"),front=m.Widget("front");
    m.Children(composition,{front,text,plate});
    m.words[message+0x444]=context;m.words[message+0x3f4]=0x174c;
    assert(preview.Description(m,message));
    m.words[message+0x3f4]=0x1234;assert(!preview.Description(m,message));
    m.words[message+0x3f4]=0x174c;m.words[message+0x444]=context+4;
    assert(!preview.Description(m,message));m.words[message+0x444]=context;
    const auto bits=[](float f){return std::bit_cast<U32>(f);};
    m.words[composition+0x8c]=bits(200);m.words[composition+0x90]=bits(180);
    m.words[composition+0x98]=m.words[composition+0x9c]=bits(1);
    m.words[plate+0x98]=bits(1);
    MM3D::DialogueScale::scale=.9f;MM3D::DialogueScale::y_offset=12;
    MM3D::DialogueScale::background_width=1.4f;
    MM3D::DialogueScale::item_scale=.5f;MM3D::DialogueScale::item_x=60;MM3D::DialogueScale::item_y=-30;
    MM3D::DialogueScale::Hook description;
    MM3D::HudAdjustments::Options player_layout;
    player_layout.player.textbox_y=-8.75f;
    player_layout.player.textbox_scale=1.25f;
    MM3D::HudAdjustments::Apply(player_layout);
    description.Begin(m,message);
    assert(f(composition+0x98)==1.125f && f(composition+0x9c)==1.125f);
    assert(f(composition+0x8c)==200 && f(composition+0x90)==183.25f);
    description.End(m,message);
    description.Begin(m,message,preview.Description(m,message));
    assert(f(composition+0x98)==.5f&&f(composition+0x8c)==260&&f(composition+0x90)==150);
    assert(f(plate+0x98)==1.4f); // descriptions share the dialogue background width
    description.End(m,message);
    assert(f(composition+0x98)==1&&f(composition+0x8c)==200&&f(composition+0x90)==180);
    const MM3D::GearMenu::Pose present_pose{-40,25,.75f};
    description.Begin(m,message,false,false,&present_pose);
    assert(f(composition+0x98)==.75f&&f(composition+0x8c)==160&&f(composition+0x90)==205);
    assert(f(plate+0x98)==1.4f);description.End(m,message);
    assert(f(composition+0x98)==1&&f(composition+0x8c)==200&&f(composition+0x90)==180);
    description.Begin(m,message,true);
    assert(f(composition+0x98)==.5f&&f(composition+0x8c)==260&&f(composition+0x90)==150);
    description.End(m,message);
    // Dialogue, Items/Masks, Gear, and explicit description poses (Maps,
    // item-giving, song reset) share width while retaining their own text scale.
    for(float width:{1.f,1.25f,2.f})for(unsigned mode=0;mode<4;++mode) {
        MM3D::DialogueScale::background_width=width;
        description.Begin(m,message,mode==1||mode==2,mode==2,mode==3?&present_pose:nullptr);
        assert(f(plate+0x98)==width);
        assert(f(text+0x98)==0&&f(front+0x98)==0); // no glyph/foreground stretching
        description.End(m,message);assert(f(plate+0x98)==1.f);
    }
    MM3D::HudAdjustments::Apply({});
    // Gear's Pictograph description uses the dialogue advance icon, including
    // its saved position, stable pose and opt-in spring on a page advance.
    {
        namespace D=MM3D::DialogueScale;
        namespace I=MM3D::TextboxIndicator;
        auto wait=m.Widget("waitIcon"),face=m.Widget("e_waitIcon");
        m.Children(front,{wait});m.Children(wait,{face});
        m.words[wait+8]=front;m.words[face+8]=wait;
        m.words[wait+0x90]=bits(5);
        m.words[wait+0x98]=m.words[wait+0x9c]=bits(1);
        m.words[0x6b3724]=message;m.words[message+0x310]=face;
        m.words[message+0x3dc]=4;m.words[message+0x3f4]=0x170d;
        auto saved=I::Get(),opts=saved;
        opts.stable=true;opts.stable_y=-2;opts.scale=1;opts.speed=1;
        const float old_x=D::indicator_x.exchange(12),old_y=D::indicator_y.exchange(5);
        for(bool spring:{false,true}) {
            opts.spring=spring;I::Set(opts);
            description.Begin(m,message,true,true,nullptr,100000);
            assert(f(wait+0x8c)==12 && f(wait+0x90)==6);
            description.End(m,message);
            assert(f(wait+0x8c)==0 && f(wait+0x90)==5);
            description.advance.Press(message,100000,opts);
            description.Begin(m,message,true,true,nullptr,145000);
            assert(f(wait+0x98)==(spring?opts.small:1.f));
            description.End(m,message);
        }
        ++m.words[message+0x3f4];
        description.Begin(m,message,true,true,nullptr,150000);
        assert(f(wait+0x98)==1.f);
        description.End(m,message);
        // The Japanese editor offset adds to the shared Y on each draw, without
        // accumulating or changing the stored pose when switching regions.
        namespace R=MM3D::Region;
        const auto previous_title=R::active_title.load();
        opts.spring=false;
        for(bool stable:{false,true}) {
            opts.stable=stable;
            for(float offset:{0.f,3.5f,-2.f}) {
                opts.japanese_y_offset=offset;I::Set(opts);
                for(auto title:{R::Japan,R::USA,R::Europe}) {
                    R::active_title=title;
                    description.Begin(m,message);
                    const float base=stable?6.f:10.f;
                    assert(f(wait+0x8c)==12 && f(wait+0x90)==base+(title==R::Japan?offset:0.f));
                    description.End(m,message);
                    assert(f(wait+0x8c)==0 && f(wait+0x90)==5);
                }
            }
        }
        R::active_title=previous_title;
        D::indicator_x=old_x;D::indicator_y=old_y;I::Set(saved);
    }
    MM3D::DialogueScale::background_width=1.4f;
    auto matrix=m.Alloc(48);
    std::array<float,12> native{0,-2,0,0,2,0,0,1.25f,0,0,2,105.8f};
    for(unsigned i=0;i<12;++i)m.words[matrix+i*4]=bits(native[i]);
    MM3D::ItemPreview::model_scale=.5f;MM3D::ItemPreview::model_x=3;MM3D::ItemPreview::model_y=2;
    auto before_model=m.words;
    preview.ModelFrame(owner);preview.ModelBegin(m,owner,matrix);
    assert(f(matrix+4)==-1&&f(matrix+16)==1); // rotation retained
    assert(f(matrix+12)==3&&f(matrix+28)==-.75f&&f(matrix+44)==105.8f);
    preview.ModelEnd(m);assert(m.words==before_model);
    m.words[matrix+12]=bits(2);m.words[matrix+28]=bits(3.25f);
    before_model=m.words;preview.ModelBegin(m,owner,matrix);
    assert(f(matrix+12)==4&&f(matrix+28)==.25f); // second part shares first pivot
    preview.ModelEnd(m);assert(m.words==before_model);
    preview.ModelFrame(owner+4);preview.ModelBegin(m,owner+4,matrix);preview.ModelEnd(m);
    assert(m.words==before_model);
    preview.Leave(page);assert(!preview.Description(m,message));
    preview.ModelFrame(owner);preview.ModelBegin(m,owner,matrix);preview.ModelEnd(m);
    assert(m.words==before_model);
    description.Begin(m,message,preview.Description(m,message));
    assert(f(composition+0x98)==.9f&&f(composition+0x90)==192&&f(plate+0x98)==1.4f);
    description.End(m,message);
    auto masks=m.Layout("MenuMask");m.words[page+0xc0]=masks;
    preview.Enter(m,page,controller);assert(preview.page==page&&preview.owner==owner);
    preview.ModelFrame(owner);before_model=m.words;preview.ModelBegin(m,owner,matrix);
    assert(f(matrix+4)==-1&&f(matrix+12)==5);
    preview.ModelEnd(m);assert(m.words==before_model);
    assert(preview.Description(m,message));
    auto other=m.Layout("OtherMenu");m.words[page+0xc0]=other;
    preview.Enter(m,page,controller);assert(!preview.page);

    // Masks owns 24 icons, distinct panel branches, and the same cursor layouts.
    // In particular, selection of the last four masks must follow the grid.
    Memory mm;Hook mh;buttons_enabled=false;bar_enabled=false;
    auto mp=mm.Alloc(0x200),ml=mm.Layout("MenuMask"),ma=mm.Widget("all");
    mm.Children(ml+8,{ma});mm.words[mp+0xc0]=ml;
    std::vector<U32> mb;
    for(auto name:{"set_frame3_g","set_frame2_g","set_frame1_g","set_frame0_g","mask_set_pos_g","btn_item_omen_g","btn_return_l","mask_panel_g","right_item_set_l"})
        mb.push_back(mm.Widget(name,100,60));
    mm.Children(ma,mb);
    std::vector<U32> mi{ml};
    for(unsigned i=0;i<24;++i) {
        auto icon=mm.Layout("ItemIconButton",20.f+i*4,28);
        mm.words[mp+0xd0+i*4]=icon;mi.push_back(icon);
    }
    auto mc=mm.Layout("CursorItemCollect",112,28);mm.words[mp+8]=mc;
    auto mgr=mm.Alloc(0x30),bot=mm.Alloc(0x848),up=mm.Alloc(0x848);
    mm.words[mgr+28]=bot;mm.words[mgr+20]=up;mm.Queue(bot,mi);
    mm.words[bot+4+6*0x80]=mc;mm.words[bot+0x804+6*4]=1;mm.words[bot+0x844]++;
    auto mask_bg=mm.Layout("CommonBottomBg"), mask_edge=mm.Brown(mask_bg);
    mm.words[mp+4]=mask_bg;
    auto mask_bottom=mm.Alloc(0x848),mask_top=mm.Alloc(0x848);
    mm.words[mgr+24]=mask_bottom;mm.words[mgr+8]=mask_top;
    mm.Queue(mask_bottom,{mask_bg});mm.Queue(mask_top,{});
    mh.Capture(mm,mp);assert(mh.panel==ml&&mh.icons[23]==mi.back());
    background_enabled=true;
    inventory_background_y_offset=-8.25f;
    mh.Pass(mm,mgr,4);
    assert(mh.routed_background==mask_bg);
    mh.Pass(mm,mgr,0);mh.Begin(mm,mask_bg);
    assert(std::bit_cast<float>(mm.words[mask_edge+0xfc])==background_pose.y.load()-8.25f);
    mh.End(mm);
    x=10;y=20;scale=.5f;mh.Pass(mm,mgr,5);
    assert(status==2&&routed_icons==24&&mm.words[up+0x844]==26&&mm.words[bot+0x844]==1);
    auto mask_routed=mm.words;mh.Begin(mm,ml);
    assert(mm.words[mb[7]+0xd4]==14);mh.End(mm);assert(mm.words==mask_routed);
    mh.Pass(mm,mgr,3);mh.Begin(mm,ml);
    assert(std::abs(std::bit_cast<float>(mm.words[mb[7]+0xec])-77.f)<.001f);
    assert(std::abs(std::bit_cast<float>(mm.words[mb[7]+0xfc])-53.f)<.001f);
    assert(std::bit_cast<float>(mm.words[mb[4]+0xe0])==.6f);
    mh.End(mm);assert(mm.words==mask_routed);
    for(U32 layout:{mc,mi.back()}) {
        mh.Begin(mm,layout);assert(std::abs(std::bit_cast<float>(mm.words[layout+8+0xec])-84.2f)<.001f);
        mh.End(mm);assert(mm.words==mask_routed);
    }
    inventory_background_y_offset=0.f;
    // A missing 24th icon rejects capture rather than leaving a partial page.
    mm.words[mp+0xd0+23*4]=0;mh.Capture(mm,mp);assert(!mh.panel);

    // Gear's icons are embedded in two branches, not separately submitted icons.
    MM3D::GearMenu::Options go;
    go.poses[MM3D::GearMenu::Background]={-19,99,1.8f}; // Legacy Gear pose must not override any shared background coordinate.
    go.horizontal=false;
    go.poses[MM3D::GearMenu::Panel]={10,20,.5f};
    go.poses[MM3D::GearMenu::Right]={-30,15,.75f};
    go.poses[MM3D::GearMenu::Model]={4,2,.5f};
    go.poses[MM3D::GearMenu::Description]={20,-10,.6f};
    MM3D::GearMenu::Apply(go);
    Memory gm;Hook gh;
    auto gp=gm.Alloc(0x200),gl=gm.Layout("MenuCollect"),ga=gm.Widget("all");
    gm.Children(gl+8,{ga});gm.words[gp+0x14]=gl;
    std::vector<U32> gb;
    for(auto name:{"btn_return_top_g","left_base_g","right_base_g","btn_option_g","btn_return_l"}) gb.push_back(gm.Widget(name));
    gm.Children(ga,gb);
    auto anchor_node=gm.Widget("icon_sword_l",180,29),embedded_icon=gm.Layout("ItemIconButton",180,29);
    gm.words[anchor_node+0x20]=embedded_icon;gm.Children(gb[1],{anchor_node});
    auto event_node=gm.Widget("icon_event00_l",290,29);gm.Children(gb[2],{event_node});
    auto gc=gm.Layout("CursorItemCollect",290,29);gm.words[gp+0x130]=gc;
    auto gbg=gm.Layout("CommonBottomBg");auto gright=gm.Brown(gbg);gm.words[gp+0x18]=gbg;
    auto gmanager=gm.Alloc(0x30),g5=gm.Alloc(0x848),g3=gm.Alloc(0x848),g4=gm.Alloc(0x848),g0=gm.Alloc(0x848);
    gm.words[gmanager+28]=g5;gm.words[gmanager+20]=g3;gm.words[gmanager+24]=g4;gm.words[gmanager+8]=g0;
    auto g1=gm.Alloc(0x848);gm.words[gmanager+12]=g1;
    gm.Queue(g5,{gl,gc});gm.Queue(g4,{gbg});
    gh.CaptureGear(gm,gp);assert(gh.gear&&gh.panel==gl&&gh.background==gbg);
    const auto gear_original=gm.words;
    MM3D::GearMenu::enabled=false;gh.Pass(gm,gmanager,4);gh.Pass(gm,gmanager,5);assert(gm.words==gear_original);
    inventory_background_y_offset=6.5f;
    MM3D::GearMenu::enabled=true;gh.Pass(gm,gmanager,4);gh.Pass(gm,gmanager,5);
    assert(gh.routed_background==gbg&&gm.words[g3+0x844]==2&&gm.words[g4+0x844]==0);
    assert(gm.words[g0+0x844]==0&&gm.words[g1+0x844]==26&&gh.background_pass==1);
    auto before_bg=gm.words;gh.Pass(gm,gmanager,1);
    for(unsigned draw=0;draw<26;++draw) {
        gh.Begin(gm,gbg);
        assert(std::bit_cast<float>(gm.words[gright+0xfc])==background_pose.y.load()+6.5f-(draw%2?240*background_pose.scale.load():0.f));
        if(draw>=24)assert(std::bit_cast<float>(gm.words[gright+0xec])==background_pose.x.load());
        if(draw<24)assert(gm.words[gright+0x128]==0);
        gh.End(gm);assert(gm.words==before_bg);
    }
    {
        const auto saved_hook=gh;
        gm.words=gear_original;gh.gear_slide_x=-600;
        gh.BackgroundPass(gm,gmanager);
        assert(gh.routed_background==gbg);
        assert(std::abs(gh.frame_background.x-(std::clamp(background_pose.x.load(),-400.f,400.f)-600))<.001f);
        gh=saved_hook;gm.words=before_bg;
    }
    inventory_background_y_offset=0.f;
    gh.pass=5; // Inspect the already-routed bottom emission without submitting twice.
    auto gear_routed=gm.words;gh.Begin(gm,gl);assert(gm.words[gb[1]+0xd4]==14);
    gh.End(gm);assert(gm.words==gear_routed);
    gh.Pass(gm,gmanager,3);gh.Begin(gm,gl);
    assert(std::bit_cast<float>(gm.words[embedded_icon+8+0xec])==100.f);
    assert(std::bit_cast<float>(gm.words[event_node+0xec])==252.5f);
    gh.End(gm);assert(gm.words==gear_routed);
    gh.Begin(gm,gc);assert(std::bit_cast<float>(gm.words[gc+8+0xec])==252.5f);
    gh.End(gm);assert(gm.words==gear_routed);
    gm.words=gear_original;gm.words[gp+0x194]=4u<<8;gh.Pass(gm,gmanager,5);gh.Pass(gm,gmanager,3);
    gh.Begin(gm,gc);assert(std::bit_cast<float>(gm.words[gc+8+0xec])==155.f);gh.End(gm);
    // Rotate only strip artwork. Four embedded slot roots and cursor stay upright.
    gm.words=gear_original;
    std::vector<U32> strip;
    for(unsigned i=0;i<4;++i) {
        const auto name="icon_event0"+std::to_string(i)+"_l";
        strip.push_back(gm.Widget(name.c_str(),290,29+47*i));
    }
    auto strip_bg=gm.Widget("right_base_pane",262,0);strip.push_back(strip_bg);gm.Children(gb[2],strip);
    MM3D::GearMenu::horizontal=true;gh.CaptureGear(gm,gp);gh.Pass(gm,gmanager,5);
    assert(status==2);auto horizontal_memory=gm.words;
    gh.Pass(gm,gmanager,3);gh.Begin(gm,gl);
    assert(std::bit_cast<float>(gm.words[strip_bg+0xe0])==0);
    assert(std::bit_cast<float>(gm.words[strip_bg+0xe4])==.75f);
    for(unsigned i=0;i<4;++i) {
        assert(std::bit_cast<float>(gm.words[strip[i]+0xe0])==.75f);
        assert(std::bit_cast<float>(gm.words[strip[i]+0xe4])==0);
        assert(std::bit_cast<float>(gm.words[strip[i]+0xec])==230.f+.75f*(29+47*i));
        assert(std::bit_cast<float>(gm.words[strip[i]+0xfc])==36.f);
    }
    gh.End(gm);assert(gm.words==horizontal_memory);
    gh.Begin(gm,gc);assert(std::bit_cast<float>(gm.words[gc+8+0xec])==251.75f);
    assert(std::bit_cast<float>(gm.words[gc+8+0xfc])==36.f);
    assert(std::bit_cast<float>(gm.words[gc+8+0xe4])==0);gh.End(gm);assert(gm.words==horizontal_memory);
    // Gear preview scope uses the shared Items/Masks model and description controls.
    auto gear_layout=m.Layout("MenuCollect");m.words[page+0x14]=gear_layout;
    preview.EnterGear(m,page,controller);assert(preview.gear&&preview.owner==owner);
    before_model=m.words;preview.ModelFrame(owner);preview.ModelBegin(m,owner,matrix);
    assert(f(matrix+12)==5&&f(matrix+4)==-1);preview.ModelEnd(m);assert(m.words==before_model);
    assert(preview.Description(m,message));
    const auto before_gear_description=m.words;
    description.Begin(m,message,true,true);
    assert(f(composition+0x8c)==260&&f(composition+0x90)==150&&f(composition+0x98)==.5f);
    description.End(m,message);assert(m.words==before_gear_description);
    preview.Leave(page);assert(!preview.Description(m,message));
    // Notebook relocates only description/bar branches; rows and categories
    // already on top receive the same list transform as its frame and cursor.
    Memory nm;MM3D::NativeNotebook::Hook nh;MM3D::NativeNotebook::Options no;
    no.expanded_rows=false;
    no.poses={{{20,30,.5f},{10,20,.5f},{40,5,.75f}}};MM3D::NativeNotebook::Apply(no);
    auto np=nm.Alloc(0x800),nl=nm.Layout("MenuQuestlist"),na=nm.Widget("all");
    nm.words[np+0x40]=nl;nm.Children(nl+8,{na});std::vector<U32> nb;
    for(auto name:{"attention_effect_g","touch_rect_window00_l","event_item_g","quest_list_detail","btn_return_l","btn_map_g","line_base_g","bb_btn_schedule_g"})nb.push_back(nm.Widget(name,100,60));
    nm.Children(na,nb);
    const U32 card_font=nm.Alloc(8);
    nm.Write(card_font+4,3);
    const auto card_pane=[&](const char* name) {
        const U32 pane=nm.Widget(name);
        nm.Write(pane+0x28,card_font);
        return pane;
    };
    const std::vector<U32> card_text{card_pane("e_title00"),card_pane("e_contents"),card_pane("e_title_01_local")};
    nm.Children(nb[3],card_text);
    const U32 reward_slot=nm.Widget("event_item00_l"),reward_icon=nm.Layout("ItemIcon");
    const U32 reward=nm.Widget("item_icon_pane"),reward_geo=nm.Alloc(0x7c);
    nm.Children(nb[2],{reward_slot});nm.Write(reward_slot+0x20,reward_icon);
    nm.Children(reward_icon+8,{reward});nm.Write(reward+0x28,reward_geo);
    nm.Write(reward_geo+4,6);nm.Write(reward_geo+0x34,std::bit_cast<U32>(42.f/512));
    nm.Write(reward+0x120,std::bit_cast<U32>(1.f));nm.Write(reward+0x124,std::bit_cast<U32>(168.f/512));
    const U32 footer_copy=card_pane("e_contents");
    const auto add_n=[&](U32 off,const char* name){auto l=nm.Layout(name,100,60);nm.words[np+off]=l;return l;};
    auto up_list=add_n(0x34,"UpQuestlist");std::vector<U32> rows{up_list};
    for(unsigned i=0;i<9;++i)rows.push_back(add_n(0x7c+4*i,"QuestPlate"));
    for(unsigned i=0;i<3;++i)rows.push_back(add_n(0x1c8+4*i,"QuestCategoryPlate"));
    rows.push_back(add_n(0x1d4,"CursorQuestPlate"));
    std::vector<U32> bottom_entries{nl};
    for(unsigned i=0;i<6;++i)bottom_entries.push_back(add_n(0x278+4*i,"ChrIconButton"));
    bottom_entries.push_back(add_n(0x350,"CursorEventCharSeal"));
    auto nmanager=nm.Alloc(0x30),n5=nm.Alloc(0x848),n3=nm.Alloc(0x848);
    nm.words[nmanager+28]=n5;nm.words[nmanager+20]=n3;nm.Queue(n5,bottom_entries);
    const auto n2=nm.Alloc(0x848),ntitle=nm.Layout("SubMenuTitle"),event_title_all=nm.Widget("all");
    const auto event_plate=nm.Widget("menu_title_base",0,-8),plate_geo=nm.Alloc(0x7c);
    nm.words[nmanager+16]=n2;nm.Queue(n2,{up_list,rows.back(),ntitle});
    nm.Children(ntitle+8,{event_title_all});nm.Children(event_title_all,{event_plate});
    const auto banner_bits=[](float v){return std::bit_cast<U32>(v);};
    nm.Write(event_plate+0x28,plate_geo);nm.Write(plate_geo+0x24,banner_bits(32));nm.Write(event_plate+0x134,banner_bits(1));
    const auto cursor_table=nm.Alloc(8);
    nm.Write(rows.back()+0x154,cursor_table);nm.Write(rows.back()+0x158,2);
    const std::vector<U32> outline{nm.Widget("cursor_quest_pane00",0,-28),nm.Widget("cursor_quest_anim00_pane00",0,-28)};
    nm.Children(rows.back()+8,outline);
    for(unsigned i=0;i<outline.size();++i) {
        const U32 pane=outline[i],geo=nm.Alloc(0x7c);nm.Write(cursor_table+4*i,pane);
        nm.Write(pane+0x28,geo);nm.Write(geo+4,6);nm.Write(geo+0x24,banner_bits(32));
        nm.Write(geo+0x34,banner_bits(.25f));nm.Write(pane+0x120,banner_bits(1));
    }
    nh.Capture(nm,np);assert(nh.panel==nl&&nh.list.size()==14&&nh.bar.size()==7);
    auto n_original=nm.words;MM3D::NativeNotebook::enabled=false;nh.Pass(nm,nmanager,5);assert(nm.words==n_original);
    MM3D::NativeNotebook::enabled=true;nh.Pass(nm,nmanager,5);
    assert(nh.active&&nm.words[n5+0x844]==1&&nm.words[n3+0x844]==8);
    for(const U32 pane:card_text)assert(nh.EventCardGlyph(nm,pane));
    assert(!nh.EventCardGlyph(nm,footer_copy) && !nh.EventCardGlyph(nm,nb[3]));
    auto n_routed=nm.words;nh.Begin(nm,nl);
    assert(nm.words[nb[3]+0xd4]==14&&nm.words[nb[4]+0xd4]==15);nh.End(nm);assert(nm.words==n_routed);
    nh.Pass(nm,nmanager,3);
    const auto reward_sampling=MM3D::HudSampling::active.exchange(MM3D::HudSampling::Mode::Linear);
    nh.Begin(nm,nl);
    assert(nm.Read(reward+0x120)==std::bit_cast<U32>(41.f/42));
    assert(nm.Read(reward+0x124)==std::bit_cast<U32>(168.5f/512));
    MM3D::HudSampling::active=reward_sampling;
    assert(nm.words[nb[4]+0xd4]==14&&std::bit_cast<float>(nm.words[nb[3]+0xec])==60);
    assert(std::bit_cast<float>(nm.words[nb[6]+0xec])==60);nh.End(nm);assert(nm.words==n_routed);
    nh.Begin(nm,bottom_entries[1]);assert(std::bit_cast<float>(nm.words[bottom_entries[1]+8+0xec])==60);nh.End(nm);
    nh.Pass(nm,nmanager,2);
    for(auto row:rows){nh.Begin(nm,row);assert(std::bit_cast<float>(nm.words[row+8+0xec])==70);nh.End(nm);}
    assert(nm.words==n_routed);
    assert(nh.event_header==ntitle);
    for(float y:{-8.f,0.f,-20.f}) {
        nm.Write(event_plate+0xfc,banner_bits(y));const auto before=nm.words;nh.Begin(nm,rows.back());
        for(auto pane:outline) {
            assert(bool(nm.words[pane+0xd4]&1)==(y<0));
            if(y<0) {
                assert(nm.words[pane+0xfc]==banner_bits(y==-8?24:16));
                assert(nm.words[pane+0x120]==banner_bits(y==-8?.5f:1.f));
            }
        }
        nh.End(nm);assert(nm.words==before);
    }
    nm.words=n_original;nm.words[na+0x18]=7;auto n_invalid=nm.words;nh.Pass(nm,nmanager,5);assert(!nh.active&&nm.words==n_invalid);
    nm.words=n_original;nm.words[n5+0x808]=0;nm.words[n5+0x844]=0;nh.Pass(nm,nmanager,5);assert(!nh.active);
    nm.words=n_original;
    auto sp=nm.Layout("MenuSchedule"),sa=nm.Widget("all");nm.Children(sp+8,{sa});
    std::vector<U32> sb;
    for(auto name:{"current_time01","elf_seal_free","elf_seal_fix","char_seal_effect","char_seal_g",
                  "alarm_set_anim_g","event_time_g","popup_window00_g","black_screen_g","sche_base_anim",
                  "sche_quest_detail","under_tub_g","touch_rect_alarm_l","touch_rect_window00_l","touch_rect_center_l"})
        sb.push_back(nm.Widget(name,100,60));
    nm.Children(sa,sb);
    const U32 schedule_caption=card_pane("e_contents");
    nm.Children(sb[10],{schedule_caption});
    auto su=nm.Layout("UpSchedule",100,60),sc=nm.Layout("CursorScheFrame",100,60);
    auto pointer=nm.Layout("CursorPointer",100,60),touch=nm.Layout("CursorTouch",100,60);
    nm.words[np+0x44]=sp;nm.words[np+0x38]=su;nm.words[np+0x508]=sc;
    nm.words[np+0x514]=pointer;nm.words[np+0x6b0]=touch;
    nm.Queue(n5,{sp,touch});nm.Queue(n3,{});
    nm.Queue(n2,{su,sc,pointer});
    no.poses[MM3D::NativeNotebook::ScheduleCard]=no.poses[1];
    no.poses[3]={10,20,.5f};no.poses[4]={200,30,.5f};MM3D::NativeNotebook::Apply(no);
    nh.Capture(nm,0);assert(!nh.panel&&!nh.schedule_panel);nh.Pass(nm,nmanager,5);
    assert(nh.active&&nh.schedule&&nm.words[n5+0x844]==1&&nm.words[n3+0x844]==2);
    assert(nh.EventCardGlyph(nm,schedule_caption) && !nh.EventCardGlyph(nm,card_text.front()));
    assert(nh.frame[4].scale==nh.frame[1].scale);
    assert(nh.frame[4].x==nh.frame[1].x);
    assert(nh.frame[4].y==nh.frame[1].y);
    auto schedule_memory=nm.words;
    nh.Begin(nm,sp);assert(nm.words[sb[10]+0xd4]==14&&nm.words[sb[11]+0xd4]==15);nh.End(nm);
    nh.Pass(nm,nmanager,3);nh.Begin(nm,sp);
    assert(std::bit_cast<float>(nm.words[sb[10]+0xec])==60);
    assert(std::bit_cast<float>(nm.words[sb[9]+0xec])==60);
    assert(nm.words[sb[11]+0xd4]==14);nh.End(nm);
    nh.Pass(nm,nmanager,2);
    for(auto layout:{su,sc,pointer}){nh.Begin(nm,layout);assert(std::bit_cast<float>(nm.words[layout+8+0xec])==60);nh.End(nm);}
    assert(nm.words==schedule_memory);
    {
        // Open Schedule first, then Event Notes, using a non-default editor pose.
        auto hook=nh;
        auto m=nm;
        no.expanded_rows=true;MM3D::NativeNotebook::Apply(no);
        // Exercise the automatic entry phases and the return to interactive browsing.
        for(bool schedule:{true,false})for(U32 phase:{0,1,2,3,4,5,6,7,8,9,10,0}) {
            m.words[np+0x14]=0xffu|(phase<<8);
            m.Queue(n5,schedule?std::vector<U32>{sp,touch}:bottom_entries);m.Queue(n3,{});
            hook.Capture(m,np);hook.Pass(m,nmanager,5);
            assert(hook.active&&hook.schedule==schedule);
            hook.Pass(m,nmanager,3);
            const auto before=m.words;
            hook.Begin(m,schedule?sp:nl);
            const U32 desc=schedule?sb[10]:nb[3];
            const auto value=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
            assert(std::abs(value(desc+0xe0)-.615f)<.0001f);
            assert(std::abs(value(desc+0xec)-35.85f)<.0001f);
            const float y=53.22f-(phase?15.f:0.f);
            assert(std::abs(value(desc+0xfc)-y)<.0001f);
            assert(std::abs(value((schedule?sb[4]:nb[2])+0xfc)-y)<.0001f);
            if(schedule)assert(value(sb[9]+0xec)==60 && value(sb[9]+0xfc)==50 && value(sb[9]+0xe0)==.5f);
            hook.End(m);assert(m.words==before);
            if(!schedule) {
                hook.Begin(m,bottom_entries[1]);
                assert(std::abs(value(bottom_entries[1]+8+0xfc)-y)<.0001f);
                hook.End(m);assert(m.words==before);
            }
        }
        no.expanded_rows=false;MM3D::NativeNotebook::Apply(no);
    }
    {
        namespace N=MM3D::NativeNotebook;
        Memory alarm_map=nm;auto alarm_hook=nh;
        auto& m=alarm_map;
        const auto black=m.Widget("black_screen_pane"),geo=m.Alloc(0x7c);
        m.Children(sb[8],{black});m.words[black+0x28]=geo;m.words[geo+4]=4;
        m.words[black+0xd4]=m.words[sb[8]+0xd4]=14;
        // Use distinct render buckets on each submission, as in the guest.
        const auto queues=m.words;
        auto pass=[&](int time,bool editing) {
            m.words=queues;m.Queue(n5,{sp,touch});m.Queue(n3,{});
            m.words[np+0xc]=editing?0x0202:0x0101;
            alarm_hook.Capture(m,np);
            alarm_hook.Pass(m,nmanager,5,time);
            assert(alarm_hook.active);
            alarm_hook.Pass(m,nmanager,3,time);
        };
        const auto old_options=no;
        pass(0,false);
        m.words[np+0x10]=1;
        for(bool empty:{true,false,true}) {
            m.words[np+0x59c]=empty?0:sp;
            const auto before=m.words;
            alarm_hook.Begin(m,sp);
            for(unsigned role:{0u,1u,2u,5u,6u,9u})assert(bool(m.words[sb[role]+0xd4]&1)==!empty);
            assert(m.words[sb[10]+0xd4]&1);
            alarm_hook.End(m);assert(m.words==before);
            alarm_hook.Begin(m,touch);
            assert(bool(m.words[touch+8+0xd4]&1)==!empty);
            alarm_hook.End(m);assert(m.words==before);
        }
        no.poses[N::ScheduleCard]={45,-6,.8f};
        N::Apply(no);
        pass(0,false);
        const auto home=alarm_hook.CardMapping();
        assert(home.tx==45 && home.ty==-6 && home.xx==.8f);
        assert(alarm_hook.Mapping(1).tx==10 && alarm_hook.Mapping(1).xx==.5f);
        pass(10000,true);pass(85000,true);
        auto& motion=alarm_hook.alarm;
        assert(motion.position>0 && motion.position<.5f && std::abs(motion.dim-.5f)<.001f);
        const float mid=motion.position;
        pass(85000,false);assert(mid==motion.position);
        pass(385000,false);assert(motion.position==0 && motion.dim==0);
        pass(400000,true);pass(710000,true);assert(motion.position==1 && motion.dim==1);
        alarm_hook.frame[N::AlarmCard]={5,-3,1.5f};
        const auto place=alarm_hook.CardMapping();
        const auto box=alarm_hook.frame[10];
        assert(std::abs(place.xx-1.5f*alarm_hook.frame[4].scale)<.0001f);
        assert(std::abs(place.tx+160*place.xx-(box.x+160*box.scale+5))<.0001f);
        assert(std::abs(place.ty+70*place.yy-(box.y+76*box.scale-8))<.0001f);
        const auto original=m.words;
        alarm_hook.Begin(m,sp);
        assert((m.words.at(black+0xd4)&1) && (m.words.at(sb[8]+0xd4)&1));
        assert(std::bit_cast<float>(m.words.at(black+0x134))==.55f &&
               std::bit_cast<float>(m.words.at(sb[8]+0x134))==1.f);
        for(unsigned role:{0u,1u,2u,5u,6u,9u})
            assert(std::bit_cast<float>(m.words.at(sb[role]+0xe0))==place.xx);
        assert(std::bit_cast<float>(m.words.at(sb[7]+0xe0))==box.scale);
        const auto children=m.words.at(sa+0x14);
        assert(m.words.at(children+4*6)==sb[9] && m.words.at(children+4*7)==sb[8]);
        alarm_hook.End(m);assert(m.words==original);
        pass(720000,false);pass(1070000,false);
        assert(motion.position==0 && motion.dim==0 && alarm_hook.CardMapping().tx==home.tx && alarm_hook.CardMapping().xx==home.xx);
        no=old_options;N::Apply(no);
        for(float t:{0.f,.2f,.7f,1.f})assert(N::AlarmEase(t,0,0)==t);
    }
    // Fixed Schedule detail: normalize all three days, clip the neighboring
    // panes and crop cross-day bars without changing shared pane resources.
    {
        auto attachment=nm.Widget("sche_base_anim_null"),pane=nm.Widget("event_bar");
        auto geometry=nm.Alloc(0x80);nm.words[geometry+4]=4;
        auto put=[&](U32 at,float v){nm.words[at]=std::bit_cast<U32>(v);};
        auto value=[&](U32 at){return std::bit_cast<float>(nm.words[at]);};
        nm.words[pane+0x28]=geometry;put(geometry+0x14,0);put(geometry+0x20,876);
        put(geometry+0x28,.1f);put(geometry+0x30,.8f);put(pane+0x110,1);put(pane+0x120,1);
        nm.Children(sb[9],{attachment});nm.Children(attachment,{pane});
        nm.words[sp+0x23c]=attachment;put(sa+0xec,0);
        for(unsigned col:{1u,2u,3u,4u,5u})for(float drift:{0.f,-83.f,32.f}) {
            nm.words[np+0x10]=col;const float slide=-292.f*((col-1)/2)+drift;
            put(sb[9]+0xec,slide);put(pane+0xec,15+slide);
            put(sb[0]+0xec,100+slide+292.f*((col-1)/2));
            auto before=nm.words;std::vector<Hook::Write> writes;
            assert(MM3D::ScheduleDetail::Prepare(nm,sp,np,nh.helper,writes));assert(nm.words==before);
            for(auto w:writes)nm.Write(w.address,w.after);
            assert(std::abs(value(pane+0xec)-15)<.0001f);
            assert(std::abs(value(sb[0]+0xec)-100)<.0001f);
            assert(std::abs(value(pane+0xe0)*876-290)<.0001f);
            const float expected=.1f+292.f*((col-1)/2)/876.f*.8f;
            assert(std::abs(value(pane+0x110)*.1f+value(pane+0x118)-expected)<.0001f);
            for(auto i=writes.rbegin();i!=writes.rend();++i)nm.Write(i->address,i->before);
            assert(nm.words==before);
        }
        // Both fairy variants belong to a day of the full timeline. Keep
        // only that day's seal visible; restore all draw-time changes exactly.
        for(unsigned i:{1u,2u})nm.words[sb[i]+0x20]=nm.Layout("ChatSeal");
        for(unsigned selected_day=0;selected_day<3;++selected_day)
            for(unsigned fairy_day=0;fairy_day<3;++fairy_day) {
                nm.words[np+0x10]=1+2*selected_day;
                put(sb[9]+0xec,-292.f*selected_day);
                for(unsigned i:{1u,2u}) {
                    put(sb[i]+0xec,0.f); // stationary attachment
                    put(nm.words[sb[i]+0x20]+8+0xec,100.f+292.f*fairy_day-292.f*selected_day);
                }
                auto before=nm.words;std::vector<Hook::Write> fairy_writes;
                assert(MM3D::ScheduleDetail::Prepare(nm,sp,np,nh.helper,fairy_writes));
                for(auto w:fairy_writes)nm.Write(w.address,w.after);
                for(unsigned i:{1u,2u})assert(bool(nm.words[sb[i]+0xd4]&1)==(selected_day==fairy_day));
                for(auto i=fairy_writes.rbegin();i!=fairy_writes.rend();++i)nm.Write(i->address,i->before);
                assert(nm.words==before);
            }
        std::vector<Hook::Write> writes;put(pane+0xec,-500);put(geometry+0x20,100);
        assert(MM3D::ScheduleDetail::Clip(nm,pane,15,305,writes));
        for(auto w:writes)nm.Write(w.address,w.after);assert(!(nm.words[pane+0xd4]&1));
        for(auto i=writes.rbegin();i!=writes.rend();++i)nm.Write(i->address,i->before);
        nm.words[np+0x10]=0;writes.clear();auto portrait_before=nm.words;
        assert(MM3D::ScheduleDetail::Prepare(nm,sp,np,nh.helper,writes));
        for(auto w:writes)nm.Write(w.address,w.after);
        assert(!(nm.words[sb[9]+0xd4]&1)&&!(nm.words[sb[0]+0xd4]&1));
        for(auto i=writes.rbegin();i!=writes.rend();++i)nm.Write(i->address,i->before);
        assert(nm.words==portrait_before);
        nm.words[np+0x10]=3;nm.words[pane+0x28]=0x123400;auto before=nm.words;
        assert(!MM3D::ScheduleDetail::Prepare(nm,sp,np,nh.helper,writes));assert(nm.words==before);
    }
    {
        struct FadeMemory : Memory {
            unsigned invalid_reads=0;
            std::optional<U32> Read(U32 at) {
                if(!Pointer(at))++invalid_reads;
                return Memory::Read(at);
            }
        } fade;
        MM3D::NativeNotebook::Hook h;
        for(U32 owner:{0u,3u,0xfffffffcu}) {
            h.notebook_owner=owner;h.detail_opacity=0;
            h.MapFade(fade);
            assert(h.detail_opacity==1 && fade.invalid_reads==0);
        }
        auto owner=fade.Alloc(0x800),map=fade.Layout("UpEventMap"),all=fade.Widget("all");
        auto board=fade.Widget("blackboard_g"),content=fade.Widget("event_map_g"),player=fade.Alloc(0x20);
        fade.Children(map+8,{all});fade.Children(all,{board,content});
        const auto image=fade.Widget("event_map_pane",200,136);
        fade.Children(content,{image});
        fade.words[owner+0x54]=map;fade.words[owner+0x58]=player;fade.words[owner+0x4c]=1;h.notebook_owner=owner;
        auto details=fade.Widget("details"),child=fade.Widget("icon");fade.Children(details,{child});
        for(auto node:{details,child})for(U32 off:{0x128u,0x12cu,0x130u,0x134u})fade.words[node+off]=std::bit_cast<U32>(.8f);
        for(float alpha:{0.f,.25f,1.f,.5f,0.f}) {
            fade.words[board+0x134]=std::bit_cast<U32>(alpha);h.MapFade(fade);
            assert(h.detail_opacity==1-alpha);auto before=fade.words;
            std::vector<Hook::Write> writes;std::vector<U32> seen;
            assert(h.DetailTransform(fade,details,writes,seen,{1,0,0,1,0,0}));
            for(auto w:writes)fade.Write(w.address,w.after);
            assert(std::abs(std::bit_cast<float>(fade.words[child+0x134])-.8f*(1-alpha))<.0001f);
            for(auto i=writes.rbegin();i!=writes.rend();++i)fade.Write(i->address,i->before);
            assert(fade.words==before);
        }
        const auto original=fade.words;
        h.pass=2;h.Begin(fade,map);
        assert(fade.words==original);h.End(fade);
        h.frame[MM3D::NativeNotebook::EventMap]={14,-8,.75f};
        for(U32 pass:{2u,3u,5u}) {
            h.pass=pass;h.Begin(fade,map);
            if(pass<4) {
                assert(std::bit_cast<float>(fade.words.at(image+0xe0))==.75f);
                assert(std::bit_cast<float>(fade.words.at(image+0xec))==214.f);
                assert(std::bit_cast<float>(fade.words.at(image+0xfc))==124.f);
                assert(fade.words.at(board+0xe0)==original.at(board+0xe0));
                assert(fade.words.at(board+0xec)==original.at(board+0xec));
                assert(fade.words.at(board+0xfc)==original.at(board+0xfc));
            } else assert(fade.words==original);
            h.End(fade);assert(fade.words==original);
        }
        fade.words[owner+0x4c]=255;fade.words[board+0x134]=std::bit_cast<U32>(1.f);
        h.MapFade(fade);assert(h.detail_opacity==1); // stale hidden-map alpha ignored
        fade.words[player+8]=1;h.MapFade(fade);assert(h.detail_opacity==0); // closing still fades
        fade.words[owner+0x58]=0;h.MapFade(fade);
        assert(h.detail_opacity==1 && fade.invalid_reads==0);
    }
    {
        Memory m;MM3D::NativeNotebook::Hook h;h.frame[10]={240,50,.5f};
        auto popup=m.Widget("popup_window00_g",160,112),box=m.Widget("popup_window00",160,112);
        auto edge=m.Widget("popup_win00_pane02",160,112),text=m.Widget("e_popup_g",160,112);
        auto group=m.Widget("icon_a_btn"),button=m.Widget("icon_a_pane",288,152);
        m.Children(popup,{box,text,group});m.Children(box,{edge});m.Children(group,{button});
        const auto face=[&](U32 pane,float x,float y,float w,float height) {
            const U32 geo=m.Alloc(0x7c);
            m.words[pane+0x28]=geo;m.words[geo+4]=6;m.words[pane+0x134]=std::bit_cast<U32>(1.f);
            m.words[geo+0x14]=std::bit_cast<U32>(x);m.words[geo+0x18]=std::bit_cast<U32>(y);
            m.words[geo+0x20]=std::bit_cast<U32>(w);m.words[geo+0x24]=std::bit_cast<U32>(height);
        };
        face(edge,128,-60,20,120);face(button,-8,-8,16,16);
        h.notebook_owner=m.Alloc(0x71c);
        const U32 player=m.Alloc(0x10),set=m.Alloc(4),removed=m.Alloc(4);
        m.words[h.notebook_owner+0x718]=player;m.words[h.notebook_owner+0x70c]=set;
        for (bool resized : {false,true}) for (U32 clip : {set,removed,0u}) {
            MM3D::NativeNotebook::popup_width=resized?2.f:1.f;
            MM3D::NativeNotebook::popup_height=resized?3.f:1.f;
            m.words[player+0xc]=clip;
            const auto before=m.words;
            std::vector<Hook::Write> writes;std::vector<U32> seen;
            assert(h.Popup(m,popup,writes,seen));assert(m.words==before);
            for(auto w:writes)m.Write(w.address,w.after);
            const auto glyph=ReadPanelFace(m,button).box,corner=ReadPanelFace(m,edge).box;
            assert(corner.right==(resized?468.f:394.f) && corner.bottom==(resized?196.f:136.f));
            if (clip==set) assert(corner.right-glyph.right==4.f && corner.bottom-glyph.bottom==4.f);
            else assert(glyph.right==388.f && glyph.bottom==130.f);
            assert(std::bit_cast<float>(m.words[text+0xe0])==.5f);
            for(auto i=writes.rbegin();i!=writes.rend();++i)m.Write(i->address,i->before);
            assert(m.words==before);
        }
        MM3D::NativeNotebook::popup_width=1;MM3D::NativeNotebook::popup_height=1;
    }
    Memory fm;MM3D::NativeFileSelect::Hook fh;MM3D::NativeFileSelect::Options fo;
    fo.poses={{{50,10,.5f},{10,20,.5f},{30,40,.75f},{80,15,.6f}}};MM3D::NativeFileSelect::Apply(fo);
    auto fl=fm.Layout("FileSelect"),fa=fm.Widget("all");fm.Children(fl+8,{fa});std::vector<U32> fb;
    for(auto name:{"cursor_g","black_screen","popup_window_g","message_g","delete_g","copy_g","start_g","plate_detail_g","null_plate_g","btn_return_l"})fb.push_back(fm.Widget(name,100,60));
    fm.Children(fa,fb);std::vector<U32> fc;
    for(auto name:{"cursor_option_g","cursor_copy_del_g","cursor_start_g","cursor_plate_g"})fc.push_back(fm.Widget(name,100,60));
    fm.Children(fb[0],fc);
    std::vector<U32> stones;
    for(unsigned i=0;i<3;++i) {
        constexpr std::array stone_names{"plate_x_n","plate_y_n","plate_z_n"};
        auto node=fm.Widget(stone_names[i],100,50+60*i),stone=fm.Layout("FilePlate",100,50+60*i);
        fm.words[node+0x20]=stone;stones.push_back(stone);
        if(i==0)fm.Children(fb[8],{node});
        else {auto old=fm.words[fb[8]+0x14];std::vector<U32> ns;
            for(unsigned j=0;j<i;++j)ns.push_back(fm.words[old+4*j]);ns.push_back(node);fm.Children(fb[8],ns);}
    }
    // Use the authored FilePlate.mfl values, including the fractional UV
    // offset that lets the right-hand neighbor bleed into Twinmold.
    const auto mask_all=fm.Widget("all"),icons=fm.Widget("icon_g");
    const auto twin=fm.Widget("icon_twin_g"),twin_pane=fm.Widget("icon_twin_pane00");
    fm.Children(stones[0]+8,{mask_all});fm.Children(mask_all,{icons});
    fm.Children(icons,{twin});fm.Children(twin,{twin_pane});
    const auto twin_geo=fm.Alloc(0x7c);
    fm.words[twin_pane+0x28]=twin_geo;fm.words[twin_geo+4]=6;
    const std::array<U32,4> original_uv{1050296322u,1061437431u,
        std::bit_cast<U32>(14.f/512),std::bit_cast<U32>(14.f/256)};
    for(unsigned i=0;i<4;++i)fm.words[twin_geo+0x28+4*i]=original_uv[i];
    auto fs=fm.Layout("UpPlateDetail",100,60),fmanager=fm.Alloc(0x30),f5=fm.Alloc(0x848),f3=fm.Alloc(0x848),f2=fm.Alloc(0x848);
    const U32 detail_all=fm.Widget("all"),heart_row=fm.Widget("heart_life_g");
    fm.Children(fs+8,{detail_all});fm.Children(detail_all,{heart_row});
    const U32 hearts[]={fm.Widget("heart_life00",11,4),fm.Widget("heart_life01",21,4)};
    fm.Children(heart_row,{hearts[0],hearts[1]});
    constexpr U32 summary_flags=0x12000134u;
    fm.Write(detail_all+0xdc,summary_flags);
    fm.words[fmanager+28]=f5;fm.words[fmanager+20]=f3;fm.words[fmanager+16]=f2;
    fm.Queue(f5,{fl});fm.Queue(f2,{fs});auto f_original=fm.words;
    MM3D::NativeFileSelect::enabled=false;fh.Pass(fm,fmanager,5);assert(!fh.active&&fm.words==f_original);
    MM3D::NativeFileSelect::enabled=true;fh.Pass(fm,fmanager,5);assert(fh.active&&fm.words[f5+0x844]==1&&fm.words[f3+0x844]==2);
    assert(fm.words[f3+4+0x80]==fl&&fm.words[f3+8+0x80]==fs);
    assert(fm.words[f2+0x844]==0&&fm.words[f2+0x808]==0);
    auto f_routed=fm.words;fh.Begin(fm,fl);
    assert(fm.words[fb[9]+0xd4]==15&&fm.words[fb[8]+0xd4]==14);fh.End(fm);assert(fm.words==f_routed);
    fh.Pass(fm,fmanager,3);fh.Begin(fm,fl);
    assert(fm.words[fb[9]+0xd4]==14&&fm.words[fb[1]+0xd4]==14);
    assert(fm.words[twin_geo+0x28]==std::bit_cast<U32>(154.5f/512));
    assert(fm.words[twin_geo+0x30]==std::bit_cast<U32>(13.f/512));
    assert(std::bit_cast<float>(fm.words[fb[3]+0xec])==105);
    assert(std::bit_cast<float>(fm.words[fb[6]+0xec])==140);
    assert(std::bit_cast<float>(fm.words[fc[3]+0xec])==60);
    assert(!(fm.words[fc[0]+0xd4]&1)); // The disabled Options action cannot show a cursor.
    assert(std::bit_cast<float>(fm.words[fc[2]+0xec])==140);
    for(auto stone:stones)assert(std::bit_cast<float>(fm.words[stone+8+0xec])==60);
    fh.End(fm);assert(fm.words==f_routed);
    {
        Memory actions=fm;
        const auto start=actions.Widget("btn_start_g"),copy=actions.Widget("btn_copy_g"),
                   erase=actions.Widget("btn_delete_g"),options=actions.Widget("btn_option_g");
        actions.Children(fb[6],{start,copy,erase,options});
        const auto native=actions.words;
        fh.Begin(actions,fl);
        assert(!(actions.words[options+0xd4]&1));
        assert(!(actions.words[fc[0]+0xd4]&1));
        for(const auto button:{start,copy,erase})assert(actions.words[button+0xd4]&1);
        fh.End(actions);assert(actions.words==native);
    }
    {
        Memory names=fm;
        const U32 owner=names.Alloc(0x5dc);
        names.words[0x72f5c4]=owner;names.words[owner]=0x63a550;
        const U32 all=names.Widget("all"),label=names.Widget("e_name_g");
        names.Children(stones[0]+8,{all});names.Children(all,{label});
        const U32 edge_layout=names.Layout("EdgeText"),link=names.Widget("e_name_pane");
        names.Children(label,{link});names.words[link+0x20]=edge_layout;
        const U32 text=names.Widget("text"),face=names.Widget("name",32,15),edge=names.Widget("edge");
        names.Children(edge_layout+8,{text,edge});names.Children(text,{face});
        const U32 face_geo=names.Alloc(0x30c),letters=names.Alloc(8*60);
        names.words[face+0x28]=face_geo;names.words[face_geo+4]=3;
        names.words[face_geo+0x2fc]=letters;names.words[face_geo+0x300]=names.words[face_geo+0x308]=8;
        const U32 sheet=names.Alloc(4);
        for(U32 i=0;i<8;++i) {
            const U32 g=letters+i*60;
            names.words[g]=sheet;names.words[g+4]=0x6756;names.words[g+8]=0x6761;
            names.words[g+12]=names.words[g+16]=256;
            names.words[g+20]=std::bit_cast<U32>(12.f*i);names.words[g+32]=std::bit_cast<U32>(16.f);
            names.words[g+36]=std::bit_cast<U32>(18.f);
            names.words[g+48]=std::bit_cast<U32>(1.f/16);
        }
        std::vector<U32> panes;
        for(const char* n:{"edge_lt","edge_rt","edge_rb","edge_lb"}) {
            const U32 node=names.Widget(n),g=names.Alloc(0x30c);
            names.words[node+0x28]=g;names.words[g+4]=3;panes.push_back(node);
        }
        names.Children(edge,panes);
        const bool hd=MM3D::HDFont::enabled.load(),outline=MM3D::HDFont::smooth_file_names.load();
        for(bool occupied:{false,true})for(bool font:{false,true})for(bool smooth:{false,true})
        for(bool available:{false,true})for(float focus:{0.f,.5f,1.f}) {
            MM3D::HDFont::enabled=font;MM3D::HDFont::smooth_file_names=smooth;
            names.outline_sheet=available?sheet:0;
            names.words[owner+0x5d8]=occupied;
            auto draw=fh;draw.growth=.25f;draw.focus_amount[0]=focus;
            const auto before=names.words;
            draw.Begin(names,fl);
            const bool styled=font && smooth && available;
            for(U32 node:panes) assert(bool(names.words.at(node+0xd4)&1)!=styled);
            for(U32 i=0;i<8;++i) {
                const U32 g=letters+i*60;
                assert(names.words.at(g+4)==(styled?0x1906:0x6756));
                assert(std::bit_cast<float>(names.words.at(g+32))==(styled?20.f:16.f));
                assert(std::bit_cast<float>(names.words.at(g+20))==12.f*i-(styled?2.f:0.f));
            }
            draw.End(names);assert(names.words==before);
        }
        // Both location labels use an EdgeText binding with a different foreground slot.
        MM3D::HDFont::enabled=true;
        MM3D::HDFont::smooth_file_names=true;
        names.outline_sheet=sheet;
        {
            namespace R=MM3D::Region;
            namespace D=MM3D::DialogueScale;
            const auto saved_title=R::active_title.exchange(R::Japan);
            const bool fractional=D::fractional_text.exchange(true);
            assert(D::FractionalFileGlyph(true) && !D::FractionalFileGlyph(false));
            D::fractional_text=false;
            assert(!D::FractionalFileGlyph(true));
            const auto original=names.words;
            for(U32 i=0;i<8;++i) {
                const U32 g=letters+i*60;
                names.words[g+12]=1024;names.words[g+16]=128;
                names.words[g+36]=std::bit_cast<U32>(23.f);
                names.words[g+48]=std::bit_cast<U32>(1.f/64);
            }
            const auto before=names.words;
            auto draw=fh;
            draw.Begin(names,fl);
            for(U32 node:panes) assert(!(names.words.at(node+0xd4)&1));
            for(U32 i=0;i<8;++i) {
                const U32 g=letters+i*60;
                assert(std::bit_cast<float>(names.words.at(g+48))==-1.f/64);
                assert(std::bit_cast<float>(names.words.at(g+36))==28.75f);
            }
            draw.End(names);assert(names.words==before);
            names.words=original;
            R::active_title=R::USA;D::fractional_text=true;
            assert(!D::FractionalFileGlyph(true));
            D::fractional_text=fractional;R::active_title=saved_title;
        }
        const auto location=names.Widget("e_location_g"),contents=names.Widget("contents_g");
        const auto detail=names.Widget("plate_detail_g"),summary_all=names.Widget("all");
        names.Children(fs+8,{summary_all});names.Children(summary_all,{detail});
        names.Children(detail,{contents});names.Children(contents,{location});
        names.Children(location,{link});names.words[face+0x10]=names.String("location");
        const auto check_location=[&](auto& hook,U32 layout) {
            const auto before=names.words;
            hook.Begin(names,layout);
            for(U32 node:panes)assert(!(names.words.at(node+0xd4)&1));
            for(U32 i=0;i<8;++i)assert(names.words.at(letters+i*60+4)==0x1906);
            hook.End(names);assert(names.words==before);
        };
        check_location(fh,fs);
        const auto map_layout=names.Layout("MenuMapDungeon"),map_all=names.Widget("all");
        const auto plate=names.Widget("btn_place_name_g"),place=names.Widget("e_place_name_g");
        names.Children(map_layout+8,{map_all});names.Children(map_all,{plate});
        names.Children(plate,{place});names.Children(place,{link});names.words[face+0x10]=names.String("place");
        MM3D::DungeonMap::Hook map;map.valid=true;map.dungeon=true;map.panel=map_layout;map.pass=3;
        check_location(map,map_layout);
        names.outline_sheet=0;
        const auto unavailable=names.words;
        map.Begin(names,map_layout);assert(names.words==unavailable);map.End(names);
        MM3D::HDFont::enabled=hd;MM3D::HDFont::smooth_file_names=outline;
    }
    const auto cursor_base=fm.Widget("cursor_base"),cursor_pane=fm.Widget("corner"),cursor_rect=fm.Alloc(0x80);
    fm.Children(fc[3],{cursor_base});fm.Children(cursor_base,{cursor_pane});fm.words[cursor_pane+0x28]=cursor_rect;
    fm.words[cursor_rect+0x20]=std::bit_cast<U32>(8.f);fm.words[cursor_rect+0x24]=std::bit_cast<U32>(8.f);
    f_routed=fm.words;
    fh.frame_spacing=30;
    for(unsigned selected=0;selected<3;++selected) {
        fm.words=f_routed;fm.words[fc[3]+0xfc]=0;
        fm.words[cursor_pane+0xfc]=std::bit_cast<U32>(48.f+60*selected);
        const auto before=fm.words;fh.Begin(fm,fl);
        for(unsigned i=0;i<3;++i)
            assert(std::bit_cast<float>(fm.words[stones[i]+8+0xfc])==20+.5f*(50+90*i));
        assert(std::bit_cast<float>(fm.words[cursor_pane+0xfc])==20+.5f*(48+90*selected));
        fh.End(fm);assert(fm.words==before);
    }
    fh.frame_spacing=0;fm.words=f_routed;
    fh.Pass(fm,fmanager,3);fh.Begin(fm,fs);assert(std::bit_cast<float>(fm.words[fs+8+0xec])==100*fh.frame[MM3D::NativeFileSelect::Summary].scale+fh.Mapping(MM3D::NativeFileSelect::Summary).tx);
    assert(fh.Mapping(MM3D::NativeFileSelect::Summary).tx+400*fh.frame[MM3D::NativeFileSelect::Summary].scale<=-32);
    assert(fm.Read(detail_all+0xdc)==(summary_flags&~0xff00u));
    for(auto heart:hearts)assert(fm.Read(heart+0xe0)==std::bit_cast<U32>(.5f));
    assert(std::abs(std::bit_cast<float>(*fm.Read(hearts[1]+0xec))-
                    std::bit_cast<float>(*fm.Read(hearts[0]+0xec))-5.f)<.0001f);
    fh.End(fm);assert(fm.words==f_routed);
    // Relocated stones, prompt/actions and cursors follow the native exit cover.
    fm.words=f_original;
    namespace Startup=MM3D::NativeStartup;
    for(auto [at,word]:Startup::FadeGuards)fm.words[at]=word;
    auto cover=fm.Alloc(0x244);
    fm.words[Startup::FadeManager+8]=1;fm.words[Startup::FadeManager+0x338]=cover;
    fm.words[Startup::FadeManager+0x30]=1;fm.words[Startup::FadeManager+0x2f78]=cover;
    fm.words[cover+0xc]=std::bit_cast<U32>(320.f);fm.words[cover+0x10]=std::bit_cast<U32>(240.f);
    std::vector<U32> faded{fb[3],fb[4],fb[5],fb[6],fb[8]};
    faded.insert(faded.end(),fc.begin()+1,fc.end()); // Options cursor stays hidden.
    for(auto stone:stones)faded.push_back(stone+8);
    for(auto node:faded)for(U32 off:{0x128u,0x12cu,0x130u,0x134u})fm.words[node+off]=std::bit_cast<U32>(.8f);
    const auto file_fade=fm.words;
    for(float alpha:{0.f,.5f,1.f,.25f}) {
        fm.words=file_fade;fm.words[cover+0x16c]=std::bit_cast<U32>(alpha);
        fh.Pass(fm,fmanager,5);assert(fh.active);auto before=fm.words;
        fh.Begin(fm,fl);for(auto node:faded)assert(fm.words[node+0x134]==before.at(node+0x134));
        fh.End(fm);assert(fm.words==before);
        fh.Pass(fm,fmanager,3);fh.Begin(fm,fl);
        for(auto node:faded)for(U32 off:{0x128u,0x12cu,0x130u,0x134u})
            assert(std::bit_cast<float>(fm.words[node+off])==.8f*(1-alpha));
        assert(fm.words[fb[9]+0x134]==before.at(fb[9]+0x134));
        assert(fm.words[fs+8+0x134]==before.at(fs+8+0x134));
        fh.End(fm);assert(fm.words==before);
    }
    // Keyboard crossfade hides the browsing stones and message. The generated
    // Select/Back prompts and brown panels remain visible while editing.
    for(float fade:{0.f,.5f,1.f}) {
        fm.words=file_fade;
        fm.words[Startup::FadeManager+0x30]=0;
        fm.words[fb[1]+0xd4]=14;
        MM3D::NameKeyboard::keyboard.view.fade=fade;
        fh.Pass(fm,fmanager,5);assert(fh.active);
        fh.Pass(fm,fmanager,3);const auto before=fm.words;fh.Begin(fm,fl);
        assert(fh.backdrop_opacity==1.f && fh.stone_opacity==1.f-fade && fh.prompt_opacity==1.f);
        for(auto node:faded)assert(std::bit_cast<float>(fm.words[node+0x134])==.8f*(1.f-fade));
        fh.End(fm);assert(fm.words==before);
    }
    // Exercise the routed message box and its caption through a real open/cancel.
    {
        namespace K=MM3D::NameKeyboard;
        fm.words=file_fade;
        fm.words[Startup::FadeManager+0x30]=0;
        fm.words[fb[1]+0xd4]=14;
        const auto caption=fm.Widget("caption");
        fm.words[caption+0x128]=std::bit_cast<U32>(.9f);
        fm.words[caption+0x134]=std::bit_cast<U32>(.7f);
        fm.Children(fb[3],{caption});
        K::Reset();
        auto& kb=K::keyboard;
        kb.view.from_file_list=true;
        fh.Pass(fm,fmanager,5);assert(fh.active);
        fh.Pass(fm,fmanager,3);
        const auto check=[&](float elapsed,unsigned button,float expected) {
            kb.Tick(button,0,elapsed);
            const auto before=fm.words;fh.Begin(fm,fl);
            assert(fh.prompt_opacity==1.f && fh.backdrop_opacity==1.f);
            if(expected==0.f)assert(!(fm.words[fb[3]+0xd4]&1));
            else for(auto node:{fb[3],caption}) {
                assert(fm.words[fb[3]+0xd4]&1);
                const float original=std::bit_cast<float>(before.at(node+0x134));
                assert(std::abs(std::bit_cast<float>(fm.words[node+0x134])-original*expected)<.0001f);
                assert(fm.words[node+0x128]==before.at(node+0x128));
            }
            fh.End(fm);assert(fm.words==before);
        };
        const float half=K::View::FilePromptFadeDuration*.5f;
        check(half,0,.5f);
        check(half,0,0.f);
        check(1.f,0,0.f);
        check(half,2,.5f);
        check(half,0,1.f);
        assert(kb.view.fade==1.f && kb.view.StoneExit(0,2.f)==1.f);
        K::Reset();
    }
    // The native name-result popup can be visible while the bottom cover is opaque.
    fm.words=file_fade;
    fm.words[cover+0x16c]=std::bit_cast<U32>(1.f);
    MM3D::NameKeyboard::keyboard.view.saving=true;
    MM3D::NameKeyboard::keyboard.view.button_alpha=0;
    const auto sky_queue=fm.Alloc(0x848),lower_bg=fm.Alloc(0x848);
    const auto sky=fm.Layout("UpFileSelectBg"),brown=fm.Layout("CommonBottomBg");
    fm.words[fmanager+8]=sky_queue;fm.words[fmanager+24]=lower_bg;
    fm.Queue(sky_queue,{sky});
    fm.words[lower_bg+4]=brown;fm.words[lower_bg+0x804]=1;fm.words[lower_bg+0x844]=1;
    const bool renderer=MM3D::HudAppearance::renderer_active.exchange(true);
    fh.Pass(fm,fmanager,5);assert(fh.active);
    assert(fh.background==brown && fh.panel_copies==2 && fh.backdrop.size()>=2);
    assert(fh.backdrop[1].tag==MM3D::FileParticles::UVTag);
    assert(fm.words[sky_queue+0x84]==sky && fm.words[sky_queue+0x88]==brown &&
           fm.words[sky_queue+0x8c]==brown && fm.words[sky_queue+0x94]==brown);
    fh.Pass(fm,fmanager,3);fh.Begin(fm,fl);
    assert(fh.backdrop_opacity==1 && fh.prompt_opacity==0);
    assert(!(fm.words[fa+0xd4]&1)); // All outgoing file content, including embedded prompts.
    fh.End(fm);
    const auto file_owner=fm.Alloc(0x5dc),name_header=fm.Layout("SubMenuTitle");
    fm.words[0x72f5c4]=file_owner;fm.words[file_owner]=0x63a550;fm.words[file_owner+0x2c]=name_header;
    const auto old_message=fm.Layout("MessageWindow");
    fm.words[0x6b36f8+0x2c]=old_message;
    fh.Pass(fm,fmanager,2);
    assert(fh.HideNamePrompt(fm,name_header) && fh.HideNamePrompt(fm,old_message));
    assert(!fh.HideNamePrompt(fm,sky) && !fh.HideNamePrompt(fm,fl));
    MM3D::NameKeyboard::keyboard.view.entering_detail=true;
    assert(!fh.HideNamePrompt(fm,name_header) && !fh.HideNamePrompt(fm,old_message));
    MM3D::HudAppearance::renderer_active=renderer;
    MM3D::NameKeyboard::Reset();
    // File selection uses the layout's animated black_screen, independently
    // of the global fade queue (the original regression missed this path).
    for(bool shown:{false,true})for(float alpha:{0.f,.5f,1.f,.25f}) {
        fm.words=file_fade;fm.words[Startup::FadeManager+0x30]=0;
        fm.words[fb[1]+0xd4]=shown?15:14;
        for(U32 off:{0x128u,0x12cu,0x130u,0x134u})fm.words[fb[1]+off]=std::bit_cast<U32>(alpha);
        fh.Pass(fm,fmanager,5);assert(fh.active);auto before=fm.words;
        fh.Pass(fm,fmanager,3);fh.Begin(fm,fl);
        for(auto node:faded)for(U32 off:{0x128u,0x12cu,0x130u,0x134u})
            assert(std::bit_cast<float>(fm.words[node+off])==.8f*(shown?1-alpha:1.f));
        fh.End(fm);assert(fm.words==before);
    }
    fm.words=f_original;fm.words[fa+0x18]=9;auto f_invalid=fm.words;fh.Pass(fm,fmanager,5);assert(!fh.active&&fm.words==f_invalid);
    fm.words=f_original;auto unrelated_file=fm.Layout("Other");fm.Queue(f3,std::vector<U32>(32,unrelated_file));auto f_full=fm.words;
    fh.Pass(fm,fmanager,5);assert(!fh.active&&fm.words==f_full);
    // One free slot cannot fit both the stones and the summary: no partial routing.
    fm.words=f_original;fm.Queue(f3,std::vector<U32>(31,unrelated_file));f_full=fm.words;
    fh.Pass(fm,fmanager,5);assert(!fh.active&&fm.words==f_full);
    // Preserve unrelated detail/top entries and put the summary after the stones.
    fm.words=f_original;fm.Queue(f2,{unrelated_file,fs,unrelated_file});fm.Queue(f3,{unrelated_file});
    fh.Pass(fm,fmanager,5);assert(fh.active);
    assert(fm.words[f2+0x844]==2&&fm.words[f2+4+0x80]==unrelated_file&&fm.words[f2+8+0x80]==unrelated_file);
    assert(fm.words[f3+4+0x80]==unrelated_file&&fm.words[f3+8+0x80]==fl&&fm.words[f3+12+0x80]==fs);
    fm.words=f_original;fm.words[f5+0x808]=0;fm.words[f5+0x844]=0;fh.Pass(fm,fmanager,5);assert(!fh.active);
    fm.words=f_original;
    auto popup=fm.Layout("PopupWindow"),pa=fm.Widget("all");fm.Children(popup+8,{pa});
    std::vector<U32> parts;
    for(auto name:{"cursor_g","window_touch_range","icon_a_btn","activity_indicator","e_message_g",
                   "btn_delete_g","btn_no_g","btn_yes_g","btn_cancel_g","btn_quit_g","btn_overwrite_g","window_g","black_screen_g"})
        parts.push_back(fm.Widget(name,100,60));
    {
        const auto button=fm.Widget("btn_overwrite"),idle=fm.Widget("idle"),press=fm.Widget("pressed");
        fm.Children(parts[10],{button});fm.Children(button,{idle,press});
        const auto old_sampling=MM3D::HudSampling::active.load();
        Hook inventory;
        for(bool pressed:{false,true}) {
            const auto cap=fm.Widget(pressed?"btn_overwrite_press_pane":"btn_overwrite_pane");
            const auto label=fm.Widget(pressed?"btn_overwrite_press_pane01":"btn_overwrite_pane01");
            fm.Children(pressed?press:idle,{cap,label});
            fm.Children(pa,parts);
            fm.Write(idle+0xd4,pressed?14:15);fm.Write(press+0xd4,pressed?15:14);
            const auto cap_geo=fm.Alloc(0x7c),label_geo=fm.Alloc(0x7c);
            for(auto [pane,geo]:{std::pair{cap,cap_geo},std::pair{label,label_geo}}) {
                fm.Write(pane+0x28,geo);fm.Write(geo+4,6);
                const std::array cell{152,pane==cap?110:144,pane==cap?16:104,34};
                for(unsigned j=0;j<4;++j)fm.Write(geo+0x28+4*j,std::bit_cast<U32>(cell[j]/256.f));
            }
            for(auto mode:{MM3D::HudSampling::Mode::Nearest,MM3D::HudSampling::Mode::Linear,
                           MM3D::HudSampling::Mode::GameDefault}) {
                MM3D::HudSampling::active=mode;
                const auto before=fm.words;inventory.Begin(fm,popup);
                const float inset=mode==MM3D::HudSampling::Mode::Nearest?0.f:.5f;
                const auto u=[&](U32 addr){return 256.f*std::bit_cast<float>(fm.words.at(addr));};
                assert(u(cap_geo+0x28)+u(cap_geo+0x30)==168.f-inset);
                assert(u(label_geo+0x28)==152.f+inset);
                inventory.End(fm);assert(fm.words==before);
            }
        }
        MM3D::HudSampling::active=old_sampling;
    }
    fm.Children(pa,parts);fm.Queue(f5,{fl,popup});
    fo.poses[MM3D::NativeFileSelect::Popup]={40,10,.5f};MM3D::NativeFileSelect::Apply(fo);
    fh.Pass(fm,fmanager,5);assert(fh.active&&fm.words[f3+0x844]==3);
    assert(fm.words[f3+4+15*0x80]==popup);
    assert(fm.words[f3+4+0x80]==fl&&fm.words[f3+8+0x80]==fs&&fm.words[f2+0x844]==0);
    auto popup_routed=fm.words;
    fh.Begin(fm,popup);assert(fm.words[popup+8+0xd4]==14);fh.End(fm);assert(fm.words==popup_routed);
    fh.Pass(fm,fmanager,3);fh.Begin(fm,popup);
    for(unsigned i=0;i<12;++i)assert(std::bit_cast<float>(fm.words[parts[i]+0xec])==90);
    assert(std::bit_cast<float>(fm.words[parts.back()+0xec])==125);
    fh.End(fm);assert(fm.words==popup_routed);
    fh.Begin(fm,popup,true);
    assert(std::abs(std::bit_cast<float>(fm.words[parts.back()+0xec])-120.f)<.001f);
    fh.End(fm);assert(fm.words==popup_routed);
    MM3D::NameKeyboard::keyboard.view.saving=true;
    fh.Begin(fm,popup);assert(!(fm.words[popup+8+0xd4]&1)); // Empty opening frame.
    fh.End(fm);assert(fm.words==popup_routed);
    fm.words[popup+0x174]=0x010b; // Native save progress, opening.
    const U32 throbber=fm.Layout("Throbber"),group=fm.Widget("all"),sprite=fm.Widget("activity_pane");
    const U32 rect=fm.Alloc(0x7c);
    fm.Children(throbber+8,{group});fm.Children(group,{sprite});
    fm.words[parts[3]+0x20]=throbber;fm.words[sprite+0x28]=rect;
    const auto putf=[&](U32 at,float v){fm.words[at]=std::bit_cast<U32>(v);};
    const auto getf=[&](U32 at){return std::bit_cast<float>(fm.words.at(at));};
    putf(rect+0x14,-16);putf(rect+0x18,-16);putf(rect+0x20,32);putf(rect+0x24,32);
    const U32 first=fm.Widget("window_pane00"),last_group=fm.Widget("window_pane08_g");
    const U32 last=fm.Widget("window_pane08"),first_rect=fm.Alloc(0x7c),last_rect=fm.Alloc(0x7c);
    fm.Children(parts[11],{first,last_group});fm.Children(last_group,{last});
    fm.words[first+0x28]=first_rect;fm.words[last+0x28]=last_rect;
    putf(first_rect+0x14,-148);putf(first_rect+0x18,-60);
    putf(last_rect+0x14,132);putf(last_rect+0x18,68);putf(last_rect+0x20,16);putf(last_rect+0x24,16);
    for(U32 node:{parts[3],sprite}) {putf(node+0xec,280);putf(node+0xfc,172);}
    for(U32 node:{first,last}) {putf(node+0xec,160);putf(node+0xfc,112);}
    for(U32 node:{sprite,first,last,parts[4]})putf(node+0x134,.8f);
    for(float alpha:{0.f,.5f,1.f}) for(float zoom:{.5f,1.f,1.1f}) {
        for(U32 node:{first,last}) {putf(node+0xe0,zoom);putf(node+0xf4,zoom);}
        MM3D::NameKeyboard::keyboard.view.popup_alpha=alpha;
        const auto before=fm.words;fh.Begin(fm,popup);
        if(alpha==0)assert(!(fm.words[popup+8+0xd4]&1));
        else {
            assert((fm.words[parts[11]+0xd4]&1) && !(fm.words[parts.back()+0xd4]&1));
            assert(std::abs((getf(first+0xec)+getf(last+0xec))*.5f-120)<.001f);
            assert(std::abs((getf(first+0xfc)+getf(last+0xfc))*.5f+12*zoom*.5f-70)<.001f);
            for(U32 node:{sprite,first,last,parts[4]})assert(getf(node+0x134)==.8f*alpha);
            const float right=getf(last+0xec)+148*getf(last+0xe0);
            const float bottom=getf(last+0xfc)+84*getf(last+0xf4);
            assert(std::abs(right-getf(sprite+0xec)-28*.5f)<.001f);
            assert(std::abs(bottom-getf(sprite+0xfc)-24*.5f)<.001f);
        }
        fh.End(fm);assert(fm.words==before);
    }
    MM3D::NameKeyboard::Reset();
    {
        const U32 sky=fm.Layout("UpFileSelectBg"),sky_all=fm.Widget("all");
        const U32 cover_group=fm.Widget("black_screen"),cover_pane=fm.Widget("black_screen_pane");
        const U32 sky_art=fm.Widget("up_title_bg_pane00"),owner=fm.Alloc(0x5dc);
        fm.Children(sky+8,{sky_all});fm.Children(sky_all,{cover_group,sky_art});fm.Children(cover_group,{cover_pane});
        fm.words[0x72f5c4]=owner;fm.words[owner]=0x63a550;fm.words[owner+0x28]=sky;
        fm.words[owner+0x5d0]=2; // B from the file list returns to the title.
        for(float alpha:{0.f,.25f,.75f,1.f,0.f}) {
            fm.Queue(f3,{});fm.words[f3+0x804+15*4]=0;fm.Queue(f2,{fs});
            const bool handoff=fm.words[0x72f5c4]==0;
            putf(cover_pane+0x134,alpha);
            for(U32 off:{0x128u,0x12cu,0x130u,0x134u})putf(fb[1]+off,alpha);
            fh.Pass(fm,fmanager,5);
            assert(fh.active && fh.exit_sky==sky && fm.words[f3+8+15*0x80]==sky);
            const auto before=fm.words;
            fh.Pass(fm,fmanager,0);fh.Begin(fm,sky);assert(!(fm.words[cover_group+0xd4]&1));
            fh.End(fm);assert(fm.words==before);
            fh.Pass(fm,fmanager,3);fh.Begin(fm,sky);
            assert(getf(cover_pane+0x134)==fh.exit_cover && (fm.words[cover_group+0xd4]&1));
            assert(fh.exit_cover==(handoff?1.f:alpha));
            assert(!(fm.words[sky_art+0xd4]&1));fh.End(fm);assert(fm.words==before);
            fh.Begin(fm,fl);assert((fm.words[fl+8+0xd4]&1) && fh.backdrop_opacity==1 && fh.stone_opacity==1);fh.End(fm);
            if(alpha==1)fm.words[0x72f5c4]=0; // Last file buffer survives scene handoff.
        }
        assert(fh.exit_cover==1);
        // Start may enter an intermediate controller check after reaching black.
        // Keep the completed cover below any native modal until gameplay takes over.
        fm.words[0x72f5c4]=owner;fm.words[owner+0x5d0]=0;fm.words[owner+0x5bc]=0x505;
        fm.Queue(f3,{});fm.words[f3+0x804+15*4]=0;fm.Queue(f2,{fs});
        putf(cover_pane+0x134,0);
        fh.Pass(fm,fmanager,5);
        assert(fh.exit_sky==sky && fh.exit_cover==1 && fm.words[f3+4+15*0x80]==sky &&
               fm.words[f3+8+15*0x80]==popup);
        fh.returning_panel=0;fh.exit_cover=0;
    }
    MM3D::NameKeyboard::Reset();
    // At the highest priority, the three relocated layouts share one bucket.
    fm.words=popup_routed;fm.Queue(f3,{});fm.words[f3+0x804+15*4]=0;fm.words[f3+0x844]=0;
    fm.Queue(f2,{fs});fm.Queue(f5,{});
    fm.words[f5+4+15*0x80]=fl;fm.words[f5+8+15*0x80]=popup;
    fm.words[f5+0x804+15*4]=2;fm.words[f5+0x844]=2;
    const auto highest=fm.words;
    fh.Pass(fm,fmanager,5);assert(fh.active);
    assert(fm.words[f3+4+15*0x80]==fl&&fm.words[f3+8+15*0x80]==fs&&fm.words[f3+12+15*0x80]==popup);
    fm.words=highest;
    for(unsigned i=0;i<30;++i)fm.words[f3+4+15*0x80+4*i]=unrelated_file;
    fm.words[f3+0x804+15*4]=30;fm.words[f3+0x844]=30;
    const auto insufficient=fm.words;fh.Pass(fm,fmanager,5);assert(!fh.active&&fm.words==insufficient);
    // A missing destination must not leave one queue partially modified.
    fm.words=highest;fm.words.erase(f3+12+15*0x80);
    const auto unreadable=fm.words;fh.Pass(fm,fmanager,5);assert(!fh.active&&fm.words==unreadable);
    auto backdrop=nm.Layout("CommonUpBg",0,0);auto backdrop_before=nm.words;
    nh.Pass(nm,nmanager,2);nh.Begin(nm,backdrop,true);
    assert(std::abs(std::bit_cast<float>(nm.words[backdrop+8+0xec])+13.333333f)<.001f);
    nh.End(nm);assert(nm.words==backdrop_before);
    nh.Begin(nm,backdrop,false);assert(nm.words==backdrop_before);nh.End(nm);
    {
        auto all=nm.Widget("all"),wood=nm.Widget("common_bg_up_pane0");
        nm.Children(backdrop+8,{all});nm.Children(all,{wood});
        for(U32 channel:{0x128u,0x12cu,0x130u,0x134u})nm.Write(wood+channel,std::bit_cast<U32>(.8f));
        const auto before=nm.words;
        const auto previous=MM3D::NativeMenuRate::scene.load();
        MM3D::NativeNotebook::background_darkness=.5f;
        for(bool notebook:{false,true})for(bool wide:{false,true}) {
            using Scene=MM3D::NativeMenuRate::Scene;
            MM3D::NativeMenuRate::scene=notebook?Scene::Notebook:Scene::Items;
            nh.Begin(nm,backdrop,wide);
            for(U32 channel:{0x128u,0x12cu,0x130u})
                assert(nm.words[wood+channel]==std::bit_cast<U32>(notebook?.4f:.8f));
            assert(nm.words[wood+0x134]==std::bit_cast<U32>(.8f));
            nh.End(nm);assert(nm.words==before);
        }
        MM3D::NativeNotebook::Apply(no);
        MM3D::NativeNotebook::background_darkness=0.f;
        MM3D::NativeMenuRate::scene=previous;
    }
    MM3D::NotebookRows::enabled=true;
    MM3D::NotebookRows::Hook rw;Memory rm;
    auto ro=rm.Alloc(0x800),ru=rm.Layout("UpQuestlist");rm.words[ro+0x34]=ru;
    rm.words[ro+0x254]=0x112201fe;rm.words[ro+0x70]=20u<<24;
    constexpr std::array<unsigned,9> order{7,5,3,1,0,2,4,6,8};
    std::array<U32,9> anchors{};
    for(unsigned i=0;i<9;++i){anchors[i]=rm.Widget("slot",212,-25+38.f*i);rm.words[anchors[i]+0x20]=rm.Layout("QuestPlate",212,-25+38.f*i);rm.words[ro+0x138+4*order[i]]=anchors[i];}
    for(auto anchor:anchors)rm.words[anchor+0x134]=std::bit_cast<U32>(1.f);
    auto rb=rm.words;rw.Enter(rm,ro);assert(rw.padding==2&&rm.words[ro+0x254]==0x11220100);
    for(unsigned i=0;i<9;++i)assert(rm.words[ro+0x138+4*order[i]]==anchors[(i+2)%9]);
    rw.Leave(rm);assert(rm.words==rb);
    std::vector<MM3D::NativeInventory::Hook::Write> extra;MM3D::NativeInventory::Hook rh;
    // Preserve native staggered travel; attached art
    // and selected cursor follow, with no horizontal reflection of the art.
    for(unsigned i=0;i<9;++i) {
        rm.words[anchors[i]+0xec]=std::bit_cast<U32>(212.f+20.f*i);
        rm.words[rm.words[anchors[i]+0x20]+8+0xec]=std::bit_cast<U32>(212.f+20.f*i);
    }
    auto slide_before=rm.words;
    assert(rw.Expand(rm,ru,rh,extra));for(auto w:extra)rm.Write(w.address,w.after);
    for(unsigned i=0;i<9;++i) {
        assert(std::bit_cast<float>(rm.words[anchors[i]+0xec])==212.f-20.f*(i==0?8:i==8?0:i));
        assert(std::bit_cast<float>(rm.words[rm.words[anchors[i]+0x20]+8+0xec])==212.f-20.f*(i==0?8:i==8?0:i));
        assert(std::bit_cast<float>(rm.words[anchors[i]+0xe0])==1.f);
    }
    for(auto i=extra.rbegin();i!=extra.rend();++i)rm.Write(i->address,i->before);
    assert(rm.words==slide_before);
    auto slide_cursor=rm.Layout("CursorQuestPlate",272,89);
    extra.clear();assert(rw.Expand(rm,slide_cursor,rh,extra));
    for(auto w:extra)rm.Write(w.address,w.after);
    // Native selection1 - start(-2) = position3, held by anchor3.
    assert(std::bit_cast<float>(rm.words[slide_cursor+8+0xec])==152.f);
    rm.words=rb;extra.clear();
    const U32 buffer_child=rm.words[anchors[0]+0x20]+8;
    rm.words[anchors[0]+0x134]=std::bit_cast<U32>(1.f);
    rm.words[buffer_child+0x134]=std::bit_cast<U32>(.75f);
    assert(rw.Expand(rm,ru,rh,extra)); // remember visible subtree opacity
    rm.words[anchors[0]+0x134]=0;rm.words[buffer_child+0x134]=0;
    rm.words[anchors[7]+0xec]=std::bit_cast<U32>(400.f);
    auto row_all=rm.Widget("all"),buffer_group=rm.Widget("null_plate07");
    std::vector<U32> native_groups{buffer_group};
    for(unsigned i=1;i<13;++i)native_groups.push_back(rm.Widget("other"));
    rm.Children(ru+8,{row_all});rm.Children(row_all,native_groups);
    rm.words[row_all+0x134]=std::bit_cast<U32>(.8f);
    rm.words[buffer_group+0x134]=0;
    auto closing_rows=rm.words;extra.clear();
    assert(rw.Expand(rm,ru,rh,extra));for(auto w:extra)rm.Write(w.address,w.after);
    assert(std::abs(std::bit_cast<float>(rm.words[anchors[0]+0xec])-24.f)<.001f);
    assert(std::bit_cast<float>(rm.words[buffer_child+0x134])==.75f);
    assert(std::bit_cast<float>(rm.words[buffer_group+0x134])==.8f);
    for(auto i=extra.rbegin();i!=extra.rend();++i)rm.Write(i->address,i->before);
    assert(rm.words==closing_rows);
    extra.clear();assert(rw.Expand(rm,buffer_child-8,rh,extra));
    for(auto w:extra)rm.Write(w.address,w.after);
    assert(std::bit_cast<float>(rm.words[buffer_child+0x134])==.75f);
    for(auto i=extra.rbegin();i!=extra.rend();++i)rm.Write(i->address,i->before);
    assert(rm.words==closing_rows);
    // During the event-update fade slot 08 has no authored opacity
    // keys, and the zero endpoint on slot 07 is intentional for this clip.
    {
        auto fade=rm;
        const U32 normal=fade.Widget("null_plate00"),spare=fade.Widget("null_plate08");
        native_groups[1]=normal;native_groups[2]=spare;fade.Children(row_all,native_groups);
        const U32 players=fade.Alloc(4),player=fade.Alloc(0x18),clip=fade.Alloc(0x18);
        fade.Write(ru+0x14c,players);fade.Write(ru+0x150,1);fade.Write(players,player);fade.Write(player+12,clip);
        for(const char* name:{"out_update_anim","in_update_anim","out_up_questlist_anim"}) {
            fade.Write(clip+8,fade.String(name));
            for(float opacity:{1.f,.75f,.125f,0.f,.375f,1.f}) {
                const U32 alpha=std::bit_cast<U32>(opacity);
                fade.Write(normal+0xd0,alpha);fade.Write(spare+0xd0,std::bit_cast<U32>(1.f));
                fade.Write(spare+0xd4,15);fade.Write(spare+0xd8,~0u);
                const auto before=fade.words;
                rw.PrepareUpdateFade(fade,ru);
                if(std::string_view(name)=="out_up_questlist_anim") {
                    assert(!rw.updating_events && fade.words==before);continue;
                }
                assert(rw.updating_events==(opacity!=1.f) && fade.Read(spare+0xd0)==alpha);
                assert(fade.Read(spare+0xd4)==(15u|(1u<<26)));
                assert(((*fade.Read(spare+0xd8)>>26)&1)==(opacity==1.f));
                if(opacity==1.f)continue;
                extra.clear();assert(rw.Expand(fade,buffer_child-8,rh,extra) && extra.empty());
                extra.clear();assert(rw.Expand(fade,ru,rh,extra));
                for(auto w:extra)assert(w.address!=buffer_child+0x134 && w.address!=buffer_group+0x134);
            }
        }
    }
    // Visible-rank exit order survives recycled slots after scrolling. Drive
    // the actual seven native tracks at mid-exit and their final frame.
    const auto initial_positions=rw.positions;
    for(unsigned rotation:{0u,1u,4u})for(float frame:{8.5f,11.f}) {
        rm.words=rb;rm.words[anchors[0]+0x134]=0;
        for(unsigned i=0;i<9;++i)rw.positions[i]=int((i+rotation)%9);
        rm.words[ro+0x254]=0; // selected first row; hide final buffer event
        for(unsigned i=1;i<=7;++i)
            rm.words[anchors[i]+0xec]=std::bit_cast<U32>(212.f+388.f*std::clamp((frame-float(i+1))/3.f,0.f,1.f));
        auto before_exit=rm.words;extra.clear();
        assert(rw.Expand(rm,ru,rh,extra));for(auto w:extra)rm.Write(w.address,w.after);
        std::array<float,8> xs{};
        for(unsigned i=0;i<9;++i)if(rw.positions[i]<8) {
            const auto rank=rw.positions[i];
            xs[rank]=std::bit_cast<float>(rm.words[anchors[i]+0xec]);
            const float expected=212.f-388.f*std::clamp((frame-(2.f+6.f*rank/7.f))/3.f,0.f,1.f);
            assert(std::abs(xs[rank]-expected)<.001f);
        }
        if(frame<11)assert(xs[5]<xs[6]&&xs[6]<xs[7]);
        else for(float x:xs)assert(std::abs(x+176.f)<.001f);
        for(auto i=extra.rbegin();i!=extra.rend();++i)rm.Write(i->address,i->before);
        assert(rm.words==before_exit);
    }
    rw.positions=initial_positions;
    rm.words=rb;extra.clear();
    assert(rw.Expand(rm,ru,rh,extra));for(auto w:extra)rm.Write(w.address,w.after);
    assert(std::bit_cast<float>(rm.words[anchors[0]+0xfc])==317);
    assert(!(rm.words[anchors[1]+0xd4]&1));
    for(auto i=extra.rbegin();i!=extra.rend();++i)rm.Write(i->address,i->before);assert(rm.words==rb);
    // At the end of down-scroll the first two anchors coincide. Expansion
    // must retain spacing and must not fail (formerly caused native-size flashes).
    rm.words[anchors[1]+0xfc]=std::bit_cast<U32>(-25.f);
    rm.words[anchors[4]+0xfc]=std::bit_cast<U32>(89.f);
    auto loaded=rm.Layout("QuestPlate");rm.words[anchors[8]+0x20]=loaded;
    rm.words[anchors[8]+0xd4]&=~1u;
    auto animated=rm.words;extra.clear();assert(rw.Expand(rm,ru,rh,extra));
    for(auto w:extra)rm.Write(w.address,w.after);
    assert(std::bit_cast<float>(rm.words[anchors[0]+0xfc])==317);
    assert(!(rm.words[anchors[1]+0xd4]&1));
    assert(rm.words[anchors[8]+0xd4]&1u);
    for(auto i=extra.rbegin();i!=extra.rend();++i)rm.Write(i->address,i->before);assert(rm.words==animated);
    rm.words=rb;
    rm.words[ro+0x254]=0x1122130d; // selected19, native start13, total20
    auto end_before=rm.words;rw.Enter(rm,ro);
    assert((rm.words[ro+0x254]&255)==11);
    rw.Leave(rm);assert(rm.words==end_before);
    assert(rw.positions[7]==-2&&rw.positions[8]==-1);
    extra.clear();assert(rw.Expand(rm,ru,rh,extra));
    for(auto w:extra)rm.Write(w.address,w.after);
    unsigned visible_rows=0;for(auto node:anchors)visible_rows+=bool(rm.words[node+0xd4]&1);
    assert(visible_rows==8);assert(rm.words[anchors[6]+0xd4]&1); // selected last stays visible
    for(auto i=extra.rbegin();i!=extra.rend();++i)rm.Write(i->address,i->before);
    assert(rm.words==end_before);
    rm.words[ro+0x254]=0x1122120d; // up one: last event must remain visible
    extra.clear();assert(rw.Expand(rm,ru,rh,extra));
    for(auto w:extra)rm.Write(w.address,w.after);
    assert(rm.words[anchors[6]+0xd4]&1);
    auto cursor_layout=rm.Layout("CursorQuestPlate",212,89);
    extra.clear();assert(rw.Expand(rm,cursor_layout,rh,extra));
    for(auto w:extra)rm.Write(w.address,w.after);
    assert(std::bit_cast<float>(rm.words[cursor_layout+8+0xfc])==279);
    rm.words=rb;
    MM3D::NotebookRows::enabled=false;rw.Enter(rm,ro);assert(!rw.padding&&rm.words==rb);MM3D::NotebookRows::enabled=true;
    MM3D::NotebookRows::enabled=true;
    assert(rw.ImmediateScroll(rm,ro,0x27,0x123400));
    assert(!rw.ImmediateScroll(rm,ro,0x26,0x123400));
    assert(!rw.ImmediateScroll(rm,ro,0x27,0));
    MM3D::NotebookRows::enabled=false;assert(!rw.ImmediateScroll(rm,ro,0x27,0x123400));
    MM3D::NotebookRows::enabled=true;
    LoadingIconChecks();
    PressStartChecks();
    NotebookPromptChecks();
    ItemPresentChecks();
    MaskPresentChecks();
    InventoryNavigationChecks();
    BottomStripNavigationChecks();
    InventoryTransitionChecks();
    std::cout<<"Native menu signatures, routing, transforms/restoration and guarded paths passed.\n";
    return 0;
}
