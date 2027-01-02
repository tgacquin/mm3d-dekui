// Focused player HUD checks; reuses the native widget-memory fixture.
// clang++ -std=c++20 -Isrc tools/mm3d/player_hud_check.cpp -o /tmp/player-hud-check
#define main native_inventory_checks_main
#include "native_inventory_check.cpp"
#undef main
#include <map>
#include "mm3d/player_hud.h"
#include "mm3d/item_shadow.h"
namespace P = MM3D::PlayerHud;
namespace H = MM3D::HudAdjustments;
// Exercise the calibrated placement at its reference size. Overall zoom of
// the finished layout is exercised separately below.
static float StepFactor(float step){return 1.f+.05f*step;}
static void ApplyNativeLayout(const H::Options& o){
    const auto layout=H::Compose(o.authored,o.player);
    H::ApplyResolved(o,layout,layout.overall);
}
void ItemShadowChecks() {
    namespace R=MM3D::ItemShadow;
    Memory m;R::Hook hook;
    const auto layout=m.Layout("Hud2"),all=m.Widget("all"),group=m.Widget("non_essential_g");
    const auto row=m.Widget("rupee_g"),icon=m.Widget("icon_rupy"),digits=m.Widget("num_rupy");
    m.Children(layout+8,{all});m.Children(all,{group});m.Children(group,{row});m.Children(row,{icon,digits});
    m.words[row+0x134]=std::bit_cast<U32>(.6f);
    const auto sprite=[&](const char* name,float width,float height) {
        const auto pane=m.Widget(name,10,20),geo=m.Alloc(0x7c);
        m.words[pane+0x28]=geo;m.words[geo+4]=6;m.words[pane+0x134]=std::bit_cast<U32>(.6f);
        m.words[geo+0x20]=std::bit_cast<U32>(width);m.words[geo+0x24]=std::bit_cast<U32>(height);
        m.words[geo+0x30]=std::bit_cast<U32>(width/(width==12?128:512));
        m.words[geo+0x34]=std::bit_cast<U32>(height/(width==12?128:256));
        return pane;
    };
    const auto gem=sprite("icon_rupy_pane",18,18);
    m.Children(icon,{gem});
    std::vector<U32> ranks,glyphs;
    for(const char* name:{"rank_a","rank_ten","rank_hundred"}) {
        auto rank=m.Widget(name),number=m.Layout("NumAll"),face=m.Widget("number00");
        m.words[rank+0x20]=number;m.Children(number+8,{face});
        auto glyph=sprite("num00_pane",12,22);
        const auto x=std::bit_cast<U32>(48.f-12*ranks.size());
        m.words[glyph+0xec]=m.words[rank+0xec]=x;
        m.words[rank+0xfc]=m.words[glyph+0xfc];
        m.Children(face,{glyph});ranks.push_back(rank);glyphs.push_back(glyph);
    }
    m.Children(digits,ranks);
    const U32 sp=(m.Alloc(0x5000)+0x5000)&~7u;
    const U32 content=m.Widget("existing_hud_root"); // e.g. the styled magic meter
    R::Apply({true,2,1,.3f,.5f});MM3D::HudAppearance::renderer_active=true;
    for(unsigned count=1;count<=3;++count) {
        for(unsigned i=0;i<3;++i)m.words[ranks[i]+0xd4]=i<count?15:14;
        const auto before=m.words;
        const U32 root=hook.Root(m,layout,content,sp);
        assert(root!=content&&m.words[root+0x18]==2&&m.words[root+0x140]==content);
        const U32 shadow=m.words[root+0x144],geo=m.words[shadow+0x28];
        assert(std::bit_cast<float>(m.words[geo+0x28])==R::UVTag);
        assert(std::bit_cast<float>(m.words[shadow+0xec])==12&&std::bit_cast<float>(m.words[shadow+0xfc])==21);
        assert(std::bit_cast<float>(m.words[shadow+0x134])==.3f);
        assert(hook.scratch.End(m)==sp&&m.words==before);

        // Compare to the ordinary shared transform at several HUD and editor scales.
        const auto f=[&](U32 addr){return std::bit_cast<float>(m.words.at(addr));};
        for(int steps:{-6,0,8}) {
            H::Options hud;hud.player.parts[H::Rupees].scale=StepFactor(steps);ApplyNativeLayout(hud);
            P::ApplyRupeeKeys({2,3,1.25f});P::ApplyRupeeNumber({});
            P::Hook placement;placement.Begin(m,layout);
            const float shared=H::Scale(H::Rupees)*1.25f,ux=f(ranks[0]+0xec),uy=f(ranks[0]+0xfc);
            const float gx=f(gem+0xec),gy=f(gem+0xfc);
            assert(std::abs(f(gem+0xe0)-shared)<.0001f&&std::abs(f(glyphs[0]+0xe0)-shared)<.0001f);
            placement.End(m);
            for(float spacing:{0.f,-2.5f,3.f}) {
                P::ApplyRupeeNumber({7,-4,1.5f},spacing);
                placement.Begin(m,layout);
                assert(f(gem+0xec)==gx&&f(gem+0xfc)==gy&&std::abs(f(gem+0xe0)-shared)<.0001f);
                for(unsigned i=0;i<count;++i) {
                    assert(std::abs(f(glyphs[i]+0xec)-(ux+shared*(7-(12.f+spacing)*1.5f*i)))<.0001f);
                    assert(std::abs(f(glyphs[i]+0xfc)-(uy-shared*4))<.0001f);
                    assert(std::abs(f(glyphs[i]+0xe0)-shared*1.5f)<.0001f);
                }
                placement.End(m);assert(m.words==before);
            }
        }
    }
    ApplyNativeLayout({});P::ApplyRupeeKeys({});P::ApplyRupeeNumber({});
    const auto key_row=m.Widget("key_g"),key_icon=m.Widget("icon_key"),key=sprite("icon_key_pane",24,24);
    const auto key_count=m.Widget("num_key");
    m.Children(group,{row,key_row});m.Children(key_row,{key_icon,key_count});m.Children(key_icon,{key});
    const U32 key_geo=m.words[key+0x28],gem_geo=m.words[gem+0x28];
    const auto set=[&](U32 address,float value){m.words[address]=std::bit_cast<U32>(value);};
    const auto get=[&](U32 address){return std::bit_cast<float>(m.words.at(address));};
    set(key_row+0x134,.4f);set(key+0x134,.4f);set(key+0xe0,1.5f);set(key+0xf4,2.f);
    set(key_geo+0x28,456.f/512);set(key_geo+0x2c,96.f/256);
    set(gem_geo+0x28,456.f/512);set(gem_geo+0x2c,60.f/256);
    for (unsigned visible : {3u, 2u, 1u, 0u}) {
        m.words[row+0xd4]=visible&1?15:14;
        m.words[key_row+0xd4]=visible&2?15:14;
        const auto before=m.words;
        const U32 root=hook.Root(m,layout,content,sp);
        if (!visible) {
            assert(root==content && hook.scratch.End(m)==0 && m.words==before);
            continue;
        }
        unsigned child=1;
        assert(m.words.at(root+0x140)==content);
        for(auto kind:{R::Rupee,R::Key}) {
            if(!(visible&(1u<<kind)))continue;
            const U32 pane=m.words.at(root+0x140+4*child++),geo=m.words.at(pane+0x28);
            const bool is_key=kind==R::Key;
            const U32 src=is_key?key_geo:gem_geo;
            assert(get(geo+0x28)==R::UVTag+float(kind)+get(src+0x28) && get(geo+0x2c)==get(src+0x2c));
            assert(R::MatchesCell(kind,get(geo+0x30),get(geo+0x34)));
            assert(get(geo+0x20)==2*get(src+0x20) && get(geo+0x24)==2*get(src+0x24));
            assert(get(pane+0xec)==(is_key?13:12) && get(pane+0xfc)==(is_key?22:21));
            assert(get(pane+0x134)==(is_key?.2f:.3f));
        }
        assert(m.words.at(root+0x18)==child && hook.scratch.End(m)==sp && m.words==before);
    }
    {
        const U32 carrots=m.Widget("carrot_status"),slot=m.Widget("carrot00"),sub=m.Layout("Carrot");
        const U32 all_carrot=m.Widget("all"),face_group=m.Widget("carrot_g"),spent_group=m.Widget("carrot_unuseable_g");
        const U32 face=sprite("carrot_pane",20,20),spent=sprite("carrot_unuseable_pane",20,20);
        const U32 flash=sprite("carrot_effect_pane",20,20);
        m.words[slot+0x20]=sub;m.Children(group,{carrots});m.Children(carrots,{slot});
        m.Children(sub+8,{all_carrot});m.Children(all_carrot,{face_group,spent_group,flash});
        m.Children(face_group,{face});m.Children(spent_group,{spent});
        for(U32 source:{face,spent}) {set(source+0xe0,2);set(source+0xf4,2);}
        R::Apply({false});
        for(bool on:{false,true})for(bool used:{false,true}) {
            R::ApplyCarrots({on});
            m.words[face_group+0xd4]=used?14:15;m.words[spent_group+0xd4]=used?15:14;
            const auto before=m.words;
            const U32 root=hook.Root(m,layout,content,sp);
            if(on) {
                assert(root!=content&&m.words.at(root+0x18)==2);
                const U32 n=m.words.at(root+0x144),g=m.words.at(n+0x28);
                assert(get(n+0xec)==11.5f&&get(n+0xfc)==21.4f&&get(n+0x128)==0);
                assert(get(n+0xe0)==2&&get(g+0x20)==20&&get(g+0x28)==0);
                assert(std::abs(get(n+0x134)-.24f)<1e-6f);
            } else assert(root==content);
            hook.scratch.End(m);assert(m.words==before);
        }
        R::ApplyCarrots({});R::Apply({true,2,1,.3f,.5f});m.Children(group,{row,key_row});
    }
    for(const char* non_counter:{"Hud","HudItemIconSet"}) {
        const auto other=m.Layout(non_counter);
        assert(hook.Root(m,other,other+8,sp)==other+8&&hook.scratch.End(m)==0);
    }
    // The same key geometry uses its resolved UV transform for the Spider House token.
    m.words[key_row+0xd4]=15;
    set(key+0x110,1);set(key+0x120,1);set(key+0x118,-24.f/512);
    const auto token_before=m.words;
    const auto token_root=hook.Root(m,layout,content,sp);
    assert(token_root!=content);
    const auto token=m.words.at(token_root+0x144),token_geo=m.words.at(token+0x28);
    assert(get(token_geo+0x28)+get(token+0x118)==R::UVTag+1+432.f/512);
    assert(get(token_geo+0x2c)==96.f/256);
    assert(hook.scratch.End(m)==sp&&m.words==token_before);
    m.words[row+0xd4]=m.words[key_row+0xd4]=15;
    // A never-shown NumAll column starts with an identity matrix. Once drawn,
    // it keeps its resolved matrix even after the balance drops below 100.
    {
        const auto saved=m.words;
        const float row_scale=2.15f; // Combined scale from the 97 -> 105 capture.
        H::Options hud;hud.player.parts[H::Rupees].scale=row_scale;ApplyNativeLayout(hud);
        for(U32 digit:glyphs)set(m.words[digit+0x28]+0x14,-6.f);
        set(gem+0xec,5.f/12.f);
        const float expected=get(gem+0xec)*row_scale-6.f*(1.f-row_scale);
        std::array<float,4> before{};
        unsigned step=0;
        for(auto [visible,resolved]:{std::pair{false,false},{true,true},{false,true},{true,true}}) {
            m.words[ranks[2]+0xd4]=visible?15:14;
            set(glyphs[2]+0xec,resolved?24.f:0.f);
            // Fresh draw hook, including starting directly with three digits.
            P::Hook placement;const auto original=m.words;placement.Begin(m,layout);
            const std::array<float,4> positions{get(gem+0xec),get(glyphs[0]+0xec),
                get(glyphs[1]+0xec),get(key+0xec)};
            assert(std::abs(positions[0]-expected)<.0001f);
            if(step++==0)before=positions;
            else assert(positions==before);
            placement.End(m);assert(m.words==original);
        }
        m.words=saved;ApplyNativeLayout({});
    }
    const auto key_tens=m.Widget("num_key_rank_ten");
    m.Children(key_row,{key_tens,key_count,key_icon});
    const auto key_digit=[&](U32 rank,float x,float y) {
        const auto number=m.Layout("NumAll"),glyph=sprite("num00_pane",12,22);
        m.words[rank+0x20]=number;m.Children(number+8,{glyph});
        set(rank+0xec,x);set(glyph+0xec,x);set(rank+0xfc,y);set(glyph+0xfc,y);
        return glyph;
    };
    const auto units_glyph=key_digit(key_count,53,161),tens_glyph=key_digit(key_tens,42,163);
    H::Options hud;hud.authored.overall=StepFactor(2);hud.player.parts[H::Rupees].scale=StepFactor(10);ApplyNativeLayout(hud);
    const float shared=H::Scale(H::Rupees);
    for(bool show_rupees:{true,false})for(bool show_tens:{true,false}) {
        m.words[row+0xd4]=show_rupees?15:14;m.words[key_tens+0xd4]=show_tens?15:14;
        const auto before=m.words;
        P::Hook placement;P::ApplyRupeeNumber({});placement.Begin(m,layout);
        const float x=get(key_count+0xec),y=get(key_count+0xfc);
        if(show_tens)assert(std::abs(get(tens_glyph+0xfc)-get(units_glyph+0xfc))<.0001f);
        const float icon_x=get(key+0xec),icon_y=get(key+0xfc),icon_scale=get(key+0xe0);
        placement.End(m);
        P::ApplyRupeeNumber({-.2f,.4f,.85f},-2.f);placement.Begin(m,layout);
        assert(std::abs(get(units_glyph+0xe0)-shared*.85f)<.0001f);
        assert(std::abs(get(units_glyph+0xec)-(x-.2f*shared))<.0001f);
        assert(std::abs(get(units_glyph+0xfc)-(y+.4f*shared))<.0001f);
        if(show_tens) {
            assert(std::abs(get(tens_glyph+0xfc)-get(units_glyph+0xfc))<.0001f);
            assert(std::abs(get(tens_glyph+0xe0)-shared*.85f)<.0001f);
            assert(std::abs(get(units_glyph+0xec)-get(tens_glyph+0xec)-9.f*shared*.85f)<.0001f);
        }
        if(show_rupees)assert(get(glyphs[0]+0xe0)==get(units_glyph+0xe0));
        assert(get(key+0xec)==icon_x&&get(key+0xfc)==icon_y&&get(key+0xe0)==icon_scale);
        placement.End(m);assert(m.words==before);
    }
    ApplyNativeLayout({});P::ApplyRupeeNumber({});
    m.words[row+0xd4]=15;
    R::Apply({false,2,1,.3f,.5f});
    assert(hook.Root(m,layout,content,sp)==content && hook.scratch.End(m)==0);
    R::Apply({});
    m.words[group+0xd4]&=~1u;
    assert(hook.Root(m,layout,content,sp)==content&&hook.scratch.End(m)==0);
    R::Apply({});MM3D::HudAppearance::renderer_active=false;
}
void RupeeBounceChecks() {
    Memory m;
    P::Hook hook;
    const U32 hud=m.Layout("Hud2"),all=m.Widget("all"),group=m.Widget("non_essential_g");
    const U32 row=m.Widget("rupee_g"),digits=m.Widget("num_rupy");
    const U32 keys=m.Widget("key_g"),key=m.Widget("num_key",40,150);
    m.Children(hud+8,{all});m.Children(all,{group});m.Children(group,{row,keys});
    m.Children(row,{digits});m.Children(keys,{key});
    const std::array columns{m.Widget("rank_a",40,180),m.Widget("rank_ten",30,180),
                             m.Widget("rank_hundred",20,180)};
    m.Children(digits,{columns.begin(),columns.end()});
    H::Options options;options.bounce_rupees=true;options.player.parts[H::Rupees].scale=1.5f;
    ApplyNativeLayout(options);
    P::ApplyRupeeNumber({});
    // Attach the actual NumAll layout shape. Check the rendered glyph as well
    // as its column through the normal Hud2 begin/end path.
    std::array<U32,3> glyphs;
    for(unsigned i=0;i<columns.size();++i) {
        const U32 number=m.Layout("NumAll"),face=m.Widget("number00");
        glyphs[i]=m.Widget("num00_pane",40.f-10.f*i,180);
        m.Write(columns[i]+0x20,number);m.Children(number+8,{face});m.Children(face,{glyphs[i]});
    }
    const auto check=[&](int amount,std::int64_t now,std::array<bool,3> raised) {
        m.words[MM3D::DeathPenalties::Wallet]=0xbeef0000u|unsigned(amount);
        const auto original=m.words;
        hook.Begin(m,hud,now);
        for(unsigned i=0;i<columns.size();++i) {
            const float y=std::bit_cast<float>(*m.Read(glyphs[i]+0xfc));
            assert(y<=180 && y>=180-options.rupee_motion.height_px*1.5f);
            assert((y<179.999f)==raised[i]);
            assert(m.Read(columns[i]+0xfc)==m.Read(glyphs[i]+0xfc));
        }
        assert(m.Read(key+0xfc)==std::bit_cast<U32>(150.f));
        const float units_y=std::bit_cast<float>(*m.Read(glyphs[0]+0xfc));
        hook.End(m);assert(m.words==original);
        return 180.f-units_y;
    };
    const auto hop=1000LL*options.rupee_motion.duration_ms;
    check(98,0,{});check(99,10000,{});
    check(99,10000+hop/2,{true,false,false});
    check(100,80000,{true,false,false});
    check(100,10000+hop,{false,true,true});
    check(101,10000+hop+1000,{true,true,true});
    for(int i=2;i<=8;++i)check(100+i,10000+hop+1000*i,{true,true,true});
    check(108,10000+2*hop,{});check(108,10000+2*hop+hop/2,{true,false,false});
    check(108,10000+3*hop,{});
    check(107,450000,{});check(127,470000,{});check(127,490000,{false,true,false});
    options.bounce_rupees=false;ApplyNativeLayout(options);check(128,495000,{});
    options.bounce_rupees=true;ApplyNativeLayout(options);check(132,510000,{});
    options.rupee_motion={300,6.f};ApplyNativeLayout(options);
    check(132,520000,{});check(133,530000,{});
    assert(std::abs(check(133,680000,{true,false,false})-9.f)<.001f);
    check(133,830000,{});
    ApplyNativeLayout({});
}
void RupeeLeadingZeroChecks() {
    Memory m;
    const U32 hud=m.Alloc(0x1f0),tens=m.Widget("rank_ten"),hundreds=m.Widget("rank_hundred");
    m.words[hud+0x30]=tens;m.words[hud+0x34]=hundreds;
    const U32 sentinel=0xa5000040,dirty=1u<<17;
    for(U32 pane:{tens,hundreds})m.words[pane+0x84]=m.words[pane+0x88]=sentinel;
    const auto check=[&](unsigned amount,unsigned wallet,bool pad,const char* expected) {
        m.words[hud+0x1e4]=0xffff0000|amount; // Balance shares a word with another field.
        P::UpdateRupeeColumns(m,hud,wallet,pad);
        std::string display;
        const auto append=[&](U32 pane,unsigned digit) {
            const auto flags=m.words.at(pane+0x84),inherited=m.words.at(pane+0x88);
            assert((flags&~(dirty|1u))==sentinel && (inherited&~dirty)==sentinel);
            assert(bool(flags&1)==bool(inherited&dirty));
            if(flags&1)display+=char('0'+digit);
        };
        append(hundreds,amount/100);append(tens,amount/10%10);
        display+=char('0'+amount%10);
        assert(display==expected && m.words.at(hud+0x1e4)==(0xffff0000|amount));
    };
    check(7,0,false,"7");check(7,0,true,"07");
    for(unsigned tier:{1u,2u,3u})check(7,tier,true,"007");
    check(7,1,false,"7");check(0,0,true,"00");check(0,1,true,"000");
    check(10,0,true,"10");check(99,1,true,"099");check(100,1,true,"100");
    check(200,1,true,"200");check(500,2,true,"500");
    check(42,1,false,"42");check(0,0,false,"0");
}
void MinigameDigitSpacingChecks() {
    Memory m;
    P::Hook hook;
    const U32 hud=m.Layout("Hud"),all=m.Widget("all"),row=m.Widget("minigame_g");
    const U32 icon=m.Widget("float");
    m.Children(hud+8,{all});m.Children(all,{row});
    std::vector<U32> children{icon},columns,glyphs;
    for(const char* name:{"num_a","num_b","num_c","num_d"}) {
        const float x=300.f+11.f*.625f*columns.size();
        const U32 column=m.Widget(name,x,45),number=m.Layout("NumAll"),glyph=m.Widget("num00_pane",x,45);
        m.words[column+0x20]=number;m.Children(number+8,{glyph});
        const U32 geo=m.Alloc(0x80);
        m.words[glyph+0x28]=geo;m.words[geo+4]=6;
        m.words[geo+0x20]=std::bit_cast<U32>(12.f);m.words[geo+0x24]=std::bit_cast<U32>(22.f);
        for(auto pane:{glyph,column,row})m.words[pane+0xe0]=std::bit_cast<U32>(.625f);
        columns.push_back(column);glyphs.push_back(glyph);children.push_back(column);
    }
    m.Children(row,children);
    const auto x=[&](U32 node){return std::bit_cast<float>(m.words.at(node+0xec));};
    for(float size:{.5f,1.f,1.5f})for(unsigned count=1;count<=4;++count) {
        H::Options options;options.player.parts[H::Minigame].scale=size;ApplyNativeLayout(options);
        for(unsigned i=0;i<4;++i)m.words[columns[i]+0xd4]=i<count?15:14;
        const auto before=m.words;
        P::ApplyRupeeNumber({});hook.Begin(m,hud);
        const float units=x(glyphs[count-1]),icon_x=x(icon);
        hook.End(m);
        for(float spacing:{-.7f,0.f,2.f}) {
            P::ApplyRupeeNumber({5.f,3.f,.9f},spacing);hook.Begin(m,hud);
            // Rupees advance 11 glyph units at half size, then add the shared spacing.
            const float pitch=(11.f+spacing/.5f)*.625f*size;
            for(unsigned i=0;i<count;++i)
                assert(std::abs(x(glyphs[i])-(units-(count-1-i)*pitch))<.0001f);
            assert(x(icon)==icon_x);
            hook.End(m);assert(m.words==before);
        }
    }
    const U32 window=m.Layout("MessageWindow"),game=m.Alloc(4);
    m.words[0x6b3724]=window;m.words[window+0x444]=game;
    for(U32 message:{0x10cdu,0x10ceu,0x10d7u,0x10d8u,0x10ebu,0x1109u,0x110au,0x3356u}) {
        m.words[window+0x3f4]=message;
        for(U32 phase:{1u,4u,13u,0u}) {
            m.words[window+0x3dc]=phase;
            const auto before=m.words;
            hook.Begin(m,hud);
            const bool dialog=phase && message>=0x10ce && message<=0x1109;
            assert(m.words.at(row+0xd4)==(dialog?14u:15u));
            assert(m.words.at(all+0xd4)==15u);
            hook.End(m);assert(m.words==before);
        }
    }
    ApplyNativeLayout({});P::ApplyRupeeNumber({});
}
void MenuIsolationChecks() {
    for(const char* name:{"MenuMapDungeon","UpWorldMapHud","UpWorldMapBG","MenuQuestlist",
                         "MenuSchedule","UpSchedule","UpQuestlist","UpEventMap","MessageWindow"}) {
        Memory m;P::Hook hook;const auto layout=m.Layout(name);
        const auto widget=m.Widget("heart_status",18,37),geometry=m.Alloc(0x80);
        m.Children(layout+8,{widget});m.words[widget+0x28]=geometry;m.words[geometry+4]=6;
        m.words[geometry+0x20]=std::bit_cast<U32>(60.f);m.words[geometry+0x24]=std::bit_cast<U32>(20.f);
        const auto original=m.words;
        H::Options options;options.player.overall=StepFactor(4);options.player.magic_width=2;
        options.opacity=.3f;options.player.top=7;options.player.left=23;options.player.right=-17;options.player.parts[H::Hearts].x=31;ApplyNativeLayout(options);
        hook.Begin(m,layout);assert(m.words==original);hook.End(m);assert(m.words==original);
    }
    ApplyNativeLayout({});
}
void CheckHudFade(Memory& m,U32 game,bool hidden) {
    std::array<float,16> steps{};
    steps[11]=.125f;steps[12]=-.125f;
    P::ApplyFadeSteps(m,game,false,steps);
    assert(steps[11]==(hidden?-.125f:.125f) && steps[12]==-.125f);
    for(bool a:{false,true}) {
        std::array<U32,16> regs{},fp{};
        regs[a?1:8]=game;fp[1]=std::bit_cast<U32>(.5f);
        P::ApplyActionOpacity(m,a,regs,fp);
        assert(std::bit_cast<float>(fp[1])==(hidden?0.f:.5f));
    }
}
void WaterValveFadeChecks() {
    Memory m;
    const U32 game=m.Alloc(0x2100),other=m.Alloc(0x150),valve=m.Alloc(0x46c);
    m.words[game+0x148]=0x49;m.words[game+0x20d0]=other;m.words[other+0x134]=valve;
    m.words[valve]=0x0901010c;m.words[valve+0x140]=0x4d49d8;
    const auto expect=[&](bool hiding){CheckHudFade(m,game,hiding);};
    for(U32 action:{0x305650u,0x37f104u,0x305578u,0x305650u,
                    0x2c84e0u,0x33bc74u,0x2a8ca4u}) {
        m.words[valve+0x20c]=action;
        expect(action!=0x305650 && action!=0x2c84e0);
    }
    m.words[valve+0x140]=0;expect(false); // One-way valve removed.
    m.words[valve+0x140]=0x4d49d8;m.words[valve+0x20c]=0x305650;
    m.words[valve+0x224]=8u<<16;expect(true); // Queued follow-up camera.
    m.words[valve+0x224]=0;m.words[0x687c24]=game;
    m.words[0x687c14]=2;m.words[0x687c1c]=valve;expect(true);
    m.words[game+0x148]=0x48;expect(false);
    m.words[game+0x148]=0x49;m.words[0x687c1c]=other;expect(false);
    m.words[0x687c1c]=valve;m.words[0x687c14]=0xffff;expect(false);
}
void HoneyDarlingLiftFadeChecks() {
    Memory m;
    const U32 game=m.Alloc(0x2100),other=m.Alloc(0x308),host=m.Alloc(0x1078);
    m.words[game+0x148]=0x11;m.words[game+0x20f4]=other;m.words[other+0x134]=host;
    m.words[host]=0xff040080;m.words[host+0x140]=0x356c6c;
    const auto expect=[&](bool hiding){CheckHudFade(m,game,hiding);};
    for(U32 lift:{0x425dc0u,0x425c2cu,0x49ca58u}) {
        m.words[host+0x304]=lift;expect(true);
        m.words[host+0x304]=0x243130;expect(false); // First playable frame.
    }
    m.words[host+0x304]=0x425dc0;m.words[host+0x140]=0;expect(false);
    m.words[host+0x140]=0x356c6c;m.words[game+0x148]=0x54;expect(false); // Swordsman's School.
}
void MinigameDialogueFadeChecks() {
    Memory m;
    const U32 game=m.Alloc(4),other=m.Alloc(4),window=m.Layout("MessageWindow",0,0,0x448);
    m.words[0x6b3724]=window;
    const auto expect=[&](U32 message,bool full_fade) {
        m.words[window+0x3f4]=message;
        for(U32 owner:{game,other})for(U32 open:{0u,1u,4u,13u}) {
            m.words[window+0x444]=owner;m.words[window+0x3dc]=open;
            CheckHudFade(m,game,full_fade && open && owner==game);
        }
    };
    expect(0x3f6,true); // "One game is 20 Rupees." Both choices share the textbox.
    expect(0xa2a,true); // Swamp gallery's "One game's 20 Rupees." OK / No thanks.
    for(U32 id=0x3fd;id<=0x408;++id)expect(id,true);
    for(U32 id:{0xa2bu,0xa2cu,0xa32u,0xa33u,0xa34u,0xa35u,0x272du,0x272eu})expect(id,true);
    for(U32 id:{0x3fcu,0x409u,0xa29u,0xa2du,0xa36u,0x2716u,0x2728u,0x2729u,0x272cu,0x272fu})expect(id,false);
}
void MinigameResultFadeChecks() {
    Memory m;
    const U32 game=m.Alloc(0xccbc),player=m.Alloc(0x11db4);
    const U32 window=m.Layout("MessageWindow",0,0,0x448);
    m.words[game+0x20dc]=player;
    m.words[0x6b3724]=window;
    m.words[window+0x444]=game;
    const auto check=[&](U32 timer,U32 flags,U32 message,bool hiding) {
        m.words[MM3D::PhotoCapture::ActiveSave+0x3544]=0x07060000|timer;
        m.words[player+0x11db0]=flags;
        m.words[window+0x3dc]=message?1:0;
        m.words[window+0x3f4]=message;
        CheckHudFade(m,game,hiding);
    };
    check(4,0,0,false); // Playing.
    check(6,0x20,0,true); // Player locked before the host speaks.
    for(U32 message:{0x27eau,0x27ecu,0x27f8u,0x1234u})
        check(7,0x20,message,true);
    check(7,0x20,0,true); // Text closed before the transition.
    check(7,0,0x1234,false); // Control returned, last time still displayed.
    check(1,0x20,0,false); // Next round.
    check(0,0x20,0x1234,false); // Unrelated lock and neighboring timers.
}
void BoatCruiseFadeChecks() {
    Memory m;
    const U32 game=m.Alloc(4),window=m.Layout("MessageWindow");
    m.words[0x6b3724]=window;m.words[window+0x444]=game;
    m.words[0x18901c]=0x68d300;m.words[0x188ca4]=0xe1d110f2;
    for(bool aboard:{false,true})for(U32 shutter=0;shutter<=6;++shutter)
    for(U32 message:{0x9e3u,0x9e4u,0xf8u})for(U32 open:{0u,1u})for(bool hidden:{false,true}) {
        m.words[MM3D::PhotoCapture::ActiveSave+0x2c]=aboard?0x02000000:0;
        m.words[0x68d300]=shutter<<16;
        m.words[window+0x3f4]=message;m.words[window+0x3dc]=open;
        std::array<float,16> steps{};steps[11]=.125f;steps[12]=-.125f;
        P::ApplyFadeSteps(m,game,hidden,steps);
        bool hide=aboard && (hidden || (open && message==0x9e3) || (shutter>=1 && shutter<=5));
        assert(steps[11]==(hide?-.125f:.125f) && steps[12]==-.125f);
    }
}
void TimedGameplayNoticeChecks() {
    Memory m;
    const U32 game=m.Alloc(0xccbc),player=m.Alloc(0x11db4);
    const U32 window=m.Layout("MessageWindow",0,0,0x448);
    m.words[0x6b3724]=window;m.words[window+0x444]=game;m.words[window+0x3dc]=1;
    m.words[game+0x20dc]=m.words[game+0x408+0xa4]=player;
    constexpr U32 data=0x6b3738;
    const U32 base=m.Alloc(128);
    m.words[data+4]=base;m.words[data+8]=base+16;m.words[data+12]=128;m.words[data+16]=20;
    m.words[base]=0x47534d47;m.words[base+4]=1;m.words[base+8]=3;
    // Two alignments and a normal textbox, sorted as the native lookup expects.
    for(unsigned i=0;i<3;++i) {
        const U32 row=base+16+20*i,offset=80+16*i;
        m.words[row]=std::array<U32,3>{0xfa,0x1234,0x1235}[i];
        m.words[row+12]=offset;m.words[row+16]=12;
        m.words[base+offset]=i==0?0x7f210000:0x007f2121;
        m.words[base+offset+4]=i==2?0x290001:0x280029;
        m.words[base+offset+8]=0x7f;
    }
    const auto check=[&](U32 id,bool show,bool fading=false) {
        m.words[window+0x3f4]=id;
        const auto message=P::ActiveHudMessage(m,game);
        assert(message.notice==(show || fading));
        std::array<float,16> steps{};steps[11]=.125f;steps[12]=-.125f;
        P::ApplyFadeSteps(m,game,true,steps);
        assert(steps[11]==(fading?-.125f:.125f) && steps[12]==(show?.125f:-.125f));
        for(bool a:{false,true}) {
            std::array<U32,16> regs{},fp{};regs[a?1:8]=game;regs[a?14:12]=1;
            P::ApplyActionOpacity(m,a,regs,fp);
            assert(std::bit_cast<float>(fp[1])==(show?1.f:0.f));
        }
    };
    check(0xfa,true);check(0x1234,true);check(0x1235,false);check(0x4321,false);
    m.words[game+0x837c]=player;check(0xfa,false);m.words[game+0x837c]=0;
    m.words[player+0x11db0]=0x30000000;check(0xfa,false);m.words[player+0x11db0]=0;
    m.words[game+0x408+0x158]=11;check(0xfa,false);m.words[game+0x408+0x158]=0;
    m.words[0x687c24]=game;m.words[0x687c14]=3;check(0xfa,false);m.words[0x687c14]=0xffff;
    m.words[game+0xa78]=1u<<16;check(0xfa,false);
    m.words[game+0x408+0x198+0x154]=0x1bu<<16;check(0xfa,false,true);
    m.words[game+0xa78]=0;m.words[game+0xc528]=20u<<8;check(0xfa,false,true);
    m.words[game+0xc528]=0;check(0xfa,true);
    m.words[window+0x3dc]=0;check(0xfa,false);m.words[window+0x3dc]=1;
    // A room-to-room shutter can keep the follow camera and never start a scene fade.
    m.words[game+0x408+0x198+0x154]=8u<<16; // Inactive door camera.
    m.words[player+0x914]=2;check(0x52,true); // Open prompt available.
    m.words[player+0xe14]=0x1faf14;check(0x52,true); // Other scripted walk.
    m.words[player+0x92c]=2u<<24;
    for(U32 id:{0x52u,0xfcu,0x11u,0x20d2u,0xfau,0x721u})check(id,false,true);
    m.words[player+0xe14]=0;check(0x52,true); // Stale accepted type alone.
    m.words[game+0xa78]=1u<<16;check(0x52,false,true);
    m.words[window+0x3dc]=0; // The notice expires before the door closes.
    std::array<float,16> steps{};steps[11]=.125f;steps[12]=-.125f;
    P::ApplyFadeSteps(m,game,false,steps);assert(steps[11]==-.125f);
    for(bool a:{true,false}) {
        std::array<U32,16> regs{},fp{};regs[a?1:8]=game;fp[1]=std::bit_cast<U32>(1.f);
        P::ApplyActionOpacity(m,a,regs,fp);assert(fp[1]==0);
    }
    m.words[game+0xa78]=0;m.words[window+0x3dc]=1;check(0xfa,true);
    m.words[base+16+16]=256;check(0xfa,false);
}
void GameplayMessageTransitionChecks() {
    namespace T=MM3D::NativeStartup;
    Memory m;
    P::Hook hook;
    const U32 game=m.Alloc(0xccbc),window=m.Layout("MessageWindow",0,0,0x448);
    const U32 text=m.Widget("text"),plate=m.Widget("plate"),front=m.Widget("front");
    m.Children(window+8,{text,plate,front});
    m.words[0x6b3724]=window;m.words[window+0x444]=game;m.words[window+0x3dc]=4;
    const U32 main=game+0x408,sub=main+0x198;
    m.words[main+0x154]=1u<<16;m.words[sub+0x154]=0x1bu<<16;
    for(U32 message:{0x11u,0xf3u,0x579u,0x52u,0xfcu,0x20d2u,0xf7u,0x721u,0x72cu,0x1b95u,0x5a00u,0x5a04u,0x5a05u}) {
        m.words[window+0x3f4]=message;
        const auto update=[&](bool hide) {
            std::array<float,16> steps{};steps[11]=.125f;steps[12]=-.125f;
            P::ApplyFadeSteps(m,game,true,steps);
            assert(steps[11]==steps[12] && steps[11]==(hide?-.125f:.125f));
            for(bool a:{false,true}) {
                std::array<U32,16> regs{},fp{};regs[a?1:8]=game;
                P::ApplyActionOpacity(m,a,regs,fp);
                assert(std::bit_cast<float>(fp[1])==(hide?0.f:1.f));
            }
        };
        m.words[game+0xa78]=0;update(false); // Stale TRANSFORM camera is inactive.
        m.words[game+0xa78]=1u<<16;update(true);
        m.words[game+0xa78]=0;update(false);
        for(U32 trigger:{20u,0xecu}) {
            m.words[game+0xc528]=trigger<<8;update(true);
            m.words[game+0xc858]=3u<<16;m.words[game+0xc528]=0;update(true);
            m.words[game+0xc858]=0;update(false); // Same popup is still open.
        }
    }
    const U32 hud=m.Layout("Hud2"),hearts=m.Widget("heart_status"),buttons=m.Widget("item_button_g");
    m.Children(hud+8,{hearts,buttons});
    m.words[0x7cff70]=0x7f8100;m.words[0x7d3e38]=0xe58501f0;m.words[0x7f82f4]=buttons;
    m.words[buttons+0x84]=1;
    for(auto [address,word]:T::FadeGuards)m.words[address]=word;
    const U32 quad=m.Alloc(0x248);
    const auto bits=[](float value){return std::bit_cast<U32>(value);};
    m.words[quad+0xc]=bits(400);m.words[quad+0x10]=bits(240);
    m.words[T::FadeManager+8]=1;m.words[T::FadeManager+0x338]=quad;
    for(U32 q=0;q<8;++q)m.words[T::FadeManager+0x14+q*4]=q==2;
    m.words[T::FadeManager+0x578+2*0x600]=quad;
    for(U32 node:{text,plate,front,hearts})m.words[node+0x134]=bits(.75f);
    for(U32 message:{0xf7u,0x52u,0x11u,0x20d2u,0xf8u}) {
        m.words[window+0x3f4]=message;
        for(float cover:{0.f,.5f,1.f,.25f,0.f})for(float group:{1.f,.5f,0.f}) {
            m.words[quad+0x16c]=bits(cover);m.words[buttons+0x80]=bits(group);
            const auto before=m.words;
            hook.Begin(m,window);
            for(U32 node:{text,plate,front})
                assert(m.words[node+0x134]==bits(.75f*(message==0xf8?1.f:std::min(1.f-cover,group))));
            hook.End(m);assert(m.words==before);
            hook.Begin(m,hud);
            assert(m.words[hearts+0x134]==bits(.75f*(message==0xf8?1.f:1.f-cover)));
            hook.End(m);assert(m.words==before);
        }
    }
}
void DialogueHeartFadeChecks() {
    Memory m;P::Hook hook;
    const U32 hud=m.Layout("Hud2"),group=m.Widget("heart_g"),hearts=m.Widget("heart_status");
    const U32 slot=m.Widget("heart00"),heart=m.Layout("Heart"),buttons=m.Widget("item_button_g");
    const U32 meter=m.Widget("magic_gauge_g"),window=m.Layout("MessageWindow",0,0,0x448);
    const U32 outer=m.Widget("non_essential_g"),rupees=m.Widget("rupee_g");
    m.Children(hud+8,{group,buttons,outer});m.Children(outer,{rupees});
    m.Children(group,{hearts});m.Children(hearts,{slot,meter});
    m.words[slot+0x20]=heart;
    const U32 context=m.Alloc(0x170),game=m.Alloc(0xccbc);
    m.words[0x72f5c0]=context;m.words[context+0x16c]=game;m.words[game+0x13c]=0x402;
    m.words[0x6b3724]=window;m.words[window+0x444]=game;
    m.words[0x7cff70]=0x7f8100;m.words[0x7d3e38]=0xe58501f0;m.words[0x7f82f4]=buttons;
    m.words[buttons+0x84]=1;
    const auto bits=[](float x){return std::bit_cast<U32>(x);};
    enum class Mode { Dialogue, Gameplay, Native, Refill };
    const auto check=[&](U32 scene,U32 message,Mode mode,U32 phase=7,float refill=0.f) {
        m.words[game+0x148]=scene;m.words[window+0x3f4]=message;m.words[window+0x3dc]=phase;
        for(float button:{0.f,.25f,1.f})for(float own:{0.f,.5f,1.f})for(float counter:{0.f,.5f,1.f}) {
            m.words[outer+0x80]=bits(counter);m.words[rupees+0x134]=bits(.5f*counter);
            m.words[buttons+0x80]=bits(button);m.words[group+0x80]=bits(own);
            m.words[heart+8+0x134]=bits(.5f*own);
            m.words[meter+0x134]=bits(own);
            const auto before=m.words;
            hook.Begin(m,hud);
            const float common=std::min(button,counter);
            const float limit=mode==Mode::Refill?std::max(counter,refill):
                              mode==Mode::Dialogue?common:mode==Mode::Gameplay?counter:1.f;
            assert(m.words.at(heart+8+0x134)==bits(.5f*std::min(own,limit)));
            assert(m.words.at(meter+0x134)==bits(std::min(own,scene==0x26?limit:common)));
            assert(m.words.at(rupees+0x134)==bits(.5f*common));
            hook.End(m);assert(m.words==before);
        }
    };
    for(U32 timer:{5u,0u}) {
        m.words[MM3D::PhotoCapture::ActiveSave+0x3544]=timer;
        check(0x11,0x2888,Mode::Dialogue); // Honey & Darling, fell off the platform.
    }
    for(U32 phase:{1u,7u,13u}) {
        check(0x2e,0x2794,Mode::Dialogue,phase); // Postman after the prize.
        for(U32 id:{0x2927u,0x2928u,0x2929u})check(0x6d,id,Mode::Dialogue,phase);
    }
    check(0x2e,0x1234,Mode::Dialogue); // No message ID exception needed.
    check(0x26,0x2199,Mode::Gameplay); // No active fairy.
    const U32 fairy=m.Alloc(0x14a0);
    m.words[game+0x210c]=fairy;m.words[fairy]=0x0600d2;m.words[fairy+0x140]=0x4b24b8;
    for(U32 i=0;i<5;++i){
        m.words[fairy+0x1c]=i*0x201;
        m.words[game+0x210c]=fairy;
        for(U32 action:{0x2be700u,0x2a1db8u,0x3326c0u,0x332564u,0x3327f0u,0x26e03cu}){
            m.words[fairy+0x1f8]=action;
            assert(P::ResolveHudFade(m,game,{})==P::HudFade::Hide);
            check(0x26,0,Mode::Dialogue,0);
            check(0x26,0x2199,Mode::Dialogue);
        }
        for(U32 flags:{0u,1u<<i}) { // First reward and repeat healing.
            m.words[game+0x22f4]=flags;
            m.words[fairy+0x1f8]=0x26de84;
            for(U32 timer:{180u,90u,89u,75u,74u,8u,7u,4u,1u,0u}) {
                m.words[fairy+0xda4]=timer;
                const bool beam=timer>0 && timer<90;
                assert(P::ResolveHudFade(m,game,{})==(beam?P::HudFade::Native:P::HudFade::Hide));
                check(0x26,0,beam?Mode::Refill:Mode::Dialogue,0,timer>=8?1.f:timer*.125f);
            }
        }
        // The beam ends, the fairy leaves, then the common HUD fades back in.
        for(U32 action:{0x332564u,0x26e03cu,0x3e30b8u}) {
            m.words[fairy+0x1f8]=action;
            check(0x26,0,action==0x3e30b8?Mode::Gameplay:Mode::Dialogue,0);
        }
        assert(P::ResolveHudFade(m,game,{})==P::HudFade::Native);
        m.words[game+0x210c]=0;
        check(0x26,0,Mode::Gameplay,0);
    }
    // In an unrestored fountain the stray fairy group heals Link while
    // the other HUD groups are hidden. The Great Fairy can still be idle.
    const U32 swarm=m.Alloc(0x204);
    m.words[game+0x210c]=fairy;
    m.words[fairy+0x134]=swarm;
    m.words[swarm]=0x040600ee;
    m.words[swarm+0x140]=0x424b7c;
    m.words[swarm+0x200]=0x3be2c0;
    for(U32 timer:{120u,90u,89u,45u,8u,4u,1u,0u}) {
        m.words[swarm+0x1f8]=0xabcd0000|timer;
        check(0x26,0,timer<90?Mode::Refill:Mode::Gameplay,0,1.f);
        assert(P::ResolveHudFade(m,game,{})==P::HudFade::Native);
    }
    // The group switches to idle when Link is released. The meters stay
    // visible for all eight steps of the other widgets' fade-in.
    m.words[swarm+0x200]=0x58b7f8;
    check(0x26,0,Mode::Gameplay,0); // Idle alone is not a completed heal.
    m.words[swarm+0x1fc]=8u<<16;
    for(int step=0;step<=8;++step) {
        const float opacity=step*.125f;
        m.words[buttons+0x80]=m.words[outer+0x80]=bits(opacity);
        m.words[rupees+0x134]=bits(.5f*opacity);
        m.words[group+0x80]=m.words[meter+0x134]=bits(1.f);
        m.words[heart+8+0x134]=bits(.5f);
        const auto before=m.words;
        hook.Begin(m,hud);
        assert(m.words.at(heart+8+0x134)==bits(.5f));
        assert(m.words.at(meter+0x134)==bits(1.f));
        assert(m.words.at(rupees+0x134)==bits(.5f*opacity));
        hook.End(m);assert(m.words==before);
    }
    check(0x26,0x2199,Mode::Gameplay);
    m.words[game+0xc528]=20u<<8;
    check(0x26,0,Mode::Gameplay,0);
    m.words[game+0xc528]=0;
    m.words[swarm+0x200]=0x3be2c0;
    m.words[swarm+0x1f8]=45;
    check(0x2e,0,Mode::Gameplay,0);
    m.words[swarm+0x200]=0x58b7f8;
    check(0x26,0,Mode::Gameplay,0);
    m.words[swarm+0x200]=0x3be2c0;
    m.words[swarm+0x140]=0;
    check(0x26,0,Mode::Gameplay,0);
    m.words[game+0x210c]=0;
    check(0x11,0x52,Mode::Native); // Gameplay notice.
    check(0x11,0,Mode::Gameplay,0); // A button-only fade must not hide health.
    check(0x2e,0x2794,Mode::Gameplay,0); // Closed, with the previous ID still present.
    m.words[window+0x444]=game+4;check(0x11,0x2888,Mode::Native);
    m.words[window+0x444]=game;
    // Half opacity on top of a partial dialogue fade. The meter is inside
    // heart_status, so traversing both groups must scale it just once.
    H::Options options;options.opacity=.5f;ApplyNativeLayout(options);
    m.words[group+0x80]=m.words[meter+0x134]=bits(1.f);
    m.words[outer+0x80]=m.words[rupees+0x134]=bits(.5f);
    m.words[buttons+0x80]=bits(.25f);m.words[heart+8+0x134]=bits(.5f);
    const auto before=m.words;
    hook.Begin(m,hud);
    assert(m.words.at(heart+8+0x134)==bits(.0625f));
    assert(m.words.at(meter+0x134)==bits(.125f));
    assert(m.words.at(rupees+0x134)==bits(.125f));
    hook.End(m);assert(m.words==before);
    ApplyNativeLayout({});

    m.words[meter+0xd4]=14;m.words[rupees+0xd4]=14;
    check(0x6d,0x2927,Mode::Dialogue); // Neither individual widget needs to be visible.
}
void OpacityChecks() {
    DialogueHeartFadeChecks();
    TimedGameplayNoticeChecks();
    GameplayMessageTransitionChecks();
    {
        Memory m;P::Hook hook;
        const auto hud=m.Layout("Hud2"),group=m.Widget("heart_status"),window=m.Layout("MessageWindow",0,0,0x448);
        m.Children(hud+8,{group});
        const U32 game=m.Alloc(4);
        m.words[window+0x444]=game;m.words[0x6b3724]=window;m.words[group+0xd4]=15;
        const U32 hud_clock=m.Layout("Hud"),clock=m.Widget("game_timer_g"),last=m.Widget("last_timer_g");
        const U32 timer=m.Widget("eventTimer");m.Children(hud_clock+8,{clock,last,timer});
        // Include the bottled fairy, fountain dialogue and inventory description as controls.
        for(U32 message:{0x11u,0xf3u,0x579u,0x52u,0xfcu,0xf6u,0xf7u,0xf8u,0x20d1u,0x20d2u,0x20d4u,0x5eu,0x578u,0x17b1u,
                         0x721u,0x722u,0x723u,0x724u,0x725u,0x72bu,0x72cu,0x72du,0x1b93u,0x1b95u,
                         0x59d8u,0x5a00u,0x5a04u,0x5a05u,0x5a06u})for(U32 phase:{1u,4u,13u,0u}) {
            m.words[window+0x3f4]=message;m.words[window+0x3dc]=phase;
            assert(P::ActiveHudMessage(m,game).id==(phase?message:0));
            assert(!P::ActiveHudMessage(m,game+4).id);
            std::array<float,16> steps{};
            steps[11]=.125f;steps[12]=-.125f;
            const float map_step=P::ApplyFadeSteps(m,game,true,steps);
            const bool show_hud=message==0x11 || message==0xf3 || message==0x579 ||
                              message==0x52 || message==0xfc || message==0x20d2 || message==0xf7 ||
                              (message>=0x721 && message<=0x724) || message==0x72c || message==0x1b95 ||
                              message==0x5a00 || message==0x5a04 || message==0x5a05;
            assert(steps[11]==.125f && steps[12]==(show_hud && phase?.125f:-.125f));
            assert(map_step==(show_hud && phase?-.125f:.125f));
            for(bool button_a:{true,false})for(bool hidden:{true,false}) {
                std::array<U32,16> regs{},fp{};
                regs[button_a?1:8]=game;
                regs[button_a?14:12]=hidden;
                fp[1]=std::bit_cast<U32>(.25f); // Native button target before VMOVNE.
                P::ApplyActionOpacity(m,button_a,regs,fp);
                assert(std::bit_cast<float>(fp[1])==(phase && show_hud?1.f:hidden?0.f:.25f));
                regs[button_a?1:8]=game+4;
                fp[1]=std::bit_cast<U32>(.25f);
                P::ApplyActionOpacity(m,button_a,regs,fp);
                assert(std::bit_cast<float>(fp[1])==(hidden?0.f:.25f));
            }
            const auto original=m.words;
            hook.Begin(m,hud);
            assert(m.words.at(group+0xd4)==15u);
            hook.End(m);assert(m.words==original);
            hook.Begin(m,hud_clock);
            const bool hide_clock=phase && show_hud;
            for(U32 node:{clock,last})assert(bool(m.words.at(node+0xd4)&1)==!hide_clock);
            assert(m.words.at(timer+0xd4)==15u);
            hook.End(m);assert(m.words==original);
        }
    }
    {
        Memory m;P::Hook hook;
        const auto hud=m.Layout("Hud2"),hearts=m.Widget("heart_status"),heart=m.Widget("heart_g");
        const auto meter=m.Widget("magic_gauge_g"),fill=m.Widget("gauge_pane");
        const auto outer=m.Widget("non_essential_g"),rupees=m.Widget("rupee_g"),buttons=m.Widget("item_button_g");
        m.Children(hud+8,{heart,outer,buttons});m.Children(heart,{hearts});
        m.Children(hearts,{meter});m.Children(meter,{fill});m.Children(outer,{rupees});
        const auto ctx=m.Alloc(0x170),game=m.Alloc(0x14c);
        m.words[0x72f5c0]=ctx;m.words[ctx+0x16c]=game;m.words[game+0x13c]=0x402;
        m.words[0x7cff70]=0x7f8100;m.words[0x7d3e38]=0xe58501f0;m.words[0x7f82f4]=buttons;
        m.words[buttons+0x84]=1;m.words[buttons+0x80]=0;
        m.words[outer+0x80]=m.words[rupees+0x134]=std::bit_cast<U32>(1.f);
        for(U32 scene:{0x25u,0x26u})for(float heart_alpha:{0.f,.5f,1.f})for(bool acquired:{false,true}) {
            m.words[game+0x148]=scene;
            m.words[heart+0x80]=m.words[hearts+0x134]=std::bit_cast<U32>(heart_alpha);
            m.words[meter+0xd4]=acquired?15:14;
            m.words[fill+0x134]=std::bit_cast<U32>(acquired?heart_alpha:0.f);
            const auto before=m.words;
            hook.Begin(m,hud);
            assert(m.words.at(hearts+0x134)==before.at(hearts+0x134));
            assert(m.words.at(fill+0x134)==(scene==0x26?before.at(fill+0x134):0u));
            assert(m.words.at(meter+0xd4)==before.at(meter+0xd4) && !m.words.at(rupees+0x134));
            hook.End(m);assert(m.words==before);
        }
    }
    for(float opacity:{0.f,.5f,1.f}) {
        Memory m;P::Hook hook;auto hud=m.Layout("Hud2"),group=m.Widget("heart_status");
        auto heart=m.Widget("heart00"),cover=m.Widget("unrelated_cover");
        m.Children(hud+8,{group,cover});m.Children(group,{heart});
        for(U32 n:{group,heart,cover})m.words[n+0x134]=std::bit_cast<U32>(.6f);
        const auto original=m.words;
        H::Options o;o.opacity=opacity;ApplyNativeLayout(o);hook.Begin(m,hud);
        assert(std::abs(std::bit_cast<float>(m.words[heart+0x134])-.6f*opacity)<.0001f);
        assert(m.words[cover+0x134]==original.at(cover+0x134));
        auto adjusted=m.words;hook.Begin(m,hud);hook.End(m);assert(m.words==adjusted);
        hook.End(m);assert(m.words==original);
        auto menu=m.Layout("MenuItem");auto before=m.words;hook.Begin(m,menu);hook.End(m);assert(m.words==before);
    }
    ApplyNativeLayout({});
}
void MagicHeightChecks() {
    for(float width:{.5f,1.f,3.f})
    for(float installed:{.5f,1.f,2.f})for(float target:{.5f,1.f,1.5f,2.f})
    for(int height_steps:{-10,0,10})for(int steps:{-10,0,10})for(float fill_width:{0.f,23.f,80.f}) {
        Memory m;P::Hook hook;auto hud=m.Layout("Hud2"),group=m.Widget("magic_gauge_g",10,40);
        m.words[group+0x4c]=m.words[group+0xf4]=std::bit_cast<U32>(installed);
        const auto pane=[&](const char* name,float width) {
            auto n=m.Widget(name,10,40),g=m.Alloc(0x80);m.words[n+0x28]=g;m.words[g+4]=6;
            // Real artwork extends above the group's origin. Height changes
            // must preserve that visible top, not the origin at Y=40.
            m.words[g+0x18]=std::bit_cast<U32>(-4.f);
            m.words[g+0x20]=std::bit_cast<U32>(width);m.words[g+0x24]=std::bit_cast<U32>(9.f);
            m.words[n+0xf4]=std::bit_cast<U32>(installed);m.words[n+0x134]=std::bit_cast<U32>(.6f);return n;
        };
        auto frame=pane("gauge_base",80),fill=pane("gauge_pane",fill_width);
        m.Children(hud+8,{group});m.Children(group,{frame,fill});auto before=m.words;
        H::Options o;o.player.overall=StepFactor(steps);o.player.parts[H::Magic].scale=StepFactor(steps);o.player.top=3;o.player.magic_height=StepFactor(height_steps);o.player.magic_width=width;ApplyNativeLayout(o);
        P::ApplyMagicHeight(target);hook.Begin(m,hud);const float scale=H::Scale(H::Magic);
        for(auto n:{frame,fill}) {
            assert(std::abs(std::bit_cast<float>(m.words[n+0xf4])-target*StepFactor(height_steps)*scale)<.0001f);
            assert(std::abs(std::bit_cast<float>(m.words[n+0xe0])-scale*width)<.0001f);
            assert(std::abs(std::bit_cast<float>(m.words[n+0xec])-10.f)<.0001f);
            const float top=std::bit_cast<float>(m.words[n+0xfc])-4*target*StepFactor(height_steps)*scale;
            assert(std::abs(top-(43-4*installed))<.0001f);
            assert(m.words[n+0x134]==before.at(n+0x134));
        }
        assert(m.words[group+0x4c]==before.at(group+0x4c));
        auto adjusted=m.words;hook.Begin(m,hud);hook.End(m);assert(m.words==adjusted);
        hook.End(m);assert(m.words==before);
    }
    P::ApplyMagicHeight(0);ApplyNativeLayout({});
}
void TimerAnchorChecks() {
    Memory m;P::Hook hook;
    const auto quad=[&](const char* name,float x,float y,float w,float h) {
        auto n=m.Widget(name,x,y),g=m.Alloc(0x80);m.words[n+0x28]=g;m.words[g+4]=6;
        m.words[g+0x20]=std::bit_cast<U32>(w);m.words[g+0x24]=std::bit_cast<U32>(h);
        m.words[n+0x134]=std::bit_cast<U32>(.6f);return n;
    };
    auto hud=m.Layout("Hud"),clock=m.Widget("game_timer_g");
    auto decoration=quad("timer_decoration_g",150,210,100,20);
    auto countdown=quad("last_timer_g",170,180,60,15);
    auto counter=m.Widget("last_counter_g");
    auto digit=quad("ten_minutes_pane",12,30,8,16);
    auto colon=quad("colon00_pane",22,30,4,16);
    m.Children(countdown,{counter});m.Children(counter,{digit,colon});
    for(auto pane:{digit,colon}) {
        const auto geo=m.words.at(pane+0x28);
        m.words[geo+0x28]=std::bit_cast<U32>(pane==digit?0.f:80.f/512);
        m.words[geo+0x2c]=std::bit_cast<U32>(72.f/256);
        m.words[geo+0x30]=std::bit_cast<U32>((pane==digit?8.f:4.f)/512);
        m.words[geo+0x34]=std::bit_cast<U32>(16.f/256);
    }
    auto timer=m.Widget("eventTimer"),embedded=m.Layout("EventTimer");
    auto digits=quad("digits",160,10,80,20);
    // Off-center inactive artwork must not pull the visible timer sideways.
    auto alternate=quad("alternate_language",40,10,40,20);
    m.words[alternate+0x134]=0;
    m.Children(clock,{decoration});m.words[timer+0x20]=embedded;m.Children(embedded+8,{digits,alternate});
    m.words[clock+0xdc]=0x12340156;
    m.words[countdown+0xdc]=0x789a01bc;
    m.Children(hud+8,{clock,countdown,timer});const auto original=m.words;
    const auto f=[&](U32 n,U32 off){return std::bit_cast<float>(m.words[n+off]);};
    for(int global:{-10,0,10})for(int local:{-10,0,10})for(bool hidden:{false,true}) {
        H::Options o;o.player.overall=StepFactor(global);o.player.parts[H::Timer].scale=StepFactor(local);o.player.parts[H::Clock].scale=StepFactor(local);
        o.player.top=3;o.player.bottom=7;o.player.left=19;o.player.right=-13;o.player.parts[H::Timer].x=11;o.player.parts[H::Timer].y=5;
        o.player.parts[H::Clock].x=-4;o.player.parts[H::Clock].y=2;ApplyNativeLayout(o);
        m.words[countdown+0x134]=std::bit_cast<U32>(hidden?0.f:.6f);auto before=m.words;
        hook.Begin(m,hud);const float scale=H::Scale(H::Timer);
        assert(m.words.at(clock+0xdc)==0x12340056 && m.words.at(countdown+0xdc)==0x789a01bc);
        for(auto pane:{digit,colon}) {
            const auto geo=m.words.at(pane+0x28);
            assert(f(geo,0x28)==(pane==digit?.5f:80.5f)/512);
            assert(f(geo,0x30)==(pane==digit?7.f:3.f)/512);
            assert(m.words[geo+0x20]==before.at(geo+0x20)&&m.words[geo+0x34]==before.at(geo+0x34));
        }
        // Timer center remains fixed with explicit position and top padding.
        assert(std::abs(f(digits,0xec)+40*scale-211)<.0001f);
        assert(std::abs(f(digits,0xfc)+10*scale-28)<.0001f);
        assert(std::abs(f(digits,0xe0)-scale)<.0001f);
        // Main clock anchor never depends on countdown visibility or size.
        assert(std::abs(f(decoration,0xec)+50*scale-196)<.0001f);
        assert(std::abs(f(decoration,0xfc)+10*scale-215)<.0001f);
        assert(std::abs(f(decoration,0xfc)-(f(countdown,0xfc)+15*scale)-15*scale)<.0001f);
        assert(m.words[countdown+0x134]==before.at(countdown+0x134));
        auto adjusted=m.words;hook.Begin(m,embedded);hook.End(m);assert(m.words==adjusted);
        hook.End(m);assert(m.words==before);
    }
    // The N64 clock replaces only the clock roots. Its position and
    // scale come from the same player/editor settings as the regular clock.
    namespace N=MM3D::N64Clock;
    m.words=original;
    m.words[MM3D::DeathPenalties::Day]=3;
    m.words[MM3D::DeathPenalties::Time]=0x12340800;
    m.words[MM3D::FastTime::ExtraTimeSpeed]=0xffffffffu;
    H::Options preview;
    preview.player.parts[H::Clock]={7,-4,1.25f};
    preview.authored.parts[H::Clock]={-1,1,.8f};
    preview.player.overall=1.5f;preview.player.bottom=2;preview.opacity=.5f;
    H::ApplyResolved(preview,H::Compose(preview.authored,preview.player),1.f);
    const auto initial=m.words;
    N::enabled=true;
    hook.Begin(m,hud);
    auto view=N::Snapshot();
    assert(view.day==3 && view.ticks==0x800 && view.inverted);
    assert(view.x==206 && view.bottom==225 && view.scale==1.5f);
    assert(std::abs(view.opacity-.3f)<.0001f);
    for(auto pane:{clock,countdown})assert(!(m.words.at(pane+0xd4)&1));
    assert(m.words.at(timer+0xd4)&1);
    hook.End(m);assert(m.words==initial);
    MM3D::OnGuestFrame();MM3D::OnGuestFrame();assert(!N::Snapshot().opacity);
    for (auto [day,time] : {std::pair{3,0x3fff}, {3,0x4000}, {0,0x4000}, {4,0x400a}, {1,0x4000}}) {
        MM3D::OnGuestFrame();
        m.words[MM3D::DeathPenalties::Day]=day;
        m.words[MM3D::DeathPenalties::Time]=time;
        hook.Begin(m,hud);
        assert(N::Snapshot().FinalHours() && N::Snapshot().ticks <= 0x4000);
        for(auto pane:{clock,countdown})assert(!(m.words.at(pane+0xd4)&1));
        hook.End(m);
    }
    // Moon crash writes day 4 and 06:00 + 10 ticks before the screen fades.
    // Neither native clock should peek through, even if the counter fades first.
    namespace Fade=MM3D::NativeStartup;
    for(auto [address,word]:Fade::FadeGuards)m.words[address]=word;
    const auto cover=m.Alloc(0x248);
    m.words[cover+0xc]=std::bit_cast<U32>(400.f);
    m.words[cover+0x10]=std::bit_cast<U32>(240.f);
    m.words[Fade::FadeManager+8]=1;m.words[Fade::FadeManager+0x338]=cover;
    for(U32 q=0;q<6;++q)m.words[Fade::FadeManager+0x14+4*q]=q==2;
    m.words[Fade::FadeManager+0x578+2*0x600]=cover;
    m.words[MM3D::DeathPenalties::Day]=4;
    m.words[MM3D::DeathPenalties::Time]=0x1234400a;
    for(float fade:{0.f,.5f,1.f}) {
        m.words[cover+0x16c]=std::bit_cast<U32>(fade);
        const auto before=m.words;
        hook.Begin(m,hud);
        for(auto pane:{clock,countdown})assert(!(m.words.at(pane+0xd4)&1));
        assert(m.words.at(timer+0xd4)&1);
        const auto end=N::Snapshot();
        assert(end.FinalHours() && end.ticks==0x4000 && end.day==3);
        assert(std::abs(end.opacity-.3f*(1-fade))<.0001f);
        hook.End(m);assert(m.words==before);
    }
    m.words[clock+0xd4]=0;m.words[counter+0xd4]=0;
    hook.Begin(m,hud);assert(!(m.words.at(countdown+0xd4)&1));hook.End(m);
    N::enabled=false;
    hook.Begin(m,hud);assert(m.words.at(countdown+0xd4)&1);hook.End(m);
    N::enabled=true;
    m.words=initial;
    m.words[MM3D::DeathPenalties::Time]=0x4000;
    hook.Begin(m,hud);assert(N::Snapshot().day==3 && !N::Snapshot().FinalHours());hook.End(m);
    m.words[MM3D::DeathPenalties::Day]=0;
    hook.Begin(m,hud);assert(m.words.at(clock+0xd4)&1);hook.End(m);
    m.words=initial;
    m.words[clock+0xd4]=m.words[countdown+0xd4]=0;
    hook.Begin(m,hud);assert(!N::Snapshot().opacity);hook.End(m);
    m.words=initial;N::enabled=false;
    hook.Begin(m,hud);assert(m.words.at(clock+0xd4)&1);hook.End(m);
    assert(m.words==initial);
    m.words=original;
    const auto stopwatch=quad("icon_timer_pane",148,7,12,18);
    m.Children(embedded+8,{stopwatch,digits,alternate});
    m.words[alternate+0xfc]=std::bit_cast<U32>(-40.f);
    H::Options options;
    options.authored.parts[H::Timer].y=3.f;
    options.authored.parts[H::Timer].scale=1.2f;
    const float reference=options.Resolved().overall;
    float normal_top=0,normal_digits=0;
    for(float zoom:{1.f,.3541f,.55f,1.5f}) {
        options.authored.overall=zoom;
        H::ApplyResolved(options,options.Resolved(),reference);
        hook.Begin(m,hud);
        if(zoom==1.f){normal_top=f(stopwatch,0xfc);normal_digits=f(digits,0xfc);}
        assert(std::abs(f(stopwatch,0xfc)-normal_top)<.0001f);
        assert(std::abs(f(digits,0xfc)-(normal_top+zoom*(normal_digits-normal_top)))<.0001f);
        hook.End(m);
    }
    m.words=original;ApplyNativeLayout({});hook.Begin(m,hud);hook.End(m);assert(m.words==original);
}
void TatlAnchorChecks() {
    Memory m;P::Hook hook;
    const auto quad=[&](const char* name,float x,float y,float w,float h) {
        auto n=m.Widget(name,x,y),geo=m.Alloc(0x80);m.words[n+0x28]=geo;m.words[geo+4]=6;
        m.words[geo+0x20]=std::bit_cast<U32>(w);m.words[geo+0x24]=std::bit_cast<U32>(h);
        m.words[n+0x134]=std::bit_cast<U32>(.4f);return n;
    };
    auto hud2=m.Layout("Hud2"),hud=m.Layout("Hud");
    auto hearts=quad("heart_status",10,15,100,20),magic=quad("magic_gauge_g",10,40,80,10);
    auto dpad=quad("hud_dpad",15,60,40,40),tatl=quad("chat_alart",65,70,16,16);
    auto unrelated=quad("unrelated",200,180,20,20);
    m.Children(hud2+8,{hearts,magic,dpad});m.Children(hud+8,{tatl,unrelated});
    const auto original=m.words;
    const auto f=[&](U32 n,U32 off){return std::bit_cast<float>(m.words[n+off]);};
    // Tatl can be submitted before Hud2 is first observed; no invented pivot.
    ApplyNativeLayout({});hook.Begin(m,hud);hook.End(m);assert(m.words==original);
    hook.Begin(m,hud2);hook.End(m);assert(m.words==original);
    for(bool tatl_first:{false,true})for(int overall:{-10,0,10})for(int local:{-10,0,10})
    for(int above:{0,6}) {
        H::Options o;o.player.overall=StepFactor(overall);o.player.parts[H::Dpad].scale=StepFactor(local);
        o.player.parts[H::Hearts].scale=StepFactor(above);o.player.parts[H::Magic].scale=StepFactor(above);
        o.player.top=7;o.player.parts[H::Dpad].x=13;o.player.parts[H::Dpad].y=-9;ApplyNativeLayout(o);
        std::array<float,3> pad{},fairy{};
        const auto draw=[&](bool is_tatl) {
            const auto layout=is_tatl?hud:hud2,node=is_tatl?tatl:dpad;
            hook.Begin(m,layout);auto& result=is_tatl?fairy:pad;
            result={f(node,0xec),f(node,0xfc),f(node,0xe0)};
            assert(f(node,0x134)==.4f);
            assert(f(unrelated,0xec)==200&&f(unrelated,0xfc)==180);
            auto adjusted=m.words;hook.Begin(m,layout);hook.End(m);assert(m.words==adjusted);
            hook.End(m);assert(m.words==original);
        };
        draw(tatl_first);draw(!tatl_first);
        const float scale=H::Scale(H::Dpad);
        // Ten native pixels between the pad's right edge and Tatl; same
        // vertical offset and scale, including overall and individual growth.
        assert(std::abs(fairy[0]-(pad[0]+40*scale)-10*scale)<.0001f);
        assert(std::abs(fairy[1]-pad[1]-10*scale)<.0001f);
        assert(std::abs(fairy[2]-scale)<.0001f&&std::abs(pad[2]-scale)<.0001f);
    }
    ApplyNativeLayout({});hook.Begin(m,hud2);hook.End(m);hook.Begin(m,hud);hook.End(m);
    assert(m.words==original);
}
void PlayerHudChecks() {
    Memory m; P::Hook hook;
    const auto hud=m.Layout("Hud2"),all=m.Widget("all");m.Children(hud+8,{all});
    const auto quad=[&](const char* name,float x,float y,float w,float h) {
        auto n=m.Widget(name,x,y),g=m.Alloc(0x80);m.words[n+0x28]=g;m.words[g+4]=6;
        m.words[g+0x20]=std::bit_cast<U32>(w);m.words[g+0x24]=std::bit_cast<U32>(h);
        m.words[n+0x134]=std::bit_cast<U32>(.4f);return n;
    };
    auto hearts=quad("heart_status",10,15,100,20),magic=quad("magic_gauge_g",10,40,80,10),
         rupees=quad("rupee_g",12,200,32,20),keys=quad("key_g",10,180,20,16),dpad=m.Widget("hud_dpad"),
         buttons=quad("item_icon_set",300,10,80,60),other=quad("unrelated",45,80,40,50);
    auto embedded=m.Layout("Dpad"),dpad_quad=quad("pad",15,60,40,40);
    m.words[dpad+0x20]=embedded;m.Children(embedded+8,{dpad_quad});
    m.Children(all,{hearts,magic,rupees,keys,dpad,buttons,other});
    // Hidden artwork is deliberately far outside the actual button circles.
    auto circle=quad("btn_x_g",300,10,80,60),hidden=quad("inactive_art",900,-200,400,300);
    m.Children(buttons,{circle,hidden});
    // Native number columns align, although the key icon extends farther left.
    auto rupee_digit=quad("rank_a",40,200,4,10),key_digit=quad("num_key",40,180,4,10);
    m.Children(rupees,{rupee_digit});m.Children(keys,{key_digit});
    auto baseline=m.words;
    // Resize a positioned HUD, including two separately submitted button
    // layouts. Compare every corner to the normal-size position on screen.
    {
        const U32 primary=m.Layout("Hud"),actions=m.Widget("action_button_g");
        const U32 action=quad("b_action_button",272,11,18,18);
        const U32 clock=quad("game_timer_g",135,213,130,16);
        const U32 timer=quad("eventTimer",185,12,30,8);
        const U32 counter=quad("minigame_g",320,84,32,16);
        const U32 carrots=quad("carrot_status",160,170,80,12);
        m.Children(actions,{action});m.Children(primary+8,{actions,clock,timer,counter});
        m.Children(all,{hearts,magic,rupees,keys,dpad,buttons,other,carrots});
        // The diamond places the visible circle with its item icon. The
        // separate btn_* backing can sit elsewhere in the native layout.
        const auto x_face=quad("icon_x_base",345,8,20,20);
        const auto ii_face=quad("icon_2_base",370,30,20,20);
        const auto x_icon=m.Widget("icon_item_x_g"),ii_icon=m.Widget("icon_item_2_g");
        m.Children(x_icon,{x_face});m.Children(ii_icon,{ii_face});
        m.Children(buttons,{circle,hidden,x_icon,ii_icon});
        H::Options options;
        options.authored.overall=1.112f;
        options.authored.parts[H::Magic].y=1.2f;
        options.authored.parts[H::Buttons].y=1.4f;
        options.authored.parts[H::Carrots]={-3,17.9f,.85f};
        options.player.parts[H::Clock]={11,-7,1.2f};
        options.player.top=-3.2f;
        const float reference=options.Resolved().overall;
        const auto pose=[&](U32 node){
            std::array<float,4> result;
            for(unsigned i=0;i<4;++i)result[i]=std::bit_cast<float>(m.words.at(node+std::array{0xec,0xfc,0xe0,0xf4}[i]));
            return result;
        };
        options.player.left=7;
        options.player.right=3;
        options.player.bottom=-4;
        options.player.button_y[5]=0;
        options.player.button_y[0]=-15;
        H::ApplyResolved(options,options.Resolved(),reference);
        // A/B and the item circles arrive in separate native draw calls.
        hook.Begin(m,primary);hook.End(m);
        using Pose=std::array<float,4>;
        std::map<U32,Pose> normal;
        const std::vector<U32> secondary_nodes{hearts,magic,dpad_quad,circle,x_face,ii_face,rupees,rupee_digit,key_digit,carrots};
        const std::vector<U32> primary_nodes{action,clock,timer,counter};
        for(const auto layout:{hud,primary}) {
            hook.Begin(m,layout);
            for(auto node:(layout==hud?secondary_nodes:primary_nodes))normal[node]=pose(node);
            hook.End(m);
        }
        const auto anchor=[&](U32 node,float x,float y) {
            const auto& base=normal.at(node);
            return std::pair{base[0]+x*base[2],base[1]+y*base[3]};
        };
        const auto heart_corner=anchor(hearts,0,0),rupee_corner=anchor(rupees,0,20);
        const std::pair buttons_corner{anchor(ii_face,20,0).first,anchor(x_face,0,0).second};
        const std::map<U32,std::pair<float,float>> anchors{
            {hearts,heart_corner},{magic,heart_corner},{dpad_quad,heart_corner},
            {circle,buttons_corner},{x_face,buttons_corner},{ii_face,buttons_corner},{action,buttons_corner},{rupees,rupee_corner},
            {rupee_digit,rupee_corner},{key_digit,rupee_corner},{carrots,anchor(clock,65,16)},
            {clock,anchor(clock,65,16)},{timer,anchor(timer,15,0)},{counter,anchor(counter,32,0)}};
        for(float zoom:{.55f,1.5f}) {
            options.player.overall=zoom;
            H::ApplyResolved(options,options.Resolved(),reference);
            for(auto layout:{hud,primary}) {
                const auto original=m.words;hook.Begin(m,layout);
                for(auto node:(layout==hud?secondary_nodes:primary_nodes)) {
                    const auto [x,y]=anchors.at(node);
                    const auto placed=pose(node);
                    const auto& base=normal.at(node);
                    assert(std::abs(placed[0]-(x+(base[0]-x)*zoom))<.0002f);
                    assert(std::abs(placed[1]-(y+(base[1]-y)*zoom))<.0002f);
                    assert(std::abs(placed[2]-base[2]*zoom)<.0001f);
                    assert(std::abs(placed[3]-base[3]*zoom)<.0001f);
                }
                hook.End(m);assert(m.words==original);
            }
        }
        m.words=baseline;hook={};
    }
    ApplyNativeLayout({});hook.Begin(m,hud);assert(m.words==baseline);hook.End(m);assert(m.words==baseline);
    const auto f=[&](U32 n,U32 off){return std::bit_cast<float>(m.words[n+off]);};
    for(int step:{-10,-3,0,2,4,10}) {
        H::Options o;o.player.overall=StepFactor(step);o.player.top=7;o.player.bottom=9;o.player.parts[H::Magic].scale=StepFactor(2);ApplyNativeLayout(o);
        hook.Begin(m,hud);const float scale=StepFactor(step);
        assert(f(hearts,0xec)==10&&f(hearts,0xfc)==22);
        assert(std::abs(f(hearts,0xe0)-scale)<.0001f);
        assert(std::abs(f(magic,0xe0)-scale*1.1f)<.0001f);
        assert(std::abs(f(rupees,0xfc)+20*scale-211)<.0001f&&f(rupees,0xec)==12);
        assert(std::abs(f(key_digit,0xec)-f(rupee_digit,0xec))<.0001f);
        assert(std::abs(f(rupee_digit,0xfc)-f(key_digit,0xfc)-20*scale)<.0001f);
        assert(std::abs(f(buttons,0xec)+80*scale-380)<.0001f&&f(buttons,0xfc)==17);
        assert(std::abs(f(dpad_quad,0xec)-(10+5*scale))<.0001f);
        assert(std::abs(f(dpad_quad,0xfc)-(22+46*scale))<.0001f);
        // The heart-to-magic gap scales with the overall arrangement.
        assert(std::abs(f(magic,0xfc)-(f(hearts,0xfc)+20*scale)-5*scale)<.0001f);
        assert(f(other,0xec)==45&&f(other,0xe0)==1);
        for(auto n:{hearts,magic,rupees,dpad_quad,buttons})assert(f(n,0x134)==.4f);
        auto adjusted=m.words;hook.Begin(m,embedded);assert(m.words==adjusted);hook.End(m);assert(m.words==adjusted);
        hook.End(m);assert(m.words==baseline);
        // Moving the same scale into the editor baseline must preserve every
        // vertex, anchor, gap, count and unrelated widget exactly.
        o.authored.overall=StepFactor(step);o.player.overall=StepFactor(0);ApplyNativeLayout(o);hook.Begin(m,hud);
        assert(m.words==adjusted);hook.End(m);assert(m.words==baseline);
        // Signed padding stays in screen pixels at every scale, moves both
        // counter rows together, and is fully restored after each draw.
        for(int padding:{-100,-17,0,23,100}) {
            o.player.left=padding;o.player.right=padding;o.player.top=padding/3;o.player.bottom=padding/4;ApplyNativeLayout(o);hook.Begin(m,hud);
            for(auto n:{hearts,magic,rupees,keys,rupee_digit,key_digit,dpad_quad}) {
                assert(std::abs(f(n,0xec)-std::bit_cast<float>(adjusted.at(n+0xec))-padding)<.0001f);
                const bool bottom=n==rupees||n==keys||n==rupee_digit||n==key_digit;
                assert(std::abs(f(n,0xfc)-std::bit_cast<float>(adjusted.at(n+0xfc))-(bottom?9-o.player.bottom:o.player.top-7))<.0001f);
                assert(m.words[n+0xe0]==adjusted.at(n+0xe0));
            }
            for(auto n:{buttons,circle,hidden})
                assert(std::abs(f(n,0xec)-std::bit_cast<float>(adjusted.at(n+0xec))+padding)<.0001f);
            assert(f(other,0xec)==45&&f(other,0xfc)==80);
            hook.End(m);assert(m.words==baseline);
        }
    }
    assert(m.words==baseline);
    H::Options positioned;positioned.player.overall=StepFactor(4);positioned.player.top=7;positioned.player.bottom=9;
    ApplyNativeLayout(positioned);hook.Begin(m,hud);auto scaled=m.words;hook.End(m);
    for(unsigned i=0;i<H::Count;++i){positioned.player.parts[i].x=float(i)+403.125f;positioned.player.parts[i].y=-float(i)-242.75f;}
    ApplyNativeLayout(positioned);hook.Begin(m,hud);
    for(auto [node,part]:std::array<std::pair<U32,H::Part>,5>{{
        {hearts,H::Hearts},{magic,H::Magic},{rupees,H::Rupees},{dpad_quad,H::Dpad},{buttons,H::Buttons}}}) {
        assert(std::abs(f(node,0xec)-std::bit_cast<float>(scaled.at(node+0xec))-positioned.player.parts[part].x)<.0001f);
        assert(std::abs(f(node,0xfc)-std::bit_cast<float>(scaled.at(node+0xfc))-positioned.player.parts[part].y)<.0001f);
        assert(m.words[node+0xe0]==scaled.at(node+0xe0));
    }
    hook.End(m);assert(m.words==baseline);
    // Editor baseline persists through user resets and composes with player
    // scale/position/padding for both counters, without touching other widgets.
    for(float editor_scale:{.5f,1.f,2.f})for(int user_scale:{-4,0,5}) {
        P::ApplyRupeeKeys({7,-11,editor_scale});
        H::Options o;o.player.parts[H::Rupees].scale=StepFactor(user_scale);o.player.bottom=3;o.player.parts[H::Rupees].x=4;o.player.parts[H::Rupees].y=2;ApplyNativeLayout(o);
        hook.Begin(m,hud);
        const float scale=editor_scale*StepFactor(user_scale);
        for(auto [n,x,y]:std::array<std::tuple<U32,float,float>,2>{{{rupees,12,200},{keys,10,180}}}) {
            assert(std::abs(f(n,0xe0)-scale)<.0001f&&std::abs(f(n,0xf4)-scale)<.0001f);
            assert(std::abs(f(n,0xec)-(23+(x-12)*scale))<.0001f);
            assert(std::abs(f(n,0xfc)-(208+(y-220)*scale))<.0001f);
            assert(f(n,0x134)==.4f);
        }
        assert(std::abs(f(key_digit,0xec)-f(rupee_digit,0xec))<.0001f);
        assert(std::abs(f(rupee_digit,0xfc)-f(key_digit,0xfc)-20*scale)<.0001f);
        assert(f(hearts,0xe0)==1&&f(buttons,0xe0)==1);
        hook.End(m);assert(m.words==baseline);
        ApplyNativeLayout({});hook.Begin(m,hud);
        assert(f(rupees,0xe0)==editor_scale&&f(keys,0xe0)==editor_scale);
        assert(std::abs(f(rupees,0xec)-19)<.0001f);
        hook.End(m);assert(m.words==baseline);
    }
    P::ApplyRupeeKeys({});ApplyNativeLayout({});hook.Begin(m,hud);assert(m.words==baseline);hook.End(m);
    for(int spacing:{-8,12}) {
        H::Options o;o.player.rupee_key_spacing=spacing;ApplyNativeLayout(o);hook.Begin(m,hud);
        assert(f(keys,0xfc)==180-spacing&&f(key_digit,0xfc)==180-spacing);
        assert(f(rupees,0xfc)==200&&f(rupee_digit,0xfc)==200);
        hook.End(m);assert(m.words==baseline);
    }
    H::Options independent;independent.player.parts[H::Hearts].scale=StepFactor(10);ApplyNativeLayout(independent);
    hook.Begin(m,hud);
    assert(std::abs(f(magic,0xfc)-(f(hearts,0xfc)+30)-5)<.0001f);
    assert(std::abs(f(dpad_quad,0xfc)-70)<.0001f);
    hook.End(m);assert(m.words==baseline);
    // Clock stays centered; the minigame counter keeps its upper-right anchor.
    auto primary=m.Layout("Hud"),clock=quad("game_timer_g",170,200,60,20),counter=quad("minigame_g",340,90,40,20);
    m.Children(primary+8,{clock,counter});auto primary_before=m.words;
    H::Options settings;settings.player.overall=StepFactor(-10);settings.player.top=6;settings.player.bottom=8;ApplyNativeLayout(settings);
    hook.Begin(m,primary);
    assert(f(clock,0xec)+30*.5f==200&&f(clock,0xfc)+10*.5f==202);
    assert(f(counter,0xec)+40*.5f==380&&f(counter,0xfc)==96);
    hook.End(m);assert(m.words==primary_before);
    // A broken tree must not partially apply a player transformation.
    m.words[dpad+0x20]=0xdeadbeec;auto broken=m.words;hook.Begin(m,hud);assert(m.words==broken);hook.End(m);assert(m.words==broken);
    P::Bounds b;b.Add(40,50);b.Add(100,90);
    for(auto anchor:{P::Anchor::TopLeft,P::Anchor::TopRight,P::Anchor::BottomLeft,P::Anchor::Center}) {
        float x=anchor==P::Anchor::TopRight?100:anchor==P::Anchor::Center?70:40;
        float y=anchor==P::Anchor::BottomLeft?90:anchor==P::Anchor::Center?70:50;
        auto a=P::Mapping(b,anchor,.5f,-8);
        assert(x*a.xx+a.tx==x&&y*a.yy+a.ty==y-8);
    }
    ApplyNativeLayout({});
}
void IndividualButtonChecks() {
    constexpr const char* names[]{"icon_item_x_g","icon_item_y_g","icon_item_1_g","icon_item_2_g","a_action_button","b_action_button"};
    constexpr const char* bases[]{"btn_x_g","btn_y_g","btn_corner01_g","btn_corner03_g"};
    for(const char* layout:{"Hud2","HudItemIconSet","Hud"}) {
        Memory m;P::Hook hook;auto hud=m.Layout(layout),group=m.Widget(layout==std::string("Hud")?"action_button_g":"item_icon_set");
        m.Children(hud+8,{group});std::vector<U32> children;std::array<std::vector<U32>,6> members;
        const auto pane=[&](const char* name){auto n=m.Widget(name,300,20),g=m.Alloc(0x80);m.words[n+0x28]=g;m.words[g+4]=6;
            m.words[g+0x20]=std::bit_cast<U32>(16.f);m.words[g+0x24]=std::bit_cast<U32>(16.f);return n;};
        for(unsigned i=0;i<6;++i)if((std::string(layout)=="Hud")== (i>=4)) {
            auto icon=pane(names[i]),label=pane("label");m.Children(icon,{label});children.push_back(icon);members[i]={icon,label};
            if(i<4){auto base=pane(bases[i]);children.push_back(base);members[i].push_back(base);}
        }
        auto other=pane("unrelated");children.push_back(other);m.Children(group,children);auto original=m.words;
        for(bool clicks:{false,true,false})for(int scale:{-5,0,5})for(unsigned selected=0;selected<6;++selected) {
            MM3D::StickControls::Configure(clicks);
            H::Options o;o.player.overall=StepFactor(scale);o.player.parts[H::Buttons].x=7;o.player.parts[H::Buttons].y=-3;ApplyNativeLayout(o);
            hook.Begin(m,hud);auto scaled=m.words;hook.End(m);assert(m.words==original);
            o.player.button_x[selected]=19.125f;o.player.button_y[selected]=-11.375f;ApplyNativeLayout(o);hook.Begin(m,hud);
            for(unsigned i=0;i<6;++i)for(auto n:members[i]) {
                auto f=[&](U32 off){return std::bit_cast<float>(m.words[n+off])-std::bit_cast<float>(scaled.at(n+off));};
                assert(std::abs(f(0xec)-(MM3D::StickControls::ItemLayoutIndex(i,2)==selected?19.125f:0))<.0001f);
                assert(std::abs(f(0xfc)-(MM3D::StickControls::ItemLayoutIndex(i,2)==selected?-11.375f:0))<.0001f);
                assert(m.words[n+0xe0]==scaled.at(n+0xe0));
            }
            assert(m.words[other+0xec]==scaled.at(other+0xec));auto adjusted=m.words;
            hook.Begin(m,hud);assert(m.words==adjusted);hook.End(m);assert(m.words==adjusted);
            hook.End(m);assert(m.words==original);
        }
    }
    ApplyNativeLayout({});
}
void HideMinimapChecks() {
    namespace N=MM3D::NativeMinimap;
    for(bool pause_capture:{false,true}) {
    Memory m;N::Hook hook;
    for(unsigned q=0;q<8;++q){m.words[N::Count(q)]=0;m.words[N::Pointer(q,0)]=0;m.words[N::Priority(q,0)]=0;}
    auto map=m.Alloc(0x400),radar=m.Alloc(0x400),other=m.Alloc(0x400),top=m.Alloc(0x400);
    m.words[0x6890ec]=map;m.words[0x6890f0]=0;m.words[0x727970+0x828]=radar;
    m.words[N::Count(4)]=1;m.words[N::Pointer(4,0)]=top;m.words[N::Priority(4,0)]=5;
    m.words[N::Count(6)]=1;m.words[N::Pointer(6,0)]=other;m.words[N::Priority(6,0)]=7;
    H::Options o;o.hide_minimap=!pause_capture;ApplyNativeLayout(o);hook.Begin(m,0,true,0,pause_capture);
    m.words[N::Count(6)]=3;
    m.words[N::Pointer(6,0)]=map;m.words[N::Priority(6,0)]=1;
    m.words[N::Pointer(6,1)]=other;m.words[N::Priority(6,1)]=7;
    m.words[N::Pointer(6,2)]=radar;m.words[N::Priority(6,2)]=9;
    for(U32 object:{map,radar}){m.words[object+0x2c4]=64;m.words[object+0x2c8]=12;}
    auto before=m.words;hook.End(m,0,true,.36f,.85f,400);
    assert(H::hide_minimap==!pause_capture); // transient suppression never changes preferences
    assert(m.words[map+0x2c8]==0&&m.words[radar+0x2c8]==0);
    assert(m.words[N::Count(6)]==1&&m.words[N::Pointer(6,0)]==other&&m.words[N::Priority(6,0)]==7);
    assert(m.words[N::Count(4)]==1&&m.words[N::Pointer(4,0)]==top);
    for(auto [address,value]:before)if(address!=N::Count(6)&&address!=N::Pointer(6,0)&&address!=N::Priority(6,0)&&address!=map+0x2c8&&address!=radar+0x2c8)assert(m.words[address]==value);
    // Hidden gameplay frames must not accumulate overview geometry. Opening
    // the pause map next appends at index zero, with its own marker scale.
    for(unsigned frame=0;frame<3;++frame) {
        hook.Begin(m,0,true,0,pause_capture);
        m.words[N::Count(6)]=3;
        m.words[N::Pointer(6,1)]=map;m.words[N::Priority(6,1)]=1;
        m.words[N::Pointer(6,2)]=radar;m.words[N::Priority(6,2)]=9;
        m.words[map+0x2c8]+=4;m.words[radar+0x2c8]+=8;
        hook.End(m,0,true,.36f,.85f,400);
        assert(m.words[map+0x2c8]==0&&m.words[radar+0x2c8]==0);
    }
    m.words[radar+0x2c8]+=3;assert(m.words[radar+0x2c8]==3);
    // Invalid second object must not partially discard the first object.
    m.words=before;m.words[radar+0x2c8]=65;const auto invalid=m.words;
    hook.armed=true;hook.End(m,0,true,.36f,.85f,400);assert(m.words==invalid);
    hook.Begin(m,0,true);assert(!hook.suppress_draw); // normal gameplay resumes immediately
    ApplyNativeLayout({});assert(!H::hide_minimap);
    }
}
void PlayerMinimapChecks() {
    namespace N=MM3D::NativeMinimap;
    for(float inset:{0.f,65.f})for(int steps:{-10,0,10})for(int local:{-10,0,10})
    for(float angle:{0.f,.785398163f,1.570796327f})for(float origin:{0.f,-.5f})for(float opacity:{0.f,.5f,1.f})for(float map_opacity:{0.f,.1f,.85f}) {
        Memory m;N::Hook hook;H::Options o;o.opacity=opacity;o.player.overall=StepFactor(steps);o.player.parts[H::Minimap].scale=StepFactor(local);
        o.player.bottom=steps;o.player.right=steps*10;o.player.left=23;o.player.parts[H::Minimap].x=7;o.player.parts[H::Minimap].y=-3;
        H::ApplyResolved(o,H::Compose(o.authored,o.player));
        for(unsigned q=0;q<8;++q){m.words[N::Count(q)]=0;for(unsigned i=0;i<2;++i){m.words[N::Pointer(q,i)]=0;m.words[N::Priority(q,i)]=0;}}
        auto map=m.Alloc(0x3a8),pos=m.Alloc(12),size=m.Alloc(12),rotation=m.Alloc(48);
        auto marker=m.Alloc(0x3a8),marker_pos=m.Alloc(12),marker_size=m.Alloc(12);
        const auto set=[&](U32 at,float v){m.words[at]=std::bit_cast<U32>(v);};
        m.words[0x6890ec]=map;m.words[0x6890f0]=0;m.words[0x727970+0x828]=marker;
        for(auto [object,p,z]:std::array<std::tuple<U32,U32,U32>,2>{{{map,pos,size},{marker,marker_pos,marker_size}}}) {
            m.words[object+0x2c8]=1;m.words[object+0x2c4]=1;m.words[object+0x2b8]=p;m.words[object+0x2c0]=z;
            const auto color=m.Alloc(64);m.words[object+0x398]=color;
            for(unsigned v=0;v<4;++v)set(color+v*16+12,.6f);
            set(p,280-inset);set(p+4,210-inset);set(z,40);set(z+4,30);set(z+8,1);
        }
        m.words[map+0x2bc]=rotation;
        const float c=std::cos(angle),sn=std::sin(angle);
        set(rotation,c);set(rotation+4,-sn);set(rotation+16,sn);set(rotation+20,c);set(rotation+40,1);
        float right=-1e9f,bottom=-1e9f;
        for(unsigned i=0;i<4;++i) {
            const float x=origin+float(i&1),y=origin+float(i>>1);
            set(map+0x2cc+i*12,x);set(map+0x2cc+i*12+4,y);
            right=std::max(right,280-inset+c*x*40-sn*y*30);
            bottom=std::max(bottom,210-inset+sn*x*40+c*y*30);
        }
        // A moving marker beyond the map must not change the map's pivot.
        set(marker_pos,500);set(marker_pos+4,350);
        const auto screen=m.Alloc(0x44),background=m.Alloc(0x16c);
        m.words[screen+0x40]=background;
        hook.Begin(m,screen,true);m.words[N::Count(6)]=2;m.words[N::Pointer(6,0)]=map;m.words[N::Pointer(6,1)]=marker;
        auto before=m.words;hook.End(m,screen,true,.36f,map_opacity,400);
        auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
        for(U32 object:{map,marker})for(unsigned v=0;v<4;++v)
            assert(std::abs(f(m.words[object+0x398]+v*16+12)-.6f*map_opacity*opacity)<.0001f);
        assert(N::moved_quads==2&&m.words[N::Count(6)]==0&&m.words[N::Count(4)]==2);
        float actual_right=-1e9f,actual_bottom=-1e9f;
        for(unsigned i=0;i<4;++i) {
            const float x=origin+float(i&1),y=origin+float(i>>1);
            actual_right=std::max(actual_right,f(pos)+c*x*f(size)-sn*y*f(size+4));
            actual_bottom=std::max(actual_bottom,f(pos+4)+sn*x*f(size)+c*y*f(size+4));
        }
        const float anchor_right=399+(right-320)*.36f-o.player.right;
        assert(std::abs(actual_right-anchor_right)<.0001f);
        const float anchor_bottom=229-o.player.bottom+(bottom-240)*.36f;
        assert(std::abs(actual_bottom-anchor_bottom)<.0001f);
        const float factor=H::Scale(H::Minimap);
        assert(bool(hook.placement)==(opacity*map_opacity>0));
        if (hook.placement) {
            const auto& paper=*hook.placement;
            assert(paper.background==background);
            // The paper's viewport corner stays at the same HUD coordinates for
            // every room footprint, map rotation, local scale and overall zoom.
            assert(std::abs(paper.x+240.f*paper.scale-(399-o.player.right+(240-320)*.36f))<.0001f);
            assert(std::abs(paper.y+200.f*paper.scale-(229-o.player.bottom+(200-240)*.36f))<.0001f);
        }
        assert(std::abs(f(size)-40*.36f*factor)<.0001f);
        assert(std::abs(f(marker_pos)-f(pos)-(500-(280-inset))*.36f*factor)<.0001f);
        if(inset==0 && steps==0 && local==0 && angle==0 && origin==0 && opacity==.5f && map_opacity==.85f) {
            // Reverse a partial fade, hold through a full popup, then dismiss it.
            const U32 game=screen;
            float expected=1.f;
            for(int ticks:{-3,2,-9,9})for(int i=0;i<std::abs(ticks);++i) {
                const float step=ticks<0?-.125f:.125f;
                hook.UpdateNoticeFade(game,step);
                expected=std::clamp(expected+step,0.f,1.f);
                for(unsigned draw=0;draw<2;++draw) {
                    m.words=before;m.words[N::Count(6)]=0;
                    hook.Begin(m,screen,true,game);
                    m.words[N::Count(6)]=2;hook.End(m,screen,true,.36f,map_opacity,400);
                    assert(m.words[N::Count(4)]==(expected>0?2u:0u));
                    assert(bool(hook.placement)==(expected>0));
                    if(expected==0)continue;
                    const float alpha=expected*map_opacity*opacity;
                    assert(std::abs(hook.placement->opacity-alpha)<.0001f);
                    for(U32 object:{map,marker})for(unsigned v=0;v<4;++v)
                        assert(std::abs(f(m.words[object+0x398]+v*16+12)-.6f*alpha)<.0001f);
                }
            }
        }
        // Invalid rotation data must leave all geometry and queues untouched.
        m.words=before;hook.armed=true;set(rotation,std::numeric_limits<float>::quiet_NaN());
        const auto invalid=m.words;hook.End(m,screen,true,.36f,.85f,400);assert(m.words==invalid);
    }
    ApplyNativeLayout({});
}
void PlayerMagicShadowChecks() {
    namespace B=MM3D::MagicBorder;Memory m;B::Hook h;
    B::Options options;options.thickness=2;options.color={1,.5f,.25f};B::Apply(options);
    auto hud=m.Layout("Hud2"),all=m.Widget("all"),group=m.Widget("magic_gauge_g",10,20);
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
    auto fill=m.Widget("gauge_pane");auto children=panes;children.push_back(fill);m.Children(group,children);
    for(auto node:{hud+8,all,group})m.words[node+0x134]=std::bit_cast<U32>(1.f);
    for(auto [at,value]:std::array<std::pair<U32,U32>,4>{{{0x6561ac,0x0e3f0eef},{0x6561b0,0x804f00c8},{0x6561b4,0},{0x6561b8,0x10000}}})m.words[at]=value;
    m.words[group+0x4c]=m.words[group+0xf4]=std::bit_cast<U32>(2.f);
    auto sp=(m.Alloc(0x6000)+0x6000)&~7u;auto before=m.words;
    P::Hook player;
    MM3D::HudAppearance::renderer_active=true;
    for(float width:{.5f,1.f,3.f})for(float height:{.5f,1.f,2.f})for(int step:{-10,0,10}) {
        P::ApplyMagicHeight(height);
        H::Options o;o.player.overall=StepFactor(step);o.player.top=step?7:0;o.player.magic_width=width;
        H::ApplyResolved(o,H::Compose(o.authored,o.player));player.Begin(m,hud);
        const auto root=h.Root(m,hud,sp);assert(root!=hud+8);
        const auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
        for(auto pane:panes)assert(f(pane+0x134)==0);
        const U32 track=root+0x400,ring=root+0x200,shadow=root+0x600;
        const float zoom=StepFactor(step);
        assert(std::abs(f(track+0xec)-(10.f-.5f*zoom))<.0001f);
        assert(std::abs(f(track+0x160)-(80.f*width+1)*zoom)<.0001f);
        assert(std::abs(f(track+0x164)-(5.f*height+1)*zoom)<.0001f);
        assert(std::abs(f(ring+0xec)-f(track+0xec)+options.thickness*zoom)<.0001f);
        assert(std::abs(f(ring+0x164)-f(track+0x164)-2*options.thickness*zoom)<.0001f);
        assert(std::abs(f(shadow+0xfc)-f(ring+0xfc)-(options.shadow_y-options.shadow_softness)*zoom)<.0001f);
        h.End(m);player.End(m);assert(m.words==before);
    }
    MM3D::HudAppearance::renderer_active=false;
    P::ApplyMagicHeight(0);ApplyNativeLayout({});
}
void HeartSpacingChecks() {
    {
        namespace A=MM3D::HudAppearance;
        const auto saved=A::Snapshot();
        auto style=saved;
        for(auto& layer:style.layers) {
            layer.enabled=true;layer.x=-1;layer.y=2;layer.width=3;layer.height=4;layer.opacity=.7f;
        }
        A::Apply(style);
        for(float zoom:{.25f,.5f,1.f,2.f}) {
            H::Options options;options.player.overall=zoom;H::Apply(options);
            const auto drawn=A::DrawStyle();
            for(const auto& layer:drawn.layers)
                assert(layer.x==-zoom && layer.y==2*zoom && layer.width==3*zoom &&
                       layer.height==4*zoom && layer.opacity==.7f);
            assert((A::Padding(drawn)==std::array{4*zoom,6*zoom}));
        }
        assert(A::Snapshot()==style);
        A::Apply(saved);ApplyNativeLayout({});
    }
    Memory m;P::Hook hook;
    auto hud=m.Layout("Hud2"),group=m.Widget("heart_status");m.Children(hud+8,{group});
    std::vector<U32> hearts,quads;
    for(unsigned i=0;i<20;++i) {
        char name[]="heart00";name[5]='0'+i/10;name[6]='0'+i%10;
        const float x=10+15*(i%10),y=15+13*(i/10);
        auto node=m.Widget(name,x,y),embedded=m.Layout("Heart",x,y),quad=m.Widget("heart_pane",x,y),geo=m.Alloc(0x80);
        m.words[node+0x20]=embedded;m.Children(embedded+8,{quad});m.words[quad+0x28]=geo;
        m.words[geo+4]=6;m.words[geo+0x20]=std::bit_cast<U32>(12.f);m.words[geo+0x24]=std::bit_cast<U32>(12.f);
        m.words[quad+0x134]=std::bit_cast<U32>(.6f);hearts.push_back(node);quads.push_back(quad);
    }
    m.Children(group,hearts);const auto original=m.words;
    for(int size:{0,4})for(int spacing:{-40,-10,-1,0,1,10,40}) {
        H::Options options;options.player.overall=StepFactor(size);options.player.parts[H::Hearts].scale=StepFactor(size);
        options.player.heart_spacing=1.f+.005f*spacing;ApplyNativeLayout(options);hook.Begin(m,hud);
        const float scale=H::Scale(H::Hearts);
        for(unsigned i=0;i<20;++i) {
            const auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
            const float x=10+15*(i%10)*scale*(1+.005f*spacing);
            assert(std::abs(f(hearts[i]+0xec)-x)<.0001f&&std::abs(f(quads[i]+0xec)-x)<.0001f);
            assert(std::abs(f(quads[i]+0xfc)-(15+13*(i/10)*scale))<.0001f);
            assert(std::abs(f(quads[i]+0xe0)-scale)<.0001f&&f(quads[i]+0x134)==.6f);
        }
        hook.End(m);assert(m.words==original);
    }
    H::Options scaled;
    scaled.authored.overall=1.1f;
    scaled.player.parts[H::Hearts]={3.f,-2.f,1.45f};
    scaled.player.left=5.f;scaled.player.top=4.f;
    for(float zoom:{.55f,1.f,1.5f})for(unsigned owned:{3u,10u,11u,19u,20u})for(float pulse:{1.f,1.4f}) {
        scaled.player.overall=zoom;
        H::ApplyResolved(scaled,H::Compose(scaled.authored,scaled.player),scaled.authored.overall);
        m.words=original;
        for(unsigned i=0;i<quads.size();++i) {
            const U32 face=quads[i],geo=m.words.at(face+0x28);
            m.words.at(geo+0x14)=m.words.at(geo+0x18)=std::bit_cast<U32>(-6.f);
            if(i>=owned)m.words.at(face+0xec)=m.words.at(face+0xfc)=0;
        }
        m.words.at(quads.front()+0xe0)=m.words.at(quads.front()+0xf4)=std::bit_cast<U32>(pulse);
        const auto before=m.words;
        hook.Begin(m,hud);
        const auto value=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
        // The resting corner is the center minus half the unanimated face.
        const float half=6*H::Scale(H::Hearts);
        assert(std::abs(value(quads.front()+0xec)-half-(4+3+5))<.0001f);
        assert(std::abs(value(quads.front()+0xfc)-half-(9-2+4))<.0001f);
        for(auto axis:{0xe0,0xf4})
            assert(std::abs(value(quads.front()+axis)-pulse*H::Scale(H::Hearts))<.0001f);
        hook.End(m);assert(m.words==before);
    }
    m.words=original;
    ApplyNativeLayout({});hook.Begin(m,hud);assert(m.words==original);hook.End(m);
    const U32 list=m.words.at(group+0x14),beat_name=m.String("heart_beat");
    std::array<U32,20> tracks{};
    for(unsigned i=0;i<hearts.size();++i) {
        tracks[i]=m.Alloc(0x18);
        m.words.at(m.words.at(hearts[i]+0x20)+0x188)=tracks[i];
        m.words.at(tracks[i]+4)=beat_name;
    }
    for(unsigned pulse:{0u,2u,10u,19u}) {
        m.words.at(tracks[pulse]+8)=0x10101;
        const auto before=m.words;
        hook.Begin(m,hud);
        assert(m.words.at(list)==hearts[pulse]);
        for(unsigned i=1;i<hearts.size();++i)
            assert(m.words.at(list+i*4)==hearts[i<=pulse?i-1:i]);
        hook.End(m);assert(m.words==before);
        m.words.at(tracks[pulse]+8)=0x100;
    }
    const U32 meter=m.Widget("magic_gauge_g");
    auto children=hearts;children.push_back(meter);m.Children(group,children);
    const U32 context=m.Alloc(0x170),game=m.Alloc(0x20e0),player=m.Alloc(0xe18);
    m.words[0x72f5c0]=context;m.words[context+0x16c]=game;
    m.words[game+0x13c]=0x402;m.words[game+0x20dc]=player;
    m.words[hearts.back()+0xd4]=14;
    const auto check_hearts=[&](bool hidden) {
        const auto before=m.words;
        hook.Begin(m,hud);
        for(U32 slot:hearts)
            assert(m.words.at(slot+0xd4)==(hidden?14:before.at(slot+0xd4)));
        assert(m.words.at(meter+0xd4)==15 && m.words.at(group+0xd4)==15);
        hook.End(m);assert(m.words==before);
    };
    m.words[player+0xe14]=0x1e6d6c;check_hearts(true);
    m.words[player+0xe14]=0;check_hearts(false);

    // Rosa Sisters in West Clock Town, including the silent lead-in and bow.
    m.words[game+0x148]=0x6d;m.words[0x687c24]=game;
    for(U32 shot:{10u,11u,12u,13u,0xffffu}) {
        m.words[0x687c14]=shot;
        check_hearts(shot==11 || shot==12);
    }
    m.words[0x687c14]=12;m.words[0x687c24]=game+4;check_hearts(false);
    m.words[0x687c24]=game;m.words[game+0x148]=0x6c;check_hearts(false);
    m.words[game+0x148]=0x6d;m.words[0x687c14]=0xffff;
    const U32 window=m.Layout("MessageWindow",0,0,0x448);
    m.words[0x6b3724]=window;m.words[window+0x444]=game;m.words[window+0x3dc]=7;
    // Keep the fountain's native heart visibility through the notice and its closing fade.
    namespace N=MM3D::NotebookPopups;
    constexpr U32 wisdom=0x2199;
    m.words[window+0x3f4]=wisdom;
    N::enabled=true;
    N::displayed={window,game,wisdom};
    N::q={game,window,wisdom};
    for(U32 phase:{7u,13u,16u}) {
        if(phase==13)N::q={};
        m.words[window+0x3dc]=phase;
        m.words[game+0x148]=0x26;check_hearts(false);
        m.words[game+0x148]=0x2e;check_hearts(true);
    }
    N::enabled=false;
    N::displayed={};
    check_hearts(false);
}
void MagicCostPlacementChecks() {
    Memory m;P::Hook hook;
    const auto hud=m.Layout("Hud2"),hearts=m.Widget("heart_status"),meter=m.Widget("magic_gauge_g");
    const auto quad=[&](const char* name,float x,float y,float w,float h) {
        const auto node=m.Widget(name,x,y),geo=m.Alloc(0x80);
        m.words[node+0x28]=geo;m.words[geo+4]=6;
        m.words[geo+0x20]=std::bit_cast<U32>(w);m.words[geo+0x24]=std::bit_cast<U32>(h);
        return node;
    };
    const auto first=quad("heart00",6,9,6,6),second=quad("heart10",6,15.5f,6,6);
    const auto frame=quad("gauge_base",5,24,80,9),pad=quad("hud_dpad",8,55,20,20);
    const auto cost=quad("gauge_yellow_pane",0,0,1,8);
    const auto eleventh=m.Layout("Heart");m.words[second+0x20]=eleventh;
    const U32 cost_name=m.words[cost+0x10],reference_name=m.String("resting_reference");
    m.Children(hud+8,{hearts,pad});m.Children(hearts,{first,second,meter});m.Children(meter,{frame,cost});
    const auto set=[&](U32 at,float value){m.words[at]=std::bit_cast<U32>(value);};
    const auto get=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
    set(meter+0x4c,2);
    for(float width:{.8f,1.f,1.2f})for(float height:{1.f,2.f}) {
        H::Options settings;settings.authored=H::Baseline();settings.player.magic_width=width;
        settings.player.parts[H::Hearts].y=3;ApplyNativeLayout(settings);P::ApplyMagicHeight(height);
        const auto placement=[&]{
            return std::array{get(first+0xfc),get(second+0xfc),get(first+0xec),get(frame+0xfc),get(pad+0xfc)};
        };
        // Measure the original idle geometry through the ordinary bounds path.
        m.words[cost+0x10]=reference_name;set(cost+0xec,0);set(cost+0xfc,0);
        set(cost+0xe0,1);set(cost+0xf4,1);
        hook.Begin(m,hud);const auto idle=placement();hook.End(m);
        m.words[cost+0x10]=cost_name;
        for(float amount:{1.f,8.f,23.f})for(bool visible:{true,false}) {
            // The game retains the final matrix when hiding the yellow strip.
            set(cost+0xec,85-amount);set(cost+0xfc,24);set(cost+0xe0,amount);
            m.words[cost+0xd4]=visible?15:14;
            const auto before=m.words;hook.Begin(m,hud);
            assert(placement()==idle);
            assert(std::abs(get(cost+0xe0)-amount*H::magic_width.load()*H::Scale(H::Magic))<.0001f);
            assert(m.words[cost+0xd4]==before.at(cost+0xd4));
            hook.End(m);assert(m.words==before);
        }
        hook.Begin(m,hud);const float cost_y=get(cost+0xfc);hook.End(m);
        settings.authored.magic_one_row_y=-4;settings.player.magic_one_row_y=1;
        settings.authored.magic_two_row_y=6;settings.player.magic_two_row_y=2;
        ApplyNativeLayout(settings);
        for(bool owns_eleventh:{false,true,false}) {
            m.words[eleventh+8+0x84]=owns_eleventh?1:0;
            const auto before=m.words;hook.Begin(m,hud);const auto placed=placement();
            const float delta=(owns_eleventh?8.f:-3.f)*H::Scale(H::Hearts);
            assert(std::abs(placed[3]-idle[3]-delta)<.0001f);
            assert(std::abs(get(cost+0xfc)-cost_y-delta)<.0001f);
            for(unsigned i:{0u,1u,2u,4u})assert(placed[i]==idle[i]);
            hook.End(m);assert(m.words==before);
        }
    }
    P::ApplyMagicHeight(0);ApplyNativeLayout({});
}
void CarrotFadeChecks() {
    Memory m;
    const U32 row=m.Widget("carrot_status"),player=0x08080000;
    std::array<U32,16> regs{};
    m.words[row+0x84]=0;
    m.words[row+0x88]=0;
    m.words[row+0x80]=std::bit_cast<U32>(1.f);
    const auto tick=[&](bool riding,U32 action,float expected) {
        regs[0]=player+0x11000;regs[1]=row;regs[2]=riding?0x800000:0;
        regs[12]=riding;
        m.words[player+0xe14]=action;
        P::UpdateCarrotVisibility(m,regs);
        assert(std::bit_cast<float>(m.words.at(row+0x80))==expected);
        assert(regs[12]==(expected>0) && bool(regs[2])==(expected>0));
        assert(regs[3]==m.words.at(row+0x84));
        m.words[row+0x84]=(regs[3]&~1u)|regs[12]; // native SetVisible
    };
    tick(false,0,0);
    for(int i=1;i<=8;++i)tick(true,0x21d510,i*.125f);
    tick(true,0x21d510,1);
    for(int i=7;i>=0;--i)tick(true,P::DismountAction,i*.125f);
    tick(true,P::DismountAction,0);
    tick(false,0,0);
    tick(true,0x21d510,.125f);
}
void CarrotChecks() {
    Memory m;P::Hook hook;auto hud=m.Layout("Hud2"),group=m.Widget("carrot_status");
    auto sibling=m.Widget("unrelated",20,30);m.Children(hud+8,{group,sibling});
    std::vector<U32> carrots,faces;
    const auto quad=[&](const char* name,float x,float y,float size) {
        auto n=m.Widget(name,x,y),g=m.Alloc(0x80);m.words[n+0x28]=g;m.words[g+4]=6;
        m.words[g+0x20]=m.words[g+0x24]=std::bit_cast<U32>(size);
        m.words[n+0x134]=std::bit_cast<U32>(.4f);return n;
    };
    for(unsigned i=0;i<6;++i) {
        auto n=m.Widget(("carrot0"+std::to_string(i)).c_str()),layout=m.Layout("Carrot");
        m.words[n+0x20]=layout;carrots.push_back(n);
        auto face=quad("carrot_pane",140+20*i,160,20);
        // Oversized refill effects and depleted faces must not move the anchor.
        auto flash=quad("carrot_effect_pane",100+20*i,120,100);
        auto spent=quad("carrot_unuseable_pane",140+20*i,160,20);
        m.Children(layout+8,{face,flash,spent});faces.push_back(face);
        if(i%2)m.words[face+0x134]=0;
    }
    m.Children(group,carrots);auto original=m.words;
    const auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
    for(float editor:{.5f,1.f,2.f})for(int user:{-10,0,10})for(int global:{-5,0,5}) {
        P::ApplyCarrots({7,-11,editor});H::Options o;o.player.overall=StepFactor(global);
        o.player.parts[H::Carrots].scale=StepFactor(user);o.player.parts[H::Carrots].x=3;o.player.parts[H::Carrots].y=2;o.player.bottom=4;ApplyNativeLayout(o);
        hook.Begin(m,hud);const float scale=editor*StepFactor(user)*StepFactor(global);
        for(unsigned i=0;i<6;++i) {
            assert(std::abs(f(faces[i]+0xec)-(210+(140+20*int(i)-200)*scale))<.0001f);
            assert(std::abs(f(faces[i]+0xfc)-(157-10*scale))<.0001f);
            assert(std::abs(f(faces[i]+0xe0)-scale)<.0001f);
            assert(m.words[faces[i]+0x134]==original.at(faces[i]+0x134));
        }
        assert(f(sibling+0xec)==20&&f(sibling+0xfc)==30);
        auto adjusted=m.words;hook.Begin(m,*m.Read(carrots[0]+0x20));assert(m.words==adjusted);hook.End(m);
        hook.End(m);assert(m.words==original);
        ApplyNativeLayout({});hook.Begin(m,hud);
        assert(std::abs(f(faces[0]+0xec)-(207-60*editor))<.0001f);
        hook.End(m);assert(m.words==original);
    }
    P::ApplyCarrots({});ApplyNativeLayout({});hook.Begin(m,hud);assert(m.words==original);hook.End(m);
    const auto primary=m.Layout("Hud"),clock=quad("game_timer_g",180,205,40);
    const auto last=m.Widget("last_timer_g"),counter=m.Widget("last_counter_g");
    const auto moon=quad("icon_last_moon00_timer_pane",190,161,16);
    const auto flash=quad("icon_last_moon01_timer_pane",190,161,16);
    const auto digit=quad("ten_minutes_pane",180,178,12);
    const auto regular=quad("icon_last_moon_pane",190,211,12);
    m.Children(primary+8,{clock,last});m.Children(clock,{regular});
    m.Children(last,{moon,flash,counter});m.Children(counter,{digit});
    m.words[flash+0x134]=std::bit_cast<U32>(.75f);
    const auto check=[&](std::int64_t now,float expected) {
        const auto saved=m.words;
        hook.Begin(m,primary,now);hook.End(m);
        hook.Begin(m,hud,now);
        for(auto face:faces)assert(std::abs(f(face+0xfc)-expected)<.001f);
        assert(f(sibling+0xfc)==30);
        hook.End(m);assert(m.words==saved);
    };
    const auto check_moon=[&](float remaining,float opacity=1.f) {
        const auto saved=m.words;
        hook.Begin(m,primary);
        assert(std::abs(f(moon+0x134)-.4f*remaining*opacity)<.0001f);
        assert(std::abs(f(flash+0x134)-.75f*remaining*opacity)<.0001f);
        for(auto pane:{digit,regular})assert(std::abs(f(pane+0x134)-.4f*opacity)<.0001f);
        hook.End(m);assert(m.words==saved);
    };
    MM3D::N64Clock::enabled=true;
    H::n64_carrots_y=-32.25f;
    m.words[last+0xd4]=0;check(990000,127.75f);
    m.words[last+0xd4]=1;check(995000,127.75f);
    H::n64_carrots_y=0;check(996000,160);
    MM3D::N64Clock::enabled=false;
    m.words[last+0xd4]=0;check(1000000,160);
    m.words[last+0xd4]=1;check(1010000,154);
    // Hud can read the current mount fade before Hud2 draws. The row stays
    // at its final Y even on the very first visible frame, in both directions.
    std::int64_t now=1010000;
    for(int frame=0;frame<=16;++frame) {
        const float alpha=(8-std::abs(frame-8))*.125f;
        m.words[group+0x80]=std::bit_cast<U32>(alpha);
        m.words[group+0x84]=alpha>0?1:0;
        check_moon(1-alpha);
        check(now+=16667,154);
        check_moon(1-alpha);
    }
    m.words[group+0x80]=std::bit_cast<U32>(1.f);
    check_moon(1); // Hidden row with stale local opacity.
    m.words[group+0x84]=1;
    P::carrots_final_hours_y=0;check(1300000,160);
    check_moon(0);
    P::carrots_final_hours_y=-12.5f;check(1300000,147.5f);
    // Switch clocks with the countdown and mounted row already visible.
    // Only the N64 offset may move the row until the regular clock returns.
    MM3D::N64Clock::enabled=true;
    for(float offset:{-240.f,-12.5f,0.f,240.f}) {
        P::carrots_final_hours_y=offset;
        H::n64_carrots_y=0;check(1310000,160);
        H::n64_carrots_y=-32.25f;check(1320000,127.75f);
    }
    MM3D::N64Clock::enabled=false;
    P::carrots_final_hours_y=-12.5f;check(1330000,147.5f);
    H::n64_carrots_y=0;
    P::carrots_final_hours_y=H::FinalHoursCarrotY;
    H::Options options;options.player.overall=.8f;options.opacity=.5f;H::ApplyResolved(options,options.player,1.f);
    check(1400000,245+(154-245)*.8f);
    m.words[group+0x80]=std::bit_cast<U32>(.25f);
    check_moon(.75f,.5f);
    ApplyNativeLayout({});
    P::ApplyCarrots({110,0,1});check(1600000,160);check_moon(1);
    P::ApplyCarrots({0,-40,1});check(1800000,120);check_moon(1);
    P::ApplyCarrots({});check(2000000,154);check_moon(.75f);
    m.words[last+0xd4]=0;check(2000001,160);check_moon(1);
    m.words[last+0xd4]=1;m.words[moon+0x134]=m.words[flash+0x134]=m.words[digit+0x134]=0;
    check(2400000,160);
}
int main(){RupeeBounceChecks();CarrotFadeChecks();RupeeLeadingZeroChecks();MinigameDigitSpacingChecks();MinigameDialogueFadeChecks();MinigameResultFadeChecks();HoneyDarlingLiftFadeChecks();BoatCruiseFadeChecks();WaterValveFadeChecks();ItemShadowChecks();MenuIsolationChecks();BannerChecks();OpacityChecks();MagicHeightChecks();TimerAnchorChecks();TatlAnchorChecks();CarrotChecks();IndividualButtonChecks();HideMinimapChecks();HeartSpacingChecks();MagicCostPlacementChecks();PlayerHudChecks();PlayerMagicShadowChecks();PlayerMinimapChecks();SmallGameplayMapChecks();std::cout<<"Player HUD checks passed\n";}
