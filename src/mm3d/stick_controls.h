// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <atomic>
#include <cstdint>
#include "mm3d/minimap_shortcut.h"
#include "mm3d/third_person_aim.h"

namespace MM3D::StickControls {
using U32=std::uint32_t;
inline std::atomic<bool> enabled{false}, shoulder_fire{false};
inline std::atomic<bool> controller_deadzones_only{false};
inline std::atomic<U32> revision{},host_buttons{},host_pressed{};
constexpr U32 Left=1,Right=2,RButton=0x100,ZL=0x4000,ZR=0x8000;
inline void Configure(bool on) {
    if(enabled.exchange(on)!=on) {host_pressed=0;++revision;}
}
// Stored HUD layouts describe physical positions. Swap only the two item
// groups at draw/edit time, leaving installed offsets and all presets intact.
inline unsigned ItemLayoutIndex(unsigned index,unsigned first) {
    return enabled.load()&&(index==first||index==first+1)?first+1-(index-first):index;
}
// Latch short physical clicks between guest frames. These are host-only inputs,
// never additional bits in the emulated 3DS HID/IR shared memory.
inline void Publish(U32 buttons) {
    buttons&=Left|Right;
    const U32 old=host_buttons.exchange(buttons);
    host_pressed.fetch_or(buttons&~old);
}
constexpr U32 PadPC=0x7cfbc0,PadWord=0xe1c520b0,PadSVC=0xfffc86;
constexpr U32 MapPC=MinimapShortcut::RoutePC,MapWord=MinimapShortcut::RouteWord,MapSVC=0xfffc87;
constexpr U32 FirePC=0x7cfbf0,FireWord=0xe1d530b0,FireSVC=0xfffc88;
constexpr U32 FinTargetPC=0x204b98,FinTargetWord=0xe59809cc,FinTargetSVC=0xfffc8a;
constexpr U32 FinCatchPC=0x22c26c,FinCatchWord=0xe5900258,FinCatchSVC=0xfffc8b;
constexpr U32 CatchReadyCall=0x23dc70;
constexpr U32 State=0x72a000,Scratch=0x7f80fc;
// The pad reader filters both analog pairs before the game normalizes them.
// Intercept only this pair of calls, leaving the actual HID samples, digital
// direction flags, and calibration data untouched.
constexpr U32 DeadzonePC=0x121ef8, DeadzoneWord=0xe2842006, DeadzoneSVC=0xfffc89;
constexpr U32 AfterFilters=0x121f2c;
inline U32 Instruction(U32 pc,U32 word) {
    if(pc==DeadzonePC && word==DeadzoneWord)return 0xef000000|DeadzoneSVC;
    if(pc==PadPC&&word==PadWord)return 0xef000000|PadSVC;
    if(pc==FinTargetPC&&word==FinTargetWord)return 0xef000000|FinTargetSVC;
    if(pc==FinCatchPC&&word==FinCatchWord)return 0xef000000|FinCatchSVC;
    if(pc==FirePC&&word==FireWord)return 0xef000000|FireSVC;
    if(pc==MapPC&&word==MapWord)return 0xef000000|MapSVC;
    return word;
}
constexpr std::array<std::array<U32,2>,21> FinCode{{
    {FinTargetPC,FinTargetWord}, {0x204b9c,0xe1d000bc}, {0x204ba0,0xe3100c02},
    {0x204ba4,0x0a000054}, {0x204bd8,0xe3821902}, {0x204bdc,0xe3500000},
    {0x204be0,0xe5851db0}, {0x204be4,0x0a000004}, {0x204c18,0xe3812802},
    {0x204cf8,0xe1c703b6}, {0x240d78,0xe590025c}, {0x240d80,0x1a000007},
    {0x240dcc,ThirdPersonAim::ThrowFins}, {0x241308,ThirdPersonAim::FinsInFlight},
    {0x2314d0,ThirdPersonAim::CatchFins}, {CatchReadyCall,0xebffb96f},
    {0x22c268,0xe59f0148}, {FinCatchPC,FinCatchWord}, {0x22c274,0x1a000008},
    {0x22c3b8,0x68d59c}, {0x22c3c8,ThirdPersonAim::RaiseFins}
}};
template<class M> bool FinCodeMatches(M& m) {
    for (auto [at,word] : FinCode)
        if (m.Read(at) != word) return false;
    return true;
}
template<class M> bool CodeMatches(M& m,U32 pc) {
    if ((pc == FinTargetPC || pc == FinCatchPC) && !FinCodeMatches(m)) return false;
    if (pc == DeadzonePC) {
        constexpr std::array<U32,14> filters{
            DeadzoneWord,0xe2841004,0xe58d0000,0xe1d430f4,0xe2850008,0xeb006bea,
            0xe1d400f2,0xe2842002,0xe1a01004,0xe58d0000,0xe1d430f0,0xe285002c,
            0xeb006be3,0xe59d0024};
        for (unsigned i=0; i<filters.size(); ++i)
            if (m.Read(DeadzonePC+4*i) != filters[i]) return false;
        return m.Read(0x116720)==0xeb006075 && m.Read(0x116748)==0xeb00606d &&
               m.Read(0x12e904)==0xee001a10;
    }
    for(auto [start,size,expected]:std::array<std::array<U32,3>,2>{{
        {0x7cfba8,0x1dc,0xc9103e56},{0x878430,0x14,0xdf590f7c}}}) {
        U32 hash=2166136261u;
        for(U32 off=0;off<size;off+=4) {
            const auto word=m.Read(start+off);if(!word)return false;
            for(unsigned i=0;i<4;++i)hash=(hash^((*word>>(8*i))&255))*16777619u;
        }
        if(hash!=expected)return false;
    }
    if(m.Read(0x7d1604)!=0xe59f0000u || m.Read(0x7d1608)!=0xe12fff1eu ||
       m.Read(0x7d160c)!=0x729000u)return false;
    return pc!=MapPC || MinimapShortcut::CodeMatches(m);
}
// The normalizer at 0x12e904 divides each axis by outer minus inner.
// Scale the full input into that range instead of discarding its center.
template<class M> std::optional<U32> LinearStick(M& m, U32 calibration, U32 axes) {
    const auto mode = m.Read(calibration+12).value_or(~0u) & 255;
    if (mode > 1) return {};
    const auto inner = m.Read(calibration);
    const auto outer = m.Read(calibration + (mode ? 8 : 4));
    if (!inner || !outer) return {};
    const int low = std::int16_t(*inner >> (mode ? 16 : 0));
    const int high = std::int16_t(*outer >> (mode ? 0 : 16));
    if (low < 0 || high <= low || high > 145) return {};
    const float x = std::int16_t(axes), y = std::int16_t(axes >> 16);
    const float scale = (high-low) / std::max(float(high),std::hypot(x,y));
    const auto axis = [scale](float v) { return U32(std::uint16_t(std::lround(v*scale))); };
    return axis(x) | (axis(y) << 16);
}

template<class M, class R> void ApplyDeadzones(M& m, R& r) {
    r[2] = r[4]+6; // displaced ADD r2,r4,#6
    if (!controller_deadzones_only || r[4] != State || !r[5] ||
        m.Read(State+0xd8) != r[5]) return;
    const auto left = m.Read(State), right = m.Read(State+4);
    if (!left || !right) return;
    const auto main = LinearStick(m,r[5]+44,*left);
    const auto cstick = LinearStick(m,r[5]+8,*right);
    if (!main || !cstick) return;
    m.Write(State,*main);
    m.Write(State+4,*cstick);
    r[15] = AfterFilters;
}

// A firing input can be a physical item button or one of the two touchscreen slots.
struct FireButton {
    U32 pad{}, touch{};
    bool operator==(const FireButton&) const = default;
    explicit operator bool() const { return pad || touch; }
};

template<class M> U32 Gameplay(M& m) {
    const U32 ui = m.Read(0x72f5c0).value_or(0), main = m.Read(0x656b04).value_or(0);
    if (!ui || !main || m.Read(0x72f5c4) != main || m.Read(0x72f5c8) != 0) return 0;
    const U32 game = m.Read(ui + 0x16c).value_or(0);
    return game && (m.Read(game + 0x13c).value_or(0) & 0xffff) == 0x402 ? game : 0;
}

template<class M> FireButton AimButton(M& m, U32 game, bool finishing_shot) {
    if (!game || (m.Read(game + 0xa78).value_or(~0u) >> 16) != 0) return {};
    const U32 camera = game + 0x408;
    const U32 player = m.Read(game + 0x20dc).value_or(0);
    if (!player || m.Read(camera + 0xa0) != game || m.Read(camera + 0xa4) != player) return {};
    const U32 mode = m.Read(camera + 0x158).value_or(~0u) & 0xffff;
    if (mode == 6) return {1, 0}; // SUBJECT: the Pictograph Box shutter is A.
    const bool aiming = mode == 3 || mode == 4 || mode == 12 || mode == 13;
    const bool following = mode == 0 || mode == 31 || mode == 9 || mode == 10 || mode == 14;
    if (!aiming && !following) return {};
    // Player::item_btn_slot and current_action live at 0x1fa and 0x1fb.
    const U32 item = m.Read(player + 0x1f8).value_or(~0u);
    const U32 action = item >> 24;
    if (aiming && (action == 0x12 || mode == 3)) return {2, 0}; // Deku bubble uses B.
    if (action < 9 || action > 13) return {}; // Bow, elemental arrows and Hookshot.
    if (following) {
        // A new press in third person belongs to the shield unless Link has a
        // target. Let a shot started in aim finish on its original button.
        if (!finishing_shot && (!(m.Read(player + 0x11db0).value_or(0) & 0x8000) ||
                                !m.Read(player + 0xdfc).value_or(0))) return {};
        const U32 held_item = m.Read(player + 0x1fc).value_or(~0u) & 255;
        if (action == 13 ? held_item != 0xf : held_item < 1 || held_item > 4) return {};
    }
    constexpr std::array<FireButton, 5> item_buttons{{{2,0}, {0x800,0}, {0x400,0}, {0,1}, {0,2}}};
    const U32 slot = (item >> 16) & 255;
    if (slot == 0) return item_buttons[0]; // B is also assigned by scripted games.
    // The native item getter at 0x2190fc reads the assignments for Y, X, I and II
    // from four consecutive bytes. Check them before replaying a stored button.
    constexpr U32 equips = 0x7751d8 + 0x150;
    const auto first = m.Read(equips), rest = m.Read(equips + 4);
    if (!first || !rest) return {};
    const std::array<U32, 5> assigned{0xff, *first >> 24, *rest & 255,
                                     (*rest >> 8) & 255, (*rest >> 16) & 255};
    const U32 weapon = action == 13 ? 0xf : action - 8;
    if (slot < assigned.size() && assigned[slot] == weapon) return item_buttons[slot];
    for (unsigned i = 1; i < assigned.size(); ++i)
        if (assigned[i] == weapon) return item_buttons[i];
    // Preserve the bow slot while the equipped arrow type changes.
    if (action != 13) {
        if (slot < assigned.size() && assigned[slot] >= 1 && assigned[slot] <= 4)
            return item_buttons[slot];
        for (unsigned i = 1; i < assigned.size(); ++i)
            if (assigned[i] >= 1 && assigned[i] <= 4) return item_buttons[i];
    }
    return {};
}

struct ShoulderInput {
    U32 consumed{};
    FireButton previous{};
    U32 last_native_touch{};

    // The original item button and the firing shoulder form one held action. Emit a
    // press/release only on the first press/last release across those sources.
    void Route(FireButton target, U32 captured, U32& held, U32& fresh, U32& released, U32& touch) {
        consumed = captured & held;
        const bool down = target && consumed && (target == previous || (fresh & consumed));
        const bool was_down = target && previous == target;
        const U32 native_touch = touch;
        if (down || was_down) {
            const bool native_held = (held & target.pad) || (touch & target.touch);
            const bool native_press = (fresh & target.pad) || (touch & (target.touch << 8));
            const bool native_was_held = (native_held && !native_press) || (released & target.pad) ||
                                         (last_native_touch & target.touch);
            if (down) {
                held |= target.pad;
                touch |= target.touch;
                released &= ~target.pad;
                if (!was_down && !native_was_held) {
                    fresh |= target.pad;
                    touch |= target.touch << 8;
                }
            } else if (!native_held) {
                released |= target.pad;
            }
            if (was_down) {
                fresh &= ~target.pad;
                touch &= ~(target.touch << 8);
            }
        }
        held &= ~captured;
        fresh &= ~captured;
        released &= ~captured;
        previous = down ? target : FireButton{};
        last_native_touch = target ? native_touch & 255 : 0;
    }
};
// The fin action checks whether B is held at 0x240d78. Hold it through
// the first release, then send one release on the next physical fire press.
struct FinInput {
    static constexpr U32 B = 2, Target = 0x200;
    U32 player{}, consumed{};
    enum class Phase { Ready, Firing, Returning };
    Phase phase = Phase::Ready;

    template<class M, class R> void CatchInput(M& m, R& r) {
        r[0] = m.Read(r[0]+0x258).value_or(0); // displaced LDR r0,[r0,#0x258]
        // Only the catch calls this check after both fins have returned.
        // Let the game raise them normally without sending a global B press.
        if (phase != Phase::Returning || r[14] != CatchReadyCall+4 || r[4] != player ||
            !ThirdPersonAim::enabled || m.Read(player+0xdfc) != 0u ||
            m.Read(player+0x11e20) != ThirdPersonAim::CatchFins ||
            ThirdPersonAim::EligibleAction(m,r[5],player) != ThirdPersonAim::AimState::ReturningFins)
            return;
        r[0] = 1;
        phase = Phase::Ready;
    }

    template<class M, class R> void TargetInput(M& m, R& r) const {
        r[0] = m.Read(r[8]+0x9cc).value_or(0); // displaced LDR r0,[r8,#0x9cc]
        if (!player || phase == Phase::Returning || player != r[4] || !ThirdPersonAim::enabled ||
            (r[2] & 0x20000) || m.Read(player+0xdfc) != 0u) return;
        // Enter native parallel aim without a new L press that could grab
        // an enemy. The first-person handler checks this stance at 0x1ee258
        // and runs its own camera exit at 0x1ee32c.
        r[0] = 0;
        r[15] = 0x204bd8;
    }

    template<class M> bool Route(M& m, U32 game, U32& held, U32& fresh, U32& released) {
        using ThirdPersonAim::AimState;
        const U32 blocked = consumed;
        consumed &= held;
        held &= ~blocked;
        fresh &= ~blocked;
        released &= ~blocked;
        if (!player && !(released & B)) return blocked != 0;

        const U32 p = game ? m.Read(game+0x20dc).value_or(0) : 0;
        const auto action = ThirdPersonAim::enabled && p ? ThirdPersonAim::EligibleAction(m,game,p)
                                                        : AimState::None;
        const bool ready = action == AimState::RaisingFins || action == AimState::HoldingFins;
        const bool locked = p && m.Read(p+0xdfc) != 0u;
        // Sample the real target button before synthesizing parallel aim.
        // During flight leave movement, targeting and the catch to the game.
        if (player && player == p && action == AimState::ReturningFins &&
            phase != Phase::Ready && !locked && (held & Target)) {
            phase = Phase::Returning;
            return blocked != 0;
        }
        if (player && (player != p || phase == Phase::Returning ||
                       (!ready && action != AimState::ThrowingFins))) {
            player = 0;
            phase = Phase::Ready;
        }
        if (!player) {
            if (!ready || locked || !(released & B) || !FinCodeMatches(m)) return blocked != 0;
            player = p;
        } else if (ready && phase == Phase::Ready) {
            const U32 pressed = fresh & (B | (shoulder_fire ? RButton : 0u));
            if (pressed) {
                consumed |= pressed & held;
                held &= ~pressed;
                fresh &= ~pressed;
                phase = Phase::Firing;
                released |= B;
            }
        }
        // A manual lock acquired after the first release must not throw
        // the fins. Let the real target button control that lock.
        if (!locked) {
            held |= Target;
            released &= ~Target;
        }
        if (phase == Phase::Ready && ready) {
            held |= B;
            released &= ~B;
        }
        return true;
    }
};

struct Hook {
    U32 generation=~0u,blocked{},blocked_clicks{},previous_clicks{};
    bool map_pending{};
    ShoulderInput fire;
    FinInput fins;
    template<class M,class R> void Pad(M& m,R& r) {
        // Displaced STRH r2,[r5]. Its neighbouring bytes belong to other data.
        const auto scratch=m.Read(r[5]);if(!scratch)return;
        const U32 native=(*scratch&0xffff0000u)|(r[2]&0xffff);
        m.Write(r[5],native);
        map_pending=false;
        const U32 clicks=host_buttons.load(),pressed=host_pressed.exchange(0);
        if (r[4] != State || r[5] != Scratch) return;
        if (!enabled) {
            generation=~0u;previous_clicks=clicks;return;
        }
        auto held=m.Read(State+8),fresh=m.Read(State+12),released=m.Read(State+16);
        if(!held||!fresh||!released)return;
        U32 touch=native&0xffff;
        const U32 version=revision.load();
        bool seed=generation!=version;
        if(seed) {generation=version;blocked=*held&(ZL|ZR);blocked_clicks=clicks;previous_clicks=0;}
        blocked&=*held;
        blocked_clicks&=clicks;
        // A quick click released before the guest reads it still lasts one
        // guest frame. Holding a click creates no further press edges.
        const U32 effective=(clicks|(seed?0:pressed))&~blocked_clicks;
        const U32 new_clicks=seed?0:((effective&~previous_clicks)|(pressed&~blocked_clicks));
        const U32 released_clicks=previous_clicks&~effective;
        previous_clicks=effective;
        const auto action=[&](U32 down,U32 down_edge,U32 bit) {
            if(down)touch|=bit;
            if(down_edge)touch|=bit<<8;
        };
        action(*held&ZL&~blocked,*fresh&ZL&~blocked,1); // Item I
        action(*held&ZR&~blocked,*fresh&ZR&~blocked,2); // Item II
        action(effective&Right,new_clicks&Right,4);   // native camera action
        m.Write(Scratch,(native&0xffff0000u)|touch);
        // Consume the physical triggers so ZR cannot also modify A/D-pad or
        // suppress swimming, and ZL cannot also activate camera/arrow actions.
        // Right click inherits the existing contextual ZL input for the camera
        // and swimming in addition to the native camera flag.
        m.Write(State+8,(*held&~(ZL|ZR))|((effective&Right)?ZL:0));
        m.Write(State+12,(*fresh&~(ZL|ZR))|((new_clicks&Right)?ZL:0));
        m.Write(State+16,(*released&~(ZL|ZR))|((released_clicks&Right)?ZL:0));
        map_pending=(new_clicks&Left)!=0;
        // Rejoin native copying and usability filtering. The unfiltered
        // scratch flags remain available to the item-assignment handlers.
        r[15]=0x7cfbf0;
    }
    template<class M,class R> void Fire(M& m,R& r) {
        const auto scratch=m.Read(r[5]);
        if(!scratch)return;
        U32 touch=*scratch&0xffff;
        r[3]=touch; // displaced LDRH r3,[r5]
        if(r[4]!=State || r[5]!=Scratch)return;
        const bool check_fins = fins.player || fins.consumed ||
            (ThirdPersonAim::enabled && (m.Read(State+16).value_or(0) & FinInput::B));
        const bool pending = fire.consumed || fire.previous || fire.last_native_touch;
        if(!check_fins && !shoulder_fire && !pending)return;
        const U32 game = Gameplay(m);
        // Both layouts have resolved physical item presses by now. In particular,
        // a synthesized X/Y here cannot be reinterpreted as a ZR+X/Y item chord.
        const FireButton target=shoulder_fire ? AimButton(m,game,bool(fire.previous)) : FireButton{};
        if(!check_fins && !target && !pending)return;
        auto held=m.Read(State+8),fresh=m.Read(State+12),released=m.Read(State+16);
        if(!held||!fresh||!released)return;
        const bool routed = check_fins && fins.Route(m,game,*held,*fresh,*released);
        if(!routed && !target && !pending)return;
        // HID/IR have already applied the shoulder swap. Only logical R fires.
        const U32 captured=fire.consumed | (target ? *fresh & RButton : 0u);
        fire.Route(target,captured,*held,*fresh,*released,touch);
        m.Write(State+8,*held);
        m.Write(State+12,*fresh);
        m.Write(State+16,*released);
        m.Write(Scratch,(*scratch&0xffff0000u)|touch);
        r[3]=touch;
    }
    template<class M,class R> void Map(M& m,R& r) {
        r[15]=enabled?0x7d0708:0x7d06d4;
        const bool requested=map_pending;map_pending=false;
        if(!enabled||!requested)return;
        const U32 game=r[4];
        const auto ui=m.Read(0x72f5c0),main=m.Read(0x656b04),current=m.Read(0x72f5c4);
        const auto state=m.Read(game+0x13c);
        if(!game||(game&3)||!ui||!*ui||m.Read(*ui+0x16c)!=game||!main||!*main||
           current!=main||m.Read(0x72f5c8)!=0||!state||(*state&0xffff)!=0x0402)return;
        HudAdjustments::ToggleMinimap();
        r[0]=MinimapShortcut::Sound;r[14]=0x7d0708;r[15]=MinimapShortcut::PlaySound;
    }
};
}
