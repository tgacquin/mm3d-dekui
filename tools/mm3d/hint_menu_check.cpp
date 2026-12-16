// c++ -std=c++20 -Isrc tools/mm3d/hint_menu_check.cpp -o hint-menu-check
#define main native_inventory_checks_main
#include "native_inventory_check.cpp"
#undef main
#include "mm3d/hint_menu.h"
namespace H=MM3D::HintMenu;
int main() {
    Memory m;H::Hook hook;H::Apply({});
    const auto f=[&](U32 at){return std::bit_cast<float>(m.words[at]);};
    const auto near=[](float a,float b){return std::abs(a-b)<.001f;};
    auto manager=m.Alloc(36),bottom=m.Alloc(0x848),top=m.Alloc(0x848);
    auto top0=m.Alloc(0x848),top1=m.Alloc(0x848),lower=m.Alloc(0x848);
    m.words[manager+8]=top0;m.words[manager+12]=top1;m.words[manager+24]=lower;
    m.words[manager+28]=bottom;m.words[manager+20]=top;
    // Category map with an embedded plate, as its btn_*_l widgets have.
    auto map=m.Layout("MenuHintMovie"),map_all=m.Widget("all"),slot=m.Widget("btn_swamp_l",62,48),slot_group=m.Widget("btn_swamp_g");
    auto plate=m.Layout("CategoryPlate",62,48),name=m.Widget("name",69,55);
    m.Children(map+8,{map_all});m.Children(map_all,{slot_group});m.Children(slot_group,{slot});m.words[slot+0x20]=plate;m.Children(plate+8,{name});
    auto cursor=m.Layout("CursorHintMenu",62,48),other=m.Layout("Unrelated");
    // Hint list: previous page above, next page below the native 240 lines.
    auto list=m.Layout("MenuHintMovieHint"),list_all=m.Widget("all");
    std::array<U32,3> pages{m.Widget("page_top_g",0,-240),m.Widget("page_middle_g"),m.Widget("page_under_g",0,240)};
    std::array<U32,3> rows{m.Widget("hint_plate_top03",6,-90),m.Widget("hint_plate_middle00",6,6),m.Widget("hint_plate_under00",6,246)};
    m.Children(list+8,{list_all});
    for(unsigned i=0;i<3;++i)m.Children(pages[i],{rows[i]});
    auto black_group=m.Widget("black_screen_g"),black=m.Widget("black_screen_pane"),back=m.Widget("btn_return_l",0,202);
    m.Children(black_group,{black});m.Children(list_all,{back,black_group,pages[0],pages[1],pages[2]});
    const auto fade=[&](float value){m.words[black+0x134]=std::bit_cast<U32>(value);};
    m.words[black_group+0x134]=m.words[back+0x134]=std::bit_cast<U32>(1.f);
    // The game positions the window's root; its "all" group stays at zero.
    auto message=m.Layout("MessageWindow",0,0,0x480),message_all=m.Widget("all");
    m.Children(message+8,{message_all});
    m.words[message+8+0x8c]=std::bit_cast<U32>(200.f);m.words[message+8+0x90]=std::bit_cast<U32>(195.f);
    MM3D::Widescreen::enabled=true;MM3D::Widescreen::supported_layout=true;
    constexpr float X=-13.333333f,Y=31.2f,S=.87f;

    const auto queues=[&](U32 screen){
        for(U32 q:{top,top0,top1,lower})for(unsigned p=0;p<16;++p)m.words[q+0x804+p*4]=0;
        m.Queue(bottom,screen?std::vector<U32>{screen,cursor,other}:std::vector<U32>{other});m.Queue(top,{other});
    };
    // Off by default: nothing moves.
    queues(map);auto before=m.words;hook.Pass(m,manager,4);assert(m.words==before&&!hook.TextPose(m,message));
    MM3D::HintStone::Initialize(true);
    hook.Pass(m,manager,4);
    assert(hook.status==H::Status::Routed&&hook.routed.size()==2);
    assert(m.words[bottom+0x844]==1&&m.words[top+0x844]==3);
    auto text=hook.TextPose(m,message);
    assert(text&&near(200+text->x,340)&&near(195+text->y,126)&&near(text->scale,.6f)&&!hook.TextPose(m,other));
    hook.Pass(m,manager,3);before=m.words;
    hook.Begin(m,map);
    assert(near(f(name+0xec),X+S*69)&&near(f(name+0xfc),Y+S*55)&&near(f(name+0xe0),S));
    hook.End(m);assert(m.words==before);
    hook.Begin(m,cursor);assert(near(f(cursor+8+0xec),X+S*62));hook.End(m);assert(m.words==before);
    hook.Begin(m,other);assert(m.words==before);hook.End(m);

    queues(list);hook.Pass(m,manager,4);assert(hook.status==H::Status::Routed&&hook.hints==list);
    text=hook.TextPose(m,message);assert(text&&near(200+text->x,340)&&near(195+text->y,126));
    hook.Pass(m,manager,3);before=m.words;hook.Begin(m,list);
    assert(!(m.words[rows[0]+0xd4]&1)&&(m.words[rows[1]+0xd4]&1)&&!(m.words[rows[2]+0xd4]&1));
    assert(near(f(rows[1]+0xec),X+S*6)&&near(f(rows[1]+0xfc),Y+S*6));
    hook.End(m);assert(m.words==before);
    // A row slid out by the native screen width must leave the wider screen, contents included.
    auto title=m.Widget("title",36,14);m.Children(rows[1],{title});
    for(float slide:{0.f,160.f,320.f}) {
        m.words[rows[1]+0xec]=std::bit_cast<U32>(6+slide);m.words[title+0xec]=std::bit_cast<U32>(36+slide);
        before=m.words;hook.Begin(m,list);
        const float x=f(rows[1]+0xec);
        assert(near(f(title+0xec)-x,S*30));
        if(slide==0)assert(near(x,X+S*6));
        if(slide==160)assert(x>X+S*166&&x<413.34f);
        if(slide==320)assert(x-S*6>413.34f); // the badge hangs 6 units to the left
        hook.End(m);assert(m.words==before);
    }
    m.words[rows[1]+0xec]=std::bit_cast<U32>(6.f);m.words[title+0xec]=std::bit_cast<U32>(36.f);
    // Buttons drawn to bleed off the native bottom edge reach the top screen's edge.
    assert(near(Y+S*240,240));
    // The bottom screen's fade to black must never cover the movie.
    fade(.25f);before=m.words;hook.Begin(m,list);assert(near(f(back+0x134),.75f)&&(m.words[list+8+0xd4]&1)&&!(m.words[black_group+0xd4]&1));
    hook.End(m);assert(m.words==before);
    fade(1);before=m.words;
    for(U32 layout:{list,cursor}){hook.Begin(m,layout);assert(!(m.words[layout+8+0xd4]&1));hook.End(m);assert(m.words==before);}
    fade(0);

    // Background: above the pictures' black base, below the title bar, full width.
    auto brown=m.Layout("CommonBottomBg"),brown_pane=m.Widget("common_bottom_bg_pane0");m.Children(brown+8,{brown_pane});
    auto pictures=m.Layout("UpHintMenu"),pictures_all=m.Widget("all"),base=m.Widget("black_screen_base00");
    m.Children(pictures+8,{pictures_all});m.Children(pictures_all,{base});
    auto title_bar=m.Layout("SubMenuTitle"),play=m.Layout("MenuHintMoviePlay");
    m.words[base+0x134]=m.words[brown_pane+0x134]=m.words[brown+8+0x134]=std::bit_cast<U32>(1.f);
    const auto screen=[&](U32 bottom_layout,std::vector<U32> up){
        queues(bottom_layout);m.Queue(top1,up);m.Queue(lower,{brown});hook.Pass(m,manager,4);};
    const auto at=[&](unsigned i){return m.words[top1+4+0x80+i*4];};
    screen(list,{pictures,title_bar});
    assert(hook.background==brown&&hook.background_pass==1&&m.words[lower+0x844]==0&&m.words[top1+0x844]==3);
    assert(at(0)==pictures&&at(1)==brown&&at(2)==title_bar);
    hook.Pass(m,manager,1);before=m.words;hook.Begin(m,brown);
    assert(near(f(brown_pane+0xec),-13.333333f)&&near(f(brown_pane+0xe0),426.666667f/320)&&
           f(brown_pane+0xfc)<0&&f(brown_pane+0xfc)+240*426.666667f/320>=240);
    hook.End(m);assert(m.words==before);
    // Without the black base it goes directly below the title bar.
    m.words[base+0xd4]&=~1u;screen(map,{title_bar,pictures});assert(at(0)==brown&&at(1)==title_bar);m.words[base+0xd4]|=1;
    // It stays between two screens, but never appears over a movie or picture.
    screen(0,{pictures,title_bar});assert(hook.background==brown);
    screen(play,{pictures,title_bar});assert(!hook.background&&m.words[lower+0x844]==1);
    fade(1);screen(list,{pictures,title_bar});assert(!hook.background);
    screen(0,{pictures,title_bar});assert(!hook.background);
    fade(.5f);screen(list,{pictures,title_bar});hook.Pass(m,manager,1);hook.Begin(m,brown);
    assert(near(f(brown_pane+0x134),.5f));hook.End(m);fade(0);
    // Inside a stone the pattern shows before the title bar and menu are queued,
    // following the game's own bottom-screen fade.
    auto ui=m.Alloc(0x170),game=m.Alloc(0x140);m.words[0x72f5c0]=ui;m.words[ui+0x16c]=game;
    m.words[game+0x13c]=8<<8;screen(0,{});
    assert(hook.background==brown&&hook.background_pass==3&&m.words[lower+0x844]==0);
    namespace N=MM3D::NativeStartup;
    for(auto [pc,word]:N::FadeGuards)m.words[pc]=word;
    auto quad=m.Alloc(0x170);
    m.words[N::FadeManager+8]=1;m.words[N::FadeManager+0x338]=quad;
    m.words[N::FadeManager+0x14+4*7]=1;m.words[N::FadeManager+0x578+0x600*7]=quad;
    m.words[quad+0xc]=std::bit_cast<U32>(320.f);m.words[quad+0x10]=std::bit_cast<U32>(240.f);
    m.words[quad+0x160]=m.words[quad+0x164]=m.words[quad+0x168]=0;m.words[quad+0x16c]=std::bit_cast<U32>(.75f);
    screen(0,{});hook.Pass(m,manager,3);before=m.words;hook.Begin(m,brown);assert(near(f(brown_pane+0x134),.25f));
    hook.End(m);assert(m.words==before);
    m.words[name+0x134]=std::bit_cast<U32>(1.f);screen(map,{title_bar});hook.Pass(m,manager,3);
    hook.Begin(m,map);assert(near(f(name+0x134),.25f));hook.End(m);
    // Leaving: fade out, then stay dark when the game drops its cover.
    const auto shown=[&]{hook.Pass(m,manager,3);hook.Begin(m,brown);const float v=f(brown_pane+0x134);hook.End(m);return v;};
    const auto cover_quad=[&](float alpha){m.words[N::FadeManager+8]=alpha>0;m.words[quad+0x16c]=std::bit_cast<U32>(alpha);};
    for(auto [alpha,expected]:{std::pair{0.f,1.f},{.5f,.5f},{.8f,.2f},{0.f,0.f},{0.f,0.f}}) {
        cover_quad(alpha);screen(0,{});assert(near(shown(),expected));
    }
    // Entering again: fade in as usual.
    m.words[game+0x13c]=4<<8;screen(0,{});m.words[game+0x13c]=8<<8;
    for(auto [alpha,expected]:{std::pair{.9f,.1f},{.4f,.6f},{0.f,1.f}}){cover_quad(alpha);screen(0,{});assert(near(shown(),expected));}
    fade(1);screen(list,{title_bar});screen(0,{title_bar});assert(!hook.background);fade(0); // during a movie
    m.words[game+0x13c]=4<<8;screen(0,{});assert(!hook.background&&m.words[lower+0x844]==1);
    // Category tiles leave the wide screen completely too.
    for(float slide:{0.f,320.f}) {
        for(U32 node:{slot,plate+8})m.words[node+0xec]=std::bit_cast<U32>(62+slide);
        m.words[name+0xec]=std::bit_cast<U32>(69+slide);
        screen(map,{title_bar});hook.Pass(m,manager,3);before=m.words;hook.Begin(m,map);
        assert(near(f(name+0xec)-f(slot+0xec),S*7)&&(slide==0?near(f(slot+0xec),X+S*62):f(slot+0xec)-S*62>413.34f));
        hook.End(m);assert(m.words==before);
    }
    // Without widescreen everything fits the native 400 units.
    MM3D::Widescreen::enabled=false;
    for(float slide:{0.f,320.f}) {
        m.words[slot+0xec]=std::bit_cast<U32>(62+slide);
        screen(map,{title_bar});hook.Pass(m,manager,3);hook.Begin(m,map);
        assert(slide==0?near(f(slot+0xec),S*62):f(slot+0xec)-S*62>400.f);hook.End(m);
    }
    text=hook.TextPose(m,message);assert(text&&near(200+text->x,334));
    hook.Pass(m,manager,hook.background_pass);hook.Begin(m,brown);
    assert(near(f(brown_pane+0xec),0)&&near(f(brown_pane+0xe0),1.25f));hook.End(m);
    MM3D::Widescreen::enabled=true;m.words[slot+0xec]=std::bit_cast<U32>(62.f);
    // Other menus keep their own background.
    screen(0,{title_bar});assert(!hook.background&&m.words[lower+0x844]==1);

    // An unexpected tree must leave the native queues alone.
    queues(list);m.words[pages[2]+0x10]=m.String("renamed");before=m.words;
    hook.Pass(m,manager,4);assert(hook.status==H::Status::LayoutRejected&&m.words==before&&!hook.TextPose(m,message));
    // Leaving the menu releases the text box.
    queues(0);hook.Pass(m,manager,4);assert(hook.status==H::Status::Inactive);
    std::cout<<"Hint menu checks passed\n";
}
