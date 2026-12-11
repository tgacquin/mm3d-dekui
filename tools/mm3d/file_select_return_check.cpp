// Focused Options -> File Select regression using native widget/queue fixtures.
#define main native_inventory_checks_main
#include "native_inventory_check.cpp"
#undef main
namespace F=MM3D::NativeFileSelect;
int main() {
    Memory m;F::Hook h;F::Options o;o.stone_spacing=9.3f;
    o.poses[F::Summary]={-32.5f,24.8f,.81f};o.poses[F::Actions]={231.2f,57.9f,.65f};F::Apply(o);
    auto panel=m.Layout("FileSelect"),all=m.Widget("all"),summary=m.Layout("UpPlateDetail");
    m.Children(panel+8,{all});std::vector<U32> branches;
    for(const char* name:{"cursor_g","black_screen","popup_window_g","message_g","delete_g","copy_g","start_g","plate_detail_g","null_plate_g","btn_return_l"})branches.push_back(m.Widget(name));
    m.Children(all,branches);std::vector<U32> cursors;
    for(const char* name:{"cursor_option_g","cursor_copy_del_g","cursor_start_g","cursor_plate_g"})cursors.push_back(m.Widget(name));
    m.Children(branches[0],cursors);
    std::vector<U32> cards;
    for(const char* name:{"plate_x_n","plate_y_n","plate_z_n"}){
        auto n=m.Widget(name,0,0),card=m.Layout("FilePlate");m.words[n+0x20]=card;cards.push_back(n);
    }
    m.Children(branches[8],cards);m.words[branches[8]+0xd4]&=~1u;
    const auto widgets=m.Alloc(20);m.words[panel+0x154]=widgets;m.words[panel+0x158]=5;
    for(unsigned i=0;i<3;++i)m.words[widgets+i*4]=cards[i];m.words[widgets+12]=branches[6];m.words[widgets+16]=branches[8];
    auto manager=m.Alloc(32),bottom=m.Alloc(0x848),top=m.Alloc(0x848),detail=m.Alloc(0x848);
    m.words[manager+28]=bottom;m.words[manager+20]=top;m.words[manager+16]=detail;
    m.Queue(bottom,{panel});m.Queue(detail,{summary});const auto native=m.words;
    h.Pass(m,manager,5);assert(h.active&&!h.stone_anchors&&h.presentation&&h.detail_progress==1);
    const auto routed=m.words;
    h.Pass(m,manager,3);h.Begin(m,panel);
    assert(std::abs(std::bit_cast<float>(m.words[branches[6]+0xec])-o.poses[F::Actions].x)<.0001f);
    assert(std::abs(std::bit_cast<float>(m.words[branches[6]+0xfc])-o.poses[F::Actions].y)<.0001f);
    for(auto card:cards){assert(m.words[card+0xec]==native.at(card+0xec));assert(m.words[card+0xfc]==native.at(card+0xfc));}
    h.End(m);assert(m.words==routed);
    h.Pass(m,manager,3);h.Begin(m,summary);
    assert(m.words[summary+8+0xec]==std::bit_cast<U32>(o.poses[F::Summary].x));
    assert(m.words[summary+8+0xe0]==std::bit_cast<U32>(o.poses[F::Summary].scale));
    h.End(m);assert(m.words==routed);
    // Starting/backing out animates FileSelect's own black_screen, distinct
    // from the global bottom fade. Capture it before top routing hides it.
    for(float cover:{0.f,.25f,.75f,1.f,.75f,.25f,0.f}) {
        m.words=routed;
        m.words[branches[1]+0xd4]|=1u;
        for(U32 offset:{0x128u,0x12cu,0x130u,0x134u})
            m.words[branches[1]+offset]=std::bit_cast<U32>(cover);
        const auto before=m.words;
        h.Pass(m,manager,3);h.Begin(m,panel);
        assert(std::abs(h.prompt_opacity-(1-cover))<.0001f);
        assert(!(m.words[branches[1]+0xd4]&1u));
        h.End(m);assert(m.words==before);
    }
    // Visible malformed cards are still rejected, rather than weakening validation.
    m.words=native;m.words[branches[8]+0xd4]|=1;const auto invalid=m.words;
    h.Pass(m,manager,5);assert(!h.active&&m.words==invalid);
    // Going back to the three cards restores normal spacing/cursor anchors.
    for(unsigned i=0;i<3;++i)m.words[cards[i]+0xfc]=std::bit_cast<U32>(46.f+52*i);
    h.Pass(m,manager,5);assert(h.active&&h.stone_anchors);
    for(unsigned i=0;i<3;++i)assert(h.stone_y[i]==46.f+52*i);
    m.words=native;
    const auto lower_bg=m.Alloc(0x848),upper_bg=m.Alloc(0x848);
    m.words[manager+24]=lower_bg;m.words[manager+8]=upper_bg;
    const auto brown=m.Layout("CommonBottomBg"),sky=m.Layout("UpFileSelectBg"),other=m.Layout("Overlay");
    const auto texture=m.Brown(brown);
    m.words[texture+0x28]=m.Alloc(0x7c);
    m.words[lower_bg+4]=brown;m.words[lower_bg+0x804]=m.words[lower_bg+0x844]=1;
    m.Queue(upper_bg,{sky,other});
    std::vector<U32> buttons;
    for(auto name:F::Hook::Buttons)buttons.push_back(m.Widget(name));
    m.Children(branches[6],buttons);
    for(unsigned i=0;i<3;++i) {
        m.words[cards[i]+0xec]=std::bit_cast<U32>(14.f);
        m.words[cards[i]+0xfc]=std::bit_cast<U32>(46.f+52*i);
    }
    const auto scene=m.words;
    o.focus_growth=.2f;o.focus_seconds=0;o.panel_darkness={.25f,.75f};F::Apply(o);
    const auto value=[&](U32 at){return std::bit_cast<float>(m.words.at(at));};
    const auto close=[](float a,float b){return std::abs(a-b)<.0001f;};
    for(unsigned target=0;target<7;++target) {
        m.words=scene;
        const bool stone=target<3;
        if(stone)m.words[branches[8]+0xd4]|=1;
        const unsigned cursor=stone?3:target==3?2:target==6?0:1;
        for(auto c:cursors)m.words[c+0xd4]&=~1u;
        m.words[cursors[cursor]+0xd4]|=1;
        if(stone)m.words[cursors[3]+0xfc]=std::bit_cast<U32>(46.f+52*target);
        if(target==5)m.words[cursors[1]+0xec]=std::bit_cast<U32>(104.f);
        h.Pass(m,manager,5,100000*target);assert(h.active&&h.background==brown);
        const U32 first=upper_bg+4+0x80;
        assert(m.words[first]==sky&&m.words[first+4]==brown&&m.words[first+8]==brown&&m.words[first+12]==other);
        const auto queued=m.words;
        h.Pass(m,manager,0);
        for(unsigned side=0;side<2;++side) {
            h.Begin(m,brown);
            assert(value(texture+0xec)==(side?200.f:-120.f));
            for(unsigned c=0;c<3;++c)assert(value(texture+0x128+4*c)==1-o.panel_darkness[side]);
            assert(value(texture+0x134)==1);h.End(m);assert(m.words==queued);
        }
        h.Pass(m,manager,3);h.Begin(m,panel);
        for(unsigned i=0;i<4;++i)
            assert(close(value(buttons[i]+0xe0),o.poses[F::Actions].scale*(target==3+i?1.2f:1.f)));
        if(stone)for(unsigned i=0;i<3;++i)
            assert(close(value(cards[i]+0xe0),o.poses[F::Files].scale*(i==target?1.2f:1.f)));
        assert(close(value(cursors[cursor]+0xe0),o.poses[stone?F::Files:F::Actions].scale*1.2f));
        h.End(m);assert(m.words==queued);
    }
    o.focus_seconds=.2f;o.brown_panels=false;F::Apply(o);
    const auto draw=[&](unsigned cursor,int64_t time) {
        m.words=scene;
        for(auto c:cursors)m.words[c+0xd4]&=~1u;
        m.words[cursors[cursor]+0xd4]|=1;
        h.Pass(m,manager,5,time);assert(!h.background&&m.words[upper_bg+0x844]==2);
        h.Pass(m,manager,3);h.Begin(m,panel);
        const std::array result{value(buttons[0]+0xe0),value(buttons[3]+0xe0)};
        h.End(m);return result;
    };
    draw(2,1000000); // Start at full growth.
    const auto half=draw(0,1100000);
    assert(close(half[0],o.poses[F::Actions].scale*1.1f)&&close(half[0],half[1]));
    assert(draw(0,1100000)==half);
    const auto end=draw(0,1200000);
    assert(close(end[0],o.poses[F::Actions].scale)&&close(end[1],o.poses[F::Actions].scale*1.2f));
    // Overlap the progress stone and Start. Both shadows must be submitted
    // after the sky, even with the panels and particles disabled.
    m.words=scene;
    o.particles.enabled=false;o.poses[F::Summary]={0,0,1};o.poses[F::Actions]={0,0,1};
    o.focus_growth=0;F::Apply(o);
    const auto summary_all=m.Widget("all"),detail_group=m.Widget("plate_detail_g"),base=m.Widget("plate_base_g");
    m.Children(summary+8,{summary_all});m.Children(summary_all,{detail_group});m.Children(detail_group,{base});
    const auto rim=[&](const char* name,float x,float width) {
        auto n=m.Widget(name,x,20),r=m.Alloc(0x7c);
        m.words[n+0x28]=r;m.words[n+0x134]=std::bit_cast<U32>(.5f);
        m.words[r+0x20]=std::bit_cast<U32>(width);m.words[r+0x24]=std::bit_cast<U32>(40.f);
        return n;
    };
    m.Children(base,{rim("plate_base_pane00",10,60),rim("plate_base_pane01",70,60)});
    m.Children(buttons[0],{rim("bb_btn_start_pane00",110,60)});
    const auto overlap=m.words;
    MM3D::HudAppearance::renderer_active=true;
    for(bool show_summary:{true,false}) {
        m.words=overlap;
        if(!show_summary)m.words[detail_group+0xd4]&=~1u;
        h.Pass(m,manager,5);
        assert(h.active&&h.background==brown&&h.shadows.size()==(show_summary?2u:1u));
        assert(h.backdrop.front().tag==MM3D::FileSelectShading::VignetteTag);
        for(const auto& shadow:h.shadows) {
            assert(shadow.tag==MM3D::FileSelectShading::ShadowTag&&close(shadow.alpha,.5f*.58f));
            assert(close(shadow.y,13.6f)&&close(shadow.height,52.8f));
        }
        if(show_summary)assert(close(h.shadows.back().x,3.6f)&&close(h.shadows.back().width,132.8f));
        const U32 first=upper_bg+4+0x80;
        assert(m.words[first]==sky);
        for(unsigned i=0;i<h.backdrop.size();++i)assert(m.words[first+4*(i+1)]==brown);
        assert(m.words[first+4*(1+h.backdrop.size())]==other);
    }
    MM3D::HudAppearance::renderer_active=false;
    F::Apply({});FileSelectPresentationChecks();std::cout<<"File select Options return checks passed\n";
}
