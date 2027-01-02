// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <tuple>
#include "mm3d/camera_live.h"
#include "mm3d/camera_distance.h"
#include "mm3d/camera_response.h"
#include "mm3d/first_person_aim.h"
#include "mm3d/aim_reticle.h"
#include "mm3d/target_recenter.h"
using namespace MM3D::CameraLive;
namespace {
void Check(bool ok,const char* message) { if(!ok) throw std::runtime_error(message); }
struct Memory {
    std::map<U32,U32> words;
    unsigned writes{};
    std::optional<U32> Read(U32 at) {
        auto i=words.find(at); if(i==words.end()) return {}; return i->second;
    }
    bool Write(U32 at,U32 value) {
        if(!words.contains(at)) return false;
        words[at]=value; ++writes; return true;
    }
    void Float(U32 at,float v) { words[at]=std::bit_cast<U32>(v); }
    float Float(U32 at) { return std::bit_cast<float>(words.at(at)); }
    void Camera(U32 base) {
        words[CameraPointer]=base;
        words[base+4]=words[base+12]=0; words[base+8]=400; words[base+16]=240;
        Float(base+0x18,45); Float(base+0x4c,60); Float(base+0x1c,5); Float(base+0x20,20000);
        for(unsigned i=0;i<6;++i) Float(base+0x28+4*i,float(i));
        Float(base+0xd0,2.41421356f); Float(base+0xbc,2.41421356f/(400.f/240.f));
        Float(base+0x110,2.41421356f); Float(base+0xfc,2.41421356f/(400.f/240.f));
    }
    Memory() {
        words={{0x18d3cc,0xe92d4010}, {0x18d414,0xed940a06}, {0x18d428,0xed940a06},
            {0x18d448,0xed940a13}, {0x1dd0d8,0x00656b44}, {0x18d524,0x3c8efa35}};
        Camera(0x08001000);
    }
};
}
static void ThirdPersonAimChecks() {
    namespace Aim = MM3D::ThirdPersonAim;
    constexpr U32 game = 0x8000000, player = 0x8100000, sp = 0x9000000;
    constexpr U32 mode = game + 0x560, item = player + 0x1f8, flags = player + 0x11db0;
    constexpr U32 shape = player + 0xc0, focus = player + 0x48, travel = player + 0x11e34;
    Memory base;
    auto& w = base.words;
    w[game + 0x13c] = 0x402;
    w[game + 0x148] = 0x6c;
    w[game + 0x20dc] = w[game + 0x4ac] = player;
    w[game + 0x4a8] = game;
    w[game + 0xa78] = w[player + 0xdfc] = w[0x7786fc] = 0;
    // Captured after holding L then drawing the bow with Y. The target
    // button bit is set even though the focus actor is null.
    w[mode] = 0x320004;
    w[player] = 0xff020000;
    w[player + 0x1fc] = 0x04090101;
    w[flags] = 0x28008;
    w[flags + 4] = 0x120;
    w[item] = 0x09010101;
    w[shape] = 0x1234;
    w[focus] = 0;
    w[travel] = 0x4000;
    w[sp + 44] = 0x23a89c;
    w[sp + 48] = 0xabcd1000;
    base.Float(sp + 52, 5.f);
    base.Float(game + 0x80, 60.f);
    base.Float(game + 0x84, 60.f);
    std::array<U32,16> regs{};
    regs[4] = player;
    regs[5] = 0x1000;
    regs[6] = sp + 52;
    regs[7] = sp + 48;
    regs[9] = player + 0x11e00;
    regs[10] = game;
    regs[13] = sp;
    regs[15] = Aim::MovePC + 4;
    Aim::Motion motion;
    auto vanilla = [&](Memory m) {
        auto r = regs;
        Aim::Handle(m, r, Aim::MoveSVC, motion);
        Check(m.writes == 0 && r[0] == 0x1000 && r[15] == Aim::MovePC + 4, "vanilla movement replay");
    };
    const auto recenter = [&](Memory m, U32 caller) {
        std::array<U32,16> r{};
        r[0] = player;
        r[1] = game;
        r[14] = caller;
        Aim::Handle(m, r, Aim::ServiceFor(Aim::RecenterPC), motion);
        return r[15];
    };
    Check(!Aim::enabled.load(), "free third-person aiming is opt-in");
    Check(recenter(base, 0x23a910) == 0x23671c, "stock bow keeps pitch recentering");
    vanilla(base);
    Aim::enabled = true;
    {
        constexpr U32 enemy = 0x8700000, lock = player + 0xdfc, timer = player + 0x11e2c;
        auto locked = base;
        locked.words[lock] = enemy;
        locked.words[flags] = 0x8008;
        locked.words[mode] = 14;
        locked.words[timer] = 15;
        locked.words[player + 0x11dbc] = 0;
        locked.Float(game + 0x80, 0);
        locked.Float(game + 0x84, 0);
        for (U32 actor : {player, enemy}) {
            locked.Float(actor + 0x3c, actor == player ? 0.f : 100.f);
            locked.Float(actor + 0x40, actor == player ? 40.f : 140.f);
            locked.Float(actor + 0x44, 0.f);
        }
        Aim::Motion input;
        auto target = [&](Memory& test) {
            std::array<U32, 16> r{};
            r[4] = player;
            r[5] = player + 0x11000;
            r[6] = game;
            Aim::Handle(test, r, Aim::ServiceFor(Aim::TargetPC), input, 1000);
            return r[15];
        };
        Check(Aim::disable_lock_on, "better third-person aim disables lock-on by default");
        Aim::disable_lock_on = false;
        Check(target(locked) == Aim::LockedBranch && !locked.writes,
              "unchecking the option preserves native lock-on");
        Aim::disable_lock_on = true;
        Aim::enabled = false;
        Check(target(locked) == Aim::LockedBranch && !locked.writes, "hidden option stays inactive");
        Aim::enabled = true;
        for (auto [address, value] : std::initializer_list<std::pair<U32, U32>>{
                 {timer,0}, {flags,0x8000}, {flags,0x2008008}, {player+0x11dbc,enemy},
                 {game+0x148,0x20}, {game+0xa78,0x10000}, {enemy+0x40,0x7fc00000},
                 {item,0x03000000}, {lock,0}, {lock,player}}) {
            auto test = locked;
            test.words[address] = value;
            Check(target(test) == Aim::LockedBranch && !test.writes, "leave non-aim locks alone");
        }
        {
            auto riding = locked;
            riding.words[item] = 0x09000000; // B bow
            riding.words[flags] |= MM3D::PlayerStateFlags1::Riding;
            riding.words[sp + 36] = game;
            riding.words[sp + 84] = Aim::MountedAimReturn;
            Aim::disable_lock_on = false;
            Check(target(riding) == Aim::LockedBranch && !riding.writes, "mounted lock is opt-in");
            Aim::disable_lock_on = true;
            for (auto [address, value] : std::initializer_list<std::pair<U32, U32>>{
                     {timer, 0}, {flags, MM3D::PlayerStateFlags1::Riding | 0x8000}, {flags, MM3D::PlayerStateFlags1::Riding | 8},
                     {flags, MM3D::PlayerStateFlags1::Riding | 0x1008000}, {item, 0x0d010000}, {game+0x148, 0x11},
                     {player+0x11dbc, enemy}, {game+0xa78, 0x10000}}) {
                auto other = riding;
                other.words[address] = value;
                Check(target(other) == Aim::LockedBranch && !other.writes,
                      "leave riding, scripted targets and non-bow actions alone");
            }
            for (U32 action : {9, 10, 11, 12}) {
                auto bow = riding;
                bow.words[item] = action << 24;
                bow.words[timer] = 0;
                Check(target(bow) == Aim::LockedBranch && !bow.writes, "keep lock until bow draw");
                bow.words[timer] = 15;
                Check(target(bow) == Aim::ParallelBranch && !bow.words[lock] &&
                      bow.words[flags] == 0x828008 && bow.words[focus] == 0x4000e69c &&
                      bow.words[shape] == 0x1234 && bow.words[travel] == 0x4000 &&
                      !input.initial.player, "mounted handoff aims once without steering");
                bow.words[mode] = 4;
                bow.Float(enemy + 0x3c, -100);
                Check(Aim::MountedAimInput(bow, regs) && !Aim::Active(bow, game, player) &&
                      bow.words[focus] == 0x4000e69c, "mounted manual aim ignores target movement");
            }
            riding.words[mode] = 12;
            riding.Float(enemy + 0x3c, 1);
            riding.Float(enemy + 0x40, -1000);
            riding.Float(enemy + 0x44, -100);
            Check(target(riding) == Aim::ParallelBranch && riding.words[focus] == 0x55500dac,
                  "new mounted target respects horizontal and downward stops");
            Check(Aim::MountedRotation(0x7fff, 2, 0, 0x5550, 6500, 3500) == 0x80010000,
                  "mounted aim wraps across the signed heading boundary");
        }
        for (U32 action : {9, 10, 11, 12, 13, 0x12, 8}) {
            auto test = locked;
            test.words[item] = 0x03000000;
            Check(target(test) == Aim::LockedBranch, "keep the initial sword lock");
            const bool human = action >= 9 && action <= 13;
            test.words[item] = (action << 24) | (human ? 0x10000 : 0);
            test.words[player + 0x1fc] = (human ? 4u : action == 8 ? 2u : 3u) << 24;
            if (!human)
                test.words[flags] = 0x1008000;
            if (action == 8) {
                test.words[player + 0x11e20] = Aim::RaiseFins;
                test.words[MM3D::GuestAddress::HeldButtons] = 2;
                Check(target(test) == Aim::LockedBranch && !test.writes,
                      "B alone cannot redirect a lingering Zora lock");
                test.words[MM3D::GuestAddress::HeldButtons] |= Aim::TargetButton;
            }
            Check(target(test) == Aim::ParallelBranch && test.words[lock] == 0 &&
                  test.words[focus] == 0x4000e000 && test.words[shape] == 0x40001234 &&
                  test.words[travel] == 0x40004000, "existing lock sets initial pitch and yaw");
            test.words[mode] = 4;
            Check(Aim::Active(test, game, player), "handed off to manual aiming");
        }
        auto test = locked;
        test.words[mode] = 12;
        Check(target(test) == Aim::ParallelBranch, "new target while drawing");
        auto move = regs;
        test.words[focus] = 0; // First-person exit clears pitch.
        test.Float(enemy + 0x3c, -100);
        Aim::Handle(test, move, Aim::MoveSVC, input, 2000);
        test.words[MM3D::GuestAddress::MotionAndMapMode] = 0;
        test.words[Aim::GyroManager] = player;
        test.Float(Aim::GyroManager + 0x1c, 0);
        test.Float(Aim::GyroManager + 0x20, 0);
        test.Float(Aim::GyroManager + 0x40, 1);
        test.Float(Aim::GyroManager + 0x44, 1);
        test.words[mode] = 4;
        Aim::Handle(test, move, Aim::MoveSVC, input, 35000);
        Check(test.words[focus] == 0x4000e000 && !input.initial.player,
              "use the original point once, ignoring enemy movement during camera change");
        test.Float(game + 0x80, 60);
        test.Float(Aim::GyroManager + 0x1c, 1);
        Aim::Handle(test, move, Aim::MoveSVC, input, 68000);
        Check(test.words[focus] >> 16 < 0x4000 && (test.words[focus] & 0xffff) == 0xe000 + 182 &&
              test.words[lock] == 0, "stick and gyro control aim immediately after the handoff");
        for (U32 action : {Aim::ThrowFins, Aim::FinsInFlight, Aim::CatchFins}) {
            auto zora = locked;
            zora.words[item] = 0x08000401;
            zora.words[player + 0x1fc] = 0x0208044d;
            zora.words[flags] = 0x1008000;
            zora.words[player + 0x11e20] = action;
            zora.words[MM3D::GuestAddress::HeldButtons] = Aim::TargetButton;
            Check(target(zora) == Aim::LockedBranch && !zora.writes,
                  "do not redirect a committed fin throw or its return");
        }
        Aim::disable_lock_on = false;
    }
    Check(recenter(base, 0x23a910) == 0x23a910, "forward walking holds free bow pitch");
    Check(recenter(base, 0x232134) == 0x23671c, "other movement keeps recentering");
    for (auto [address,value] : std::initializer_list<std::pair<U32,U32>>{
             {mode,12}, {mode,13}, {mode,10}, {game+0xa78,0x10000}, {player+0xdfc,0x9100000},
             {flags,0x8008}, {flags,0x828008}, {flags,8}, {item,0x0e010000}, {item,0x09000000},
             {player+0x1fc,0x03000001}, {game+0x148,0x11}, {game+0x148,0x20}, {game+0x148,0x24},
             {sp+44,0x233b20}, {game+0x84,0x7fc00000}, {game+0x20dc,0}}) {
        auto m = base;
        m.words[address] = value;
        vanilla(m);
        if (address != sp+44 && address != game+0x84)
            Check(recenter(m, 0x23a910) == 0x23671c, "other actions keep normal pitch");
    }
    auto missing = base;
    missing.words.erase(focus);
    vanilla(missing);
    auto cruise = base;
    cruise.words[game+0x148] = 0;
    cruise.words[0x775204] = 0x200000;
    vanilla(cruise);
    MM3D::CameraResponse::Apply({1.f,0.f,0.f});
    {
        constexpr U32 gyro_option = 0x7781d8 + 0x520;
        constexpr U32 sensor = Aim::GyroManager;
        auto test = base;
        auto input = regs;
        test.Float(game + 0x80, 0.f);
        test.Float(game + 0x84, 0.f);
        test.words[sensor] = 0x8100000;
        test.Float(sensor + 0x40, 2.1f);
        test.Float(sensor + 0x44, 1.46f);
        const auto sample = [&](float pitch, float yaw, std::int64_t now) {
            test.Float(sensor + 0x1c, pitch);
            test.Float(sensor + 0x20, yaw);
            Aim::Handle(test, input, Aim::MoveSVC, motion, now);
        };
        test.words[gyro_option] = 0x101;
        sample(5, -10, 0);
        sample(10, 10, 33000);
        Check(test.words[focus] == 0, "motion off ignores gyro");
        test.words[gyro_option] = 0x100;
        sample(12, 179, 66000);
        Check(test.words[focus] == 0, "motion starts from current orientation");
        MM3D::CameraResponse::sensitivity = .25f;
        sample(11, -180, 99000);
        Check(test.words[focus] == ((382u << 16) | std::uint16_t(-266)) &&
              test.words[shape] >> 16 == 382 && test.words[travel] >> 16 == 382,
              "native gyro gains and wrap independent of stick sensitivity");
        MM3D::CameraResponse::sensitivity = 1.f;
        const auto steady = test.words[focus];
        sample(11, -180, 132000);
        Check(test.words[focus] == steady && !motion.yaw && !motion.pitch,
              "stationary gyro never coasts");
        sample(-20, 85, 250000);
        Check(test.words[focus] == steady, "no catch-up turn after leaving aim");
        test.Float(game + 0x80, 60.f);
        test.Float(game + 0x84, 60.f);
        sample(-19, 84, 283000);
        Check(test.words[focus] == ((U32(std::uint16_t(-720)) << 16) | std::uint16_t(-360)),
              "gyro and simultaneous stick movement add exactly once");
        Check(!Aim::GyroStep(std::numeric_limits<float>::quiet_NaN(), 1.f) &&
              Aim::GyroStep(90.f, 2.1f) == 4096, "bad sensor readings are bounded");
        test.words[player+0xdfc] = player+100;
        test.writes = 0;
        vanilla(test);
    }
    {
        namespace Input = MM3D::FirstPersonAim;
        Input::mouse.Capture(true);
        for (const auto [action, form] : std::array<std::pair<U32,U32>, 4>{
                 {{0x09010101, 4}, {0x0d010101, 4}, {0x12000000, 3}, {0x08000401, 2}}}) {
            auto test = base;
            test.words[item] = action;
            test.words[player + 0x1fc] = form << 24;
            test.words[player + 0x11e20] = Aim::HoldFins;
            test.words[MM3D::GuestAddress::HeldButtons] = Aim::TargetButton;
            test.Float(game + 0x80, 0.f);
            test.Float(game + 0x84, 0.f);
            Aim::Motion movement;
            Input::MouseTurn mouse;
            auto tick = [&](int now) {
                auto r = regs;
                Aim::Handle(test, r, Aim::MoveSVC, movement, now, &mouse);
            };
            Input::mouse.Move(100, 100);
            tick(1000);
            Check(Input::last_aim_us == 1000 && test.words[focus] == 0,
                  "entering third-person aim starts capture without a jump");
            Input::mouse.Move(2, -3);
            tick(34000);
            const auto aim = test.words[focus];
            Check(std::int16_t(aim) == -41 && std::int16_t(aim >> 16) == -27,
                  "mouse aims the bow, hookshot, bubbles and fins");
            tick(67000);
            Check(test.words[focus] == aim, "mouse movements apply only once");
            test.words[player + 0xdfc] = player + 0x800;
            Input::mouse.Move(1, 1);
            tick(100000);
            Check(Input::last_aim_us == 67000 && test.words[focus] == aim,
                  "target lock leaves free aim");
            test.words[player + 0xdfc] = 0;
            tick(200000);
            Check(test.words[focus] == aim, "discard mouse motion during a break in aiming");
        }
        Input::mouse.Capture(false);
    }
    for (U32 action = 9; action <= 13; ++action) {
        for (U32 angle = 0; angle < 65536; angle += 256) {
            auto m = base;
            auto r = regs;
            r[8] = std::int16_t(angle);
            r[5] = std::min(angle, 65536u - angle);
            m.words[item] = (action << 24) | 0x20000;
            m.words[sp + 48] = 0xabcd0000 | angle;
            Aim::Handle(m, r, Aim::MoveSVC, motion);
            Check(r[15] == 0x23c57c && m.Float(sp + 52) == 5.f, "preserve full stick speed and native pose");
            Check(m.words[sp + 48] == (0xabcd0000u | std::uint16_t(angle - 720)), "all movement headings");
            Check(m.words[flags + 4] == 0x100 && m.words[shape] == 0xfd301234 &&
                  m.words[focus] == 0xfd30fe98 && (m.words[travel] >> 16) == 0xfd30, "independent aim and travel");
            Check(r[8] == U32(std::int16_t(angle)) && Aim::ServiceFor(0x23c588) == 0,
                  "let native aiming pose return without overriding gait");
        }
    }
    for (int step : {-0x2aab, -0x1000, 0x1000, 0x2aab}) {
        U32 current = 0;
        for (int i = 1; i <= 64; ++i) {
            const U32 desired = std::uint16_t(i * step);
            current = Aim::FollowStick(current, desired);
            Check(std::abs(int(std::int16_t(desired - current))) <= std::abs(step) / 2,
                  "continuous circles follow the short arc across zero");
        }
    }
    Check(Aim::FollowStick(0x4000, 0xc000) == 0x4000, "sudden reversal keeps native braking");
    auto back = base;
    auto backward_regs = regs;
    back.words[sp + 44] = 0x2038b4;
    back.words[sp + 48] = 0xabcd8000;
    Aim::Handle(back, backward_regs, Aim::MoveSVC, motion);
    Check(back.words[travel] == 0xfd307d30, "start backward from rest without turning the body");
    auto m = base;
    auto r = regs;
    m.words[sp + 44] = 0x2038b4;
    m.words[focus] = 14395;
    m.words[0x7786fc] = 3;
    Aim::Handle(m, r, Aim::MoveSVC, motion);
    Check(m.words[sp + 48] == 0xabcd12d0 && m.words[travel] == 0x02d012d0 &&
          m.words[focus] == (720u << 16 | 14400u) &&
          m.words[flags + 4] == 0x120, "forward entry protects facing, inversion and pitch limit");
    m.Float(game + 0x80, 0.f);
    m.Float(game + 0x84, 0.f);
    m.Float(sp + 52, 0.f);
    r = regs;
    Aim::Handle(m, r, Aim::MoveSVC, motion);
    Check(m.words[focus] == (720u << 16 | 14400u), "centered stick holds aim");
    Check(m.words[sp + 48] == 0xabcd02d0, "idle direction follows aim");
    MM3D::CameraResponse::Apply({2.f,.2f,1.f});
    MM3D::FirstPersonAim::sensitivity = .25f;
    motion = {};
    m = base;
    r = regs;
    Aim::Handle(m, r, Aim::MoveSVC, motion);
    Check(motion.yaw == -719 && motion.pitch == -359, "bow shares third-person acceleration and gain");
    m.Float(game+0x80,0);
    m.Float(game+0x84,0);
    Aim::Handle(m, r, Aim::MoveSVC, motion);
    Check(motion.yaw < -600 && motion.yaw > -719, "bow coasts at configured deceleration");
    m.words[player+0xdfc] = player+100;
    Aim::Handle(m, r, Aim::MoveSVC, motion);
    Check(!motion.yaw && !motion.pitch, "enemy lock clears free aim momentum");
    MM3D::CameraResponse::Apply({});
    MM3D::FirstPersonAim::sensitivity = 1.f;

    namespace Sight = MM3D::AimReticle;
    constexpr U32 arrow = 0x8700000, col = 0x8800000;
    m = base;
    m.Camera(game+0x1f8);
    auto pos = [&](U32 at, float x, float y, float z) {
        m.Float(at,x); m.Float(at+4,y); m.Float(at+8,z);
    };
    pos(game+0x220, 0, 45, -75);
    pos(game+0x22c, 0, 45, 0);
    pos(player+0x24, 0, 0, 0);
    pos(arrow+0x24, 10, 40, 0);
    m.words[arrow] = 0xff07000f;
    m.words[arrow+28] = 2;
    m.words[arrow+0x128] = player;
    m.words[arrow+0x524] = 0x25818c;
    m.words[arrow+0x458] = 0x20;
    m.words[arrow+0x30] = 0;
    m.words[game+0xc604] = 1;
    m.words[game+0xc608] = col;
    m.words[col] = col-0x200;
    m.words[col+16] = 0x900;
    m.words[col+20] = 0x100;
    m.words[col+0x20] = 0x20;
    m.words[col+0x2c] = 0x10000;
    pos(col+0x40,12,40,0);
    pos(col+0x4c,0,20,112);
    static_assert(Sight::StrokeAlpha(0) == 0 && Sight::StrokeAlpha(132) == 132 &&
                  Sight::StrokeAlpha(212) == 255 && Sight::StrokeAlpha(255) == 255);
    Sight::Fade fade;
    Check(fade.Update(false,.1f) == 0, "reticle starts hidden");
    const auto halfway = fade.Update(true,.040f);
    Check(halfway == 128 && fade.Update(true,.040f) == 255, "reticle fades in over 80 ms");
    Check(fade.Update(false,.050f) == halfway && fade.Update(true,0.f) == halfway,
          "re-entering aim preserves current opacity");
    Check(fade.Update(true,.040f) == 255 && fade.Update(false,.100f) == 0,
          "reticle fades back out over 100 ms");
    static_assert(Sight::FullDrawAngle(0) == 0 && Sight::FullDrawAngle(500000) == 0 &&
                  Sight::FullDrawAngle(1000000) == 0);
    Sight::Sight sight;
    m.words[player+0x8e4] = m.words[player+0x12c] = 0;
    for (U32 tick = 3; tick <= 33; ++tick) {
        sight.Observe(m,game,tick,tick*1000000LL/30);
        const auto relaxed = Sight::brackets.load();
        Check(!sight.projectile && Sight::visible_frame.load() == tick &&
              relaxed.offset == Sight::RelaxedOffset && relaxed.angle == 0,
              "relaxed bow stays visible with stationary open brackets");
    }
    m.words[player+0xdfc] = col-0x200;
    sight.Observe(m,game,34);
    Check(Sight::visible_frame.load() == Sight::Hidden, "lock-on hides relaxed free aim");
    m.words[player+0xdfc] = 0;
    m.words[player+0x8e4] = m.words[player+0x12c] = arrow;
    for (bool deku : {false, true}) {
        constexpr U32 day = MM3D::GuestAddress::ActiveSave + 0x14;
        constexpr U32 round_flags = MM3D::GuestAddress::WeekEventFlags + 8;
        auto shop = m;
        shop.words[game+0x148] = 0x11;
        shop.words[item] = deku ? 0x12000301 : 0x09000101; // B
        shop.words[player+0x1fc] = deku ? 0x03120309 : 0x04090101;
        shop.words[flags] = deku ? 0x1028000 : 0x28008;
        shop.words[arrow+28] = deku ? 7 : 2;
        shop.words[player+0x11e2c] = 15;
        shop.Float(arrow+0x2ec,14.f);
        shop.words[day] = 3;
        shop.words[round_flags] = 0x81;
        Sight::Sight shooting;
        for (auto [address,value] : std::initializer_list<std::pair<U32,U32>>{
                 {day,1}, {day,2}, {round_flags,0x80}, {mode,12}, {player+0xdfc,col-0x200},
                 {game+0xa78,0x10000}, {game+0x148,0x20}, {game+0x148,0x24}, {item,0x0d010000}}) {
            auto other = shop;
            other.words[address] = value;
            vanilla(other);
            shooting.Observe(other,game,34);
            Check(Sight::visible_frame.load() == Sight::Hidden,
                  "Honey & Darling sight is limited to active third-day shooting");
        }
        Aim::enabled = false;
        vanilla(shop);
        shooting.Observe(shop,game,34);
        Check(Sight::visible_frame.load() == Sight::Hidden, "shop aiming stays opt-in");
        Aim::enabled = true;
        auto moving = shop;
        auto input = regs;
        Aim::Motion turn;
        Aim::Handle(moving,input,Aim::MoveSVC,turn);
        Check(input[15] == 0x23c57c && moving.words[focus] != 0,
              "third-day bow and bubbles accept independent stick movement");
        shooting.Observe(shop,game,34);
        Check(Sight::visible_frame.load() == 34 && shooting.projectile == arrow,
              "third-day aiming shows the projectile sight");
        auto ended = shop;
        ended.words[round_flags] &= ~1u;
        auto pending = shooting;
        pending.Release(ended,game,player,arrow,35);
        Check(!ended.writes && Sight::visible_frame.load() == Sight::Hidden,
              "round end cancels a pending shot correction");
        shooting.Release(shop,game,player,arrow,35);
        Check(shop.writes == 1 && shop.words[arrow+0x30] != 0,
              "third-day bow and bubbles use the sight on release");
    }
    {
        // HORSE0 uses the same third-person bow camera, with B as slot zero
        // and the mounted arrow variant (En_Arrow parameter 1).
        auto riding = m;
        riding.words[game+0x55c] = 4u << 16;
        riding.words[flags] = 0x828008;
        riding.words[item] = 0x09000000;
        riding.words[arrow+28] = 1;
        riding.words[player+0x11e2c] = 15;
        Sight::Sight mounted;
        Check(!Aim::Active(riding,game,player), "mounted aiming never uses the on-foot strafe helper");
        static_assert(Aim::ServiceFor(0x3ced14) == 0, "keep native mounted bow steering restriction");
        riding.words[sp+36] = game;
        riding.words[sp+84] = Aim::MountedAimReturn;
        Check(Aim::MountedAimInput(riding, regs), "mounted bow uses the right stick");
        auto first_person = riding;
        first_person.words[flags] |= 0x100000;
        Check(!Aim::MountedAimInput(first_person, regs), "first person retains normal aim controls");
        first_person = riding;
        first_person.words[sp+84] = 0x225d68;
        Check(!Aim::MountedAimInput(first_person, regs), "exclude first-person mounted aim caller");
        namespace Input = MM3D::FirstPersonAim;
        for (const auto axis : {Input::LookInputX, Input::LookInputY}) {
            auto pad = regs;
            pad[0] = game + 0x28;
            const U32 left = game + (axis == Input::LookInputX ? 0x68 : 0x6c);
            riding.Float(left, 60.f);
            const auto read = [&](U32 address) { return riding.words.at(address); };
            for (float right : {0.f, -15.f, 12.f}) {
                riding.Float(left + 0x18, right);
                const auto sample = Input::ReadAimAxis(axis, pad, read, Aim::MountedAimInput(riding, pad));
                Check(std::bit_cast<float>(sample) == right && riding.Float(left) == 60.f,
                      "mounted bow ignores the left stick without modifying the pad");
            }
        }
        {
            auto scene = riding;
            Aim::Motion sensor;
            scene.words[MM3D::GuestAddress::MotionAndMapMode] = 0;
            scene.words[Aim::GyroManager] = 1;
            scene.Float(Aim::GyroManager + 0x40, 1.f);
            scene.Float(Aim::GyroManager + 0x44, 1.f);
            scene.words[player + 0x129bc] = 0;
            scene.words[shape] = 0;
            scene.words[focus] = 0;
            const auto tick = [&](int now, float degrees) {
                scene.Float(Aim::GyroManager + 0x1c, degrees);
                scene.Float(Aim::GyroManager + 0x20, -degrees);
                auto call = regs;
                call[5] = 0x5550;
                call[6] = player + 0x12000;
                call[8] = 3500;
                call[9] = 6500;
                call[15] = Aim::MountedGyroPC + 4;
                Aim::Handle(scene, call, Aim::ServiceFor(Aim::MountedGyroPC), sensor, now);
                return call;
            };
            Check(tick(1000, 5)[15] == Aim::FinishAim && !scene.words[focus],
                  "mounted motion starts at current orientation");
            tick(34000, 6);
            Check(std::int16_t(scene.words[focus]) == 182 && std::int16_t(scene.words[focus] >> 16) == -182,
                  "mounted gyro works without first-person initialization");
            scene.words[player + 0x129bc] = 1;
            scene.words[focus] = (std::uint16_t(-21700) * 65536u) | 3450;
            tick(67000, 7);
            const auto clipped = scene.words[focus];
            Check((clipped & 0xffff) == 3500 && std::int16_t(clipped >> 16) == -0x5550,
                  "mounted gyro respects the native pitch and yaw stops");
            tick(200000, -30);
            Check(scene.words[focus] == clipped, "mounted gyro never catches up after a pause");
            scene.words[sp + 84] = 0x225d68;
            const auto call = tick(233000, -40);
            Check(call[0] == 1 && call[15] == Aim::MountedGyroPC + 4 && scene.words[focus] == clipped,
                  "first person replays the original gyro state load");
        }
        Input::State mounted_aim;
        auto idle = regs;
        std::array<U32, 64> fp{};
        idle[0] = 0; // Left stick held, right stick centered.
        idle[15] = Input::Sites[Input::IdleBranch].restoration + 4;
        mounted_aim.Apply(Input::IdleBranch, idle, fp, 1, false, true);
        Check(idle[15] == Input::Sites[Input::IdleBranch].restoration + 20,
              "left stick alone preserves the gyro reference");
        for (auto [address,value] : std::initializer_list<std::pair<U32,U32>>{
                 {mode,0}, {mode,10}, {mode,12}, {mode,13}, {player+0xdfc,col-0x200},
                 {game+0xa78,0x10000}, {game+0x148,0x20}, {flags,0x28008}, {item,0x0d000000}}) {
            auto other = riding;
            other.words[address] = value;
            Check(!Aim::MountedAimInput(other, regs), "non-bow actions keep normal stick handling");
            mounted.Observe(other,game,34);
            Check(Sight::visible_frame.load() == Sight::Hidden && !mounted.projectile,
                  "mounted sight requires an unlocked third-person bow view");
        }
        Aim::enabled = false;
        Check(!Aim::MountedAimInput(riding, regs), "right-stick-only mounted aim is opt-in");
        mounted.Observe(riding,game,34);
        Check(Sight::visible_frame.load() == Sight::Hidden, "mounted sight is opt-in");
        Aim::enabled = true;
        mounted.Observe(riding,game,34);
        Check(Sight::visible_frame.load() == 34 && mounted.projectile == arrow &&
              mounted.ray.end == 175 && Sight::brackets.load().offset == 0,
              "mounted B bow uses the centered sight and normal draw animation");
        auto cancelled = mounted;
        auto dismounted = riding;
        dismounted.words[flags] = 0x28008;
        cancelled.Release(dismounted,game,player,arrow,35);
        Check(!dismounted.writes, "dismount discards the mounted shot");
        mounted.Release(riding,game,player,arrow,35);
        Check(riding.writes == 1 && riding.words[arrow+0x30] != 0,
              "mounted release uses the displayed sight");
        riding.words[player+0x8e4] = riding.words[player+0x12c] = 0;
        mounted.Observe(riding,game,35);
        Check(Sight::visible_frame.load() == 35 && !mounted.projectile &&
              Sight::brackets.load().offset == Sight::RelaxedOffset,
              "mounted sight stays visible between shots");
        riding.words[mode] = 0;
        mounted.Observe(riding,game,36);
        Check(Sight::visible_frame.load() == Sight::Hidden, "ordinary riding hides the sight");
    }
    float previous = 1.f;
    for (U32 timer = 21; timer >= 15; --timer) {
        m.words[player+0x11e2c] = 0x14000000 | timer;
        sight.Observe(m,game,56-timer,1200000 + (21-timer)*33333);
        Check(Sight::brackets.load().angle == 0, "arcs close before they start rocking");
        const float offset = Sight::brackets.load().offset;
        Check(offset >= 0 && offset < previous && sight.ray.end == 175,
              "brackets converge without shifting aim");
        previous = offset;
    }
    m.words[player+0x11e2c] = 0x1402000f;
    sight.Observe(m,game,42,1649998);
    const auto peak = Sight::brackets.load();
    Check(previous == 0 && peak.offset == 0 && std::abs(peak.angle-.17453292f) < 1e-6f,
          "arcs reach ten degrees a quarter second after full draw");
    sight.Observe(m,game,42,1649998);
    Check(Sight::brackets.load().angle == peak.angle, "paused aim holds the arc angle");
    sight.Observe(m,game,42,2149998);
    Check(Sight::brackets.load().angle == -peak.angle, "arcs rock to the opposite side");
    Check(sight.projectile == arrow && sight.ray.end == 175, "center ray stops at near face of enemy");
    sight.Release(m,game,player,arrow,43);
    const auto rot = m.words[arrow+0x30];
    const float yaw = std::int16_t(rot>>16)*6.2831853f/65536.f;
    const float pitch = std::int16_t(rot)*6.2831853f/65536.f;
    Check(m.writes == 1 && std::abs(10 + 100*std::tan(yaw)) < .01f &&
          std::abs(5 + 100*std::tan(pitch)/std::cos(yaw)) < .01f,
          "close shot from offset bow crosses stationary center dot");
    sight.Release(m,game,player,arrow,43);
    Check(m.writes == 1, "release is consumed once");
    Check(Sight::visible_frame.load() == 42 && Sight::brackets.load().offset == Sight::RelaxedOffset &&
          Sight::brackets.load().angle == 0, "release levels and opens the brackets without blinking");
    m.words[player+0x8e4] = m.words[player+0x12c] = 0;
    sight.Observe(m,game,43,1500000);
    Check(!sight.projectile && Sight::visible_frame.load() == 43 &&
          Sight::brackets.load().offset == Sight::RelaxedOffset, "reticle stays visible between shots");
    sight.Observe(m,game,44,2000000);
    m.words[player+0x8e4] = m.words[player+0x12c] = arrow;
    m.words[player+0x11e2c] = 21;
    pos(col+0x4c,13,20,112);
    sight.Observe(m,game,45,2033333);
    Check(Sight::visible_frame.load() == 45 && Sight::brackets.load().offset == Sight::RelaxedOffset,
          "a new draw starts with open brackets");
    Check(sight.ray.end > 3000, "no snapping to adjacent or moving targets");
    sight.ray.Sphere({0,45,300},10);
    Check(sight.ray.end == 365, "sphere beneath dot");
    sight.ray.Triangle({-10,35,50},{0,55,50},{10,35,50},true);
    Check(sight.ray.end == 125, "near obstacle takes precedence");
    sight.Release(m,game,player,arrow,50);
    Check(m.writes == 1, "ignore stale HUD frame");
    sight.Observe(m,game,51);
    m.words[player+0xdfc] = col-0x200;
    sight.Release(m,game,player,arrow,52);
    Check(m.writes == 1, "enemy lock acquired before release stays native");
    m.words[player+0xdfc] = 0;
    constexpr U32 mesh = 0x8900000, verts = mesh+64, poly = verts+64;
    m.words[game+0xab0] = mesh;
    m.words[mesh+12] = 3u<<16;
    m.words[mesh+16] = 1;
    m.words[mesh+24] = verts;
    m.words[mesh+28] = poly;
    // Three packed vertices and a projectile-blocking wall at Z=50.
    m.words[verts] = 0x0023fff6;
    m.words[verts+4] = 50;
    m.words[verts+8] = 0x00320037;
    m.words[verts+12] = 0x0023000a;
    m.words[verts+16] = 50;
    m.words[poly] = 0;
    m.words[poly+4] = 0x20001;
    pos(col+0x4c,0,20,112);
    sight.Observe(m,game,53);
    sight.Release(m,game,player,arrow,54);
    Check(sight.ray.end == 125, "center ray hits scene in front of enemy");
    m.words[poly] = 0x80000000;
    sight.Observe(m,game,55);
    sight.Release(m,game,player,arrow,56);
    Check(sight.ray.end == 175, "no obstruction from projectile-transparent face");
    // Reuse the same camera and collision fixture across form changes.
    m.words[item] = 0x0d010101;
    m.words[arrow] = 0xff070032;
    const auto writes = m.writes;
    sight.Observe(m,game,60);
    sight.Release(m,game,player,arrow,61);
    Check(Aim::Active(m,game,player) && Sight::visible_frame.load() == Sight::Hidden &&
          m.writes == writes, "Hookshot uses free movement and only its native laser and release");

    m.words[item] = 0x12000301;
    m.words[player+0x1fc] = 0x03120309;
    m.words[arrow] = 0xff07000f;
    m.words[arrow+28] = 7;
    m.words[player+0x8e4] = m.words[player+0x12c] = 0;
    sight.Observe(m,game,61,0);
    Check(Sight::visible_frame.load() == 61 && Sight::brackets.load().offset == Sight::RelaxedOffset &&
          Sight::brackets.load().angle == 0, "relaxed Deku aim shows stationary open brackets");
    m.words[player+0x8e4] = m.words[player+0x12c] = arrow;
    {
        namespace D = MM3D::CameraDistance;
        namespace Wide = MM3D::Widescreen;
        constexpr U32 view = game + 0x1f8;
        constexpr U32 cam = game + 0x408;
        auto world = m;
        D::FormOffset offset;
        D::GameplayViewHandoff handoff;
        D::AimView aim_view;
        D::Vec obstruction{};
        auto entry = regs;
        entry[0] = view;
        entry[1] = sp + 0x34;
        entry[2] = sp + 0x40;
        entry[3] = sp + 0x28;
        entry[4] = cam;
        for (U32 i = sp - D::ViewScratch; i < sp + 0x4c; i += 4) world.Float(i, 0);
        world.Float(player + 0x3c, 0);
        world.Float(player + 0x40, 45);
        world.Float(player + 0x44, 0);
        D::WriteVec(world, entry[3], {0,1,0});
        world.words[cam + 0x154] = 1u << 16;
        const auto publish = [&](int us, D::Vec hit = {}, D::Vec eye = {0,45,-75}) {
            auto args = entry;
            std::array<U32,64> fp{};
            D::WriteVec(world, args[1], eye);
            D::WriteVec(world, args[2], {0,45,0});
            const auto step = [&] {
                D::Publish(world,args,fp,D::Restoration,offset,handoff,nullptr,us/33333,&aim_view,us);
            };
            step();
            if (args[15] == D::Restoration.collision && args[1] == entry[1]) {
                Check(args[1] == entry[1] && args[2] == sp - D::ViewScratch,
                      "test sideways from the final camera eye");
                args[0] = hit != D::Vec{};
                if (args[0]) {
                    D::Vec contact;
                    D::ReadVec(world, args[2], contact);
                    // The native floor probe starts five units above the requested endpoint.
                    if (hit[1] > 0) contact[1] += 5.f;
                    else contact = eye;
                    for (unsigned i = 0; i < 3; ++i) contact[i] += hit[i];
                    D::WriteVec(world, args[2], contact);
                    D::WriteVec(world, args[2] + 0xc, hit);
                }
                step();
            }
            if (args[15] == D::Restoration.collision) {
                Check(args[1] == player + 0x3c && args[2] == sp - D::ViewScratch,
                      "sweep from player focus to displayed eye");
                args[0] = obstruction != D::Vec{};
                if (args[0])
                    D::WriteVec(world,args[2],obstruction);
                step();
            }
            Check(args[13] == sp && args[15] == D::Restoration.look_at &&
                  std::equal(args.begin(), args.begin()+4, entry.begin()), "restore view call after shoulder test");
            MM3D::DekuAimFade::Publish(us/33333, 1, D::DekuFade(world, args));
            D::Vec output{}, target{};
            D::ReadVec(world,args[1],output);
            D::ReadVec(world,args[2],target);
            Check(std::abs(output[0]-target[0]-eye[0]) < .001f && std::abs(output[1]-target[1]-eye[1]+45)<.001f &&
                  std::abs(output[2]-target[2]-eye[2]) < .001f, "shoulder keeps viewing direction");
            D::WriteVec(world,view+0x28,output);
            D::WriteVec(world,view+0x34,target);
            return target;
        };
        const float full = .12f * 75 * Wide::NativeAspect / world.Float(view + 0xd0);
        Check(publish(0)[0] == 0 && std::abs(publish(75000)[0] - full/2) < .001f &&
              std::abs(publish(150000)[0] - full) < .001f, "smooth six percent shoulder framing");
        Sight::Sight deku;
        D::WriteVec(world,col+0x4c,{full,20,112});
        deku.Observe(world,game,62,150000);
        Check(std::abs(deku.ray.eye.x-full)<.001f && deku.ray.dir.z==1 && deku.ray.end==175,
              "bubble ray uses displayed shoulder view");
        Wide::enabled = Wide::supported_layout = true;
        const auto turned = publish(175000,{},{75,45,0});
        Check(std::abs(turned[2] - full / Wide::HorizontalScale) < .001f,
              "shoulder follows camera rotation and widescreen");
        Wide::enabled = Wide::supported_layout = false;
        const D::Vec low_eye{0,4,-62};
        const auto clear = publish(180000, {}, low_eye);
        Check(clear[0] > 0 && publish(185000, {0,1,0}, low_eye) == clear &&
              publish(190000, {}, low_eye) == clear, "grazing the floor preserves the full shoulder offset");
        Check(publish(200000,{-1,0,0})[0]==0 && std::abs(publish(275000)[0]-full/2)<.001f,
              "wall prevents shift and release blends back in");
        world.words[mode] = 0;
        Check(publish(300000)[0] > 0 && publish(350000)[0] == 0, "early release retraces the blend");
        world.words[mode] = 4;
        publish(400000);
        Check(publish(450000)[0] > 0, "new bubble restarts shoulder");
        world.words[player+0xdfc] = col;
        Check(publish(475000)[0]==0, "lock-on drops shoulder immediately");
        world.words[player+0xdfc] = 0;
        world.words[mode] = 12;
        obstruction = {0,45,-20};
        Check(publish(500000) == D::Vec{0,45,0}, "first person keeps native camera");
        world.words[mode] = 4;
        world.words[player+0x1fc] = 4u << 24;
        world.words[player+0x1f8] = (9u << 24) | (1u << 16);
        Check(publish(533328)[2] == 55, "bow view stops at wall without shoulder shift");
        obstruction = {};
        for (int i=17; i<=19; ++i)
            publish(i*33333);
        const auto easing = publish(20*33333);
        Check(easing[2] > 0 && easing[2] < 55, "aim camera eases back after wall");
        obstruction = {0,12,-30};
        Check(publish(21*33333,{}, {0,-10,-50})[1] == 67, "floor contact raises aiming view");
        world.words[player+0xdfc] = col;
        Check(publish(22*33333) == D::Vec{0,45,0}, "lock-on leaves native eye alone");
        world.words[player+0xdfc] = 0;
        obstruction = {0,45,-20};
        world.words[player+0x11db0] = MM3D::PlayerStateFlags1::Riding;
        Check(publish(23*33333)[2] == 55, "mounted bow uses the same sweep");
        world.words[player+0x11db0] = 0x20000;
        world.words[player+0x1f8] = (13u << 24) | (1u << 16);
        Check(publish(24*33333)[2] == 55, "hookshot uses the same sweep");
        world.words[player+0x1fc] = 2u << 24;
        world.words[player+0x1f8] = 8u << 24;
        world.words[player+0x11e20] = Aim::HoldFins;
        world.words[MM3D::GuestAddress::HeldButtons] = Aim::TargetButton;
        Check(publish(25*33333)[2] == 55, "Zora fins use the same sweep");
        world.words[player+0x11e20] = Aim::FinsInFlight;
        Check(publish(26*33333)[2] == 0, "returning fins release the camera");

        namespace Fade = MM3D::DekuAimFade;
        world.words[player+0x1fc] = 3u << 24;
        world.words[item] = 0x12u << 24;
        const auto fade = [&](int frame, D::Vec contact) {
            obstruction = contact;
            publish(frame*33333);
            return Fade::Amount(frame, 1);
        };
        const D::Vec close{0,45,-15}, floor{0,4,-18};
        Check(!fade(27, {}) && !fade(28, low_eye), "clear bubble camera keeps Deku visible");
        Check(fade(29, {0,45,-39}) == 128 && fade(30, floor) == 255,
              "Deku fades with final wall and floor distance");
        world.words[player+MM3D::LinkField::HeldActor] = world.words[player+0x12c] = 0;
        Check(fade(31, floor) == 255, "releasing a bubble stays faded while aiming");
        world.words[player+MM3D::LinkField::HeldActor] = world.words[player+0x12c] = arrow;
        Check(fade(32, close) == 255, "reloading a bubble keeps the close fade");
        Check(Fade::Amount(33, 1) == 255 && !Fade::Amount(34, 1) && !Fade::Amount(31, 1) &&
              !Fade::Amount(32, 2), "missed frames, rewinds and resets invalidate the fade");
        Aim::enabled = false;
        Check(!Fade::Amount(32, 1) && !fade(33, close), "disabling better aim clears the fade");
        Aim::enabled = true;
        int frame = 34;
        for (const auto [address, value] : std::array<std::pair<U32,U32>,7>{{
                 {mode,0}, {mode,12}, {flags,0x120000}, {player+0xdfc,col},
                 {game+0xa78,1u<<16}, {player+0x1fc,4u<<24}, {item,0}}}) {
            const auto original = world.words[address];
            Check(fade(frame++, close) == 255, "Deku can re-enter close bubble aim");
            world.words[address] = value;
            Check(!fade(frame++, close), "leaving free Deku bubble aim clears the fade immediately");
            world.words[address] = original;
        }
        Check(fade(frame++, close) == 255, "Deku starts close to the wall");
        bool partial = false;
        for (int i = 0; i < 30; ++i) {
            const auto amount = fade(frame++, {});
            partial |= amount > 0 && amount < 255;
        }
        Check(partial && !Fade::Amount(frame-1, 1), "wall recovery restores full visibility");
    }
    m.Float(arrow+0x2ec,0.f);
    sight.Observe(m,game,62,100000);
    Check(Sight::brackets.load().offset == Sight::RelaxedOffset, "bubble starts open");
    m.Float(arrow+0x2ec,7.f);
    sight.Observe(m,game,62,200000);
    Check(Sight::brackets.load().offset == Sight::BracketOffset(18) &&
          Sight::brackets.load().angle == 0, "bubble eases inward like a bow at half draw");
    sight.Observe(m,game,62,550000);
    Check(Sight::brackets.load().offset == Sight::BracketOffset(18) &&
          Sight::brackets.load().angle == 0, "paused bubble charge keeps brackets still");
    m.Float(arrow+0x2ec,13.99f);
    sight.Observe(m,game,62,600000);
    Check(Sight::brackets.load().offset > 0 && Sight::brackets.load().angle == 0,
          "a bubble that would fizzle cannot show ready");
    m.Float(arrow+0x2ec,14.f);
    sight.Observe(m,game,62,650000);
    Check(Sight::brackets.load().offset == 0 && Sight::brackets.load().angle == 0,
          "bubble finishes closing on the first fireable frame");
    m.Float(arrow+0x2ec,15.f);
    sight.Observe(m,game,63,900000);
    Check(sight.projectile == arrow && Sight::visible_frame.load() == 63 && sight.ray.end == 175 &&
          Sight::brackets.load().offset == 0 && Sight::brackets.load().angle == peak.angle,
          "held Deku bubble rocks the shared pointer around the center ray");
    m.words[arrow+28] = 2;
    sight.Release(m,game,player,arrow,63);
    Check(m.writes == writes, "a replacement arrow cannot consume a prepared bubble shot");
    m.words[arrow+28] = 7;
    m.words[arrow+0x30] = 0;
    sight.Observe(m,game,64);
    sight.Release(m,game,player,arrow,65);
    Check(m.writes == writes+1 && m.words[arrow+0x30] == rot, "bubble corrects close parallax");
    Check(Sight::brackets.load().offset == Sight::RelaxedOffset && Sight::brackets.load().angle == 0,
          "releasing a bubble restores the relaxed pointer");
    m.words[game+0xc604] = 0;
    pos(arrow+0x24,0,45,0);
    sight.Observe(m,game,66);
    sight.Release(m,game,player,arrow,67);
    Check(m.writes == writes+2 && m.words[arrow+0x30] == 0, "no arrow drop compensation on bubbles");
    m.words[item] |= 0x10000;
    Check(!Aim::Active(m,game,player), "bubble requires the Deku B action");

    m.words[item] = 0x08000401;
    m.words[player+0x1fc] = 0x0208044d;
    m.words[flags] = 0x1028000;
    m.words[player+0x8e4] = m.words[player+0x12c] = 0;
    m.words[player+0x11e20] = Aim::RaiseFins;
    m.words[MM3D::GuestAddress::HeldButtons] = 2;
    auto native_regs = regs;
    const auto before_fins = m.writes;
    Aim::Handle(m,native_regs,Aim::MoveSVC,motion);
    sight.Observe(m,game,68,0);
    Check(native_regs[15] == regs[15] && m.writes == before_fins &&
          Sight::visible_frame.load() == Sight::Hidden, "B alone keeps native movement and no cursor");
    m.words[MM3D::GuestAddress::HeldButtons] = Aim::TargetButton;
    sight.Observe(m,game,68,0);
    Check(!sight.projectile && Sight::visible_frame.load() == 68 &&
          Sight::brackets.load().offset == Sight::RelaxedOffset, "fins start with open pointer");
    m.words[player+0x11e20] = Aim::HoldFins;
    sight.Observe(m,game,69,100000);
    Check(Sight::brackets.load().offset == Sight::RelaxedOffset, "ready fins start open");
    sight.Observe(m,game,70,160000);
    Check(Sight::brackets.load().offset == Sight::RelaxedOffset*.5f &&
          Sight::brackets.load().angle == 0, "fin brackets close before rocking");
    sight.Observe(m,game,71,220000);
    Check(Sight::brackets.load().offset == 0 && Sight::brackets.load().angle == 0,
          "fin brackets close in 120 ms");
    sight.Observe(m,game,72,470000);
    Check(Sight::brackets.load().angle == peak.angle, "held fins rock the pointer");
    auto fin_regs = regs;
    Aim::Handle(m,fin_regs,Aim::MoveSVC,motion);
    const auto held_aim = m.words[focus];
    Check(held_aim != 0 && fin_regs[15] == 0x23c57c, "fins turn with the right stick");
    m.words[0x7781d8 + 0x520] = 0;
    m.words[Aim::GyroManager] = player;
    m.Float(Aim::GyroManager + 0x1c, 25.f);
    m.Float(Aim::GyroManager + 0x20, -60.f);
    m.words[player+0x11e20] = Aim::ThrowFins;
    sight.Observe(m,game,73,500000);
    fin_regs = regs;
    Aim::Handle(m,fin_regs,Aim::MoveSVC,motion);
    Check(m.words[focus] == held_aim && Sight::visible_frame.load() == Sight::Hidden,
          "freeze aim during the fin throw windup");
    for (auto step : {Aim::FinsInFlight, Aim::CatchFins}) {
        m.words[player+0x11e20] = step;
        Check(!Aim::Active(m,game,player), "flight and catch use normal movement");
    }
    m.words[player+0x11e20] = Aim::HoldFins;
    sight.Observe(m,game,90,1100000);
    Check(Sight::brackets.load().offset == Sight::RelaxedOffset && Sight::brackets.load().angle == 0,
          "readying after a catch repeats the slide even if raising was off camera");
    m.words[MM3D::GuestAddress::HeldButtons] = 0;
    sight.Observe(m,game,91,1133333);
    Check(!Aim::Active(m,game,player) && Sight::visible_frame.load() == Sight::Hidden,
          "releasing target hides the fin cursor before the camera switches back");
    m.words[MM3D::GuestAddress::HeldButtons] = Aim::TargetButton;
    m.words[player+0xdfc] = col;
    Check(!Aim::Active(m,game,player), "fin lock-on stays native");
    m.words[player+0xdfc] = 0;
    Aim::enabled = false;
    sight.Observe(m,game,57);
    Check(!sight.projectile && Sight::visible_frame.load() == Sight::Hidden, "disabled sight stays hidden");
}
static void ResponseChecks() {
    namespace Response = MM3D::CameraResponse;
    const auto step = [](int target, int current) {
        std::array<U32, 16> regs{};
        std::array<U32, 64> floats{};
        regs[0] = static_cast<U32>(target);
        regs[1] = static_cast<U32>(current);
        floats[0] = std::bit_cast<U32>(.5f);
        Response::Prepare(regs, floats);
        // Apply the game's signed halfword smoother to the prepared arguments.
        const int goal = static_cast<std::int16_t>(regs[0]);
        const int difference = static_cast<std::int16_t>(goal - current);
        if (static_cast<U32>(std::abs(difference)) < regs[2]) return goal;
        return current + static_cast<int>(.5f + difference * std::bit_cast<float>(floats[0]));
    };
    Response::Apply({});
    Check(step(1200, 0) == 600 && step(-1200, 0) == -599, "default response preserves native rounding");
    for (float sensitivity : {1.f, 1.5f}) {
        Response::Apply({sensitivity, Response::NativeTime, Response::NativeTime});
        Check(step(0, 1200) == 601 && step(0, -1200) == -600, "release keeps the native half-step");
        for (int velocity : {-1200, -2, -1, 1, 2, 1200}) {
            for (int tick = 0; tick < 30; ++tick) velocity = step(0, velocity);
            Check(velocity == 0, "a released axis reaches rest at native deceleration");
        }
    }
    Response::Apply({3.f, 0.f, 1.f});
    Check(step(1200, 0) == 3600 && step(-1200, 3600) == -3600,
          "full stick and reversal use the configured speed and acceleration");
    Check(step(0, 1200) > 600 && step(0, -1200) < -600, "long deceleration coasts in both directions");
    for (int velocity : {-3600, 3600}) {
        for (int tick = 0; tick < 100; ++tick) velocity = step(0, velocity);
        Check(velocity == 0, "coasting reaches rest in both directions");
    }
    Response::Apply({.25f, 1.f, 0.f});
    Check(step(1200, 0) > 0 && step(1200, 0) < 150, "slow acceleration and reduced sensitivity");
    Check(step(0, -200) == 0 && step(100, 200) == 25, "immediate deceleration to released or reduced stick");
    Response::Apply({});
}
static void FirstPersonAxisChecks() {
    namespace Aim = MM3D::FirstPersonAim;
    std::array<U32, 16> regs{};
    constexpr U32 pad = 0x8000100;
    for (auto step : {Aim::LookInputX, Aim::LookInputY, Aim::ZoomInputX, Aim::ZoomInputY}) {
        const bool zoom = step == Aim::ZoomInputX || step == Aim::ZoomInputY;
        const bool horizontal = step == Aim::LookInputX || step == Aim::ZoomInputX;
        regs[0] = zoom ? 0 : pad;
        regs[1] = zoom ? pad : 0;
        const U32 axis = pad + (horizontal ? 0x38 : 0x3c);
        const auto load = [&](float raw, float filtered, float right = .5f, float right_filtered = .5f) {
            return std::bit_cast<float>(Aim::ReadAimAxis(step, regs, [&](U32 address) {
                switch (address - axis) {
                case 0: return std::bit_cast<U32>(raw);
                case 8: return std::bit_cast<U32>(filtered);
                case 0x18: return std::bit_cast<U32>(right);
                case 0x20: return std::bit_cast<U32>(right_filtered);
                default: Check(false, "unexpected first-person pad or axis"); return U32{};
                }
            }));
        };
        for (float smoothing : {0.f, 25.f, 50.f, 75.f}) {
            Aim::acceleration = Aim::deceleration = smoothing;
            for (float sign : {-1.f, 1.f}) {
                const float raw = sign * 60.5f, filtered = sign * 8.5f;
                const float left = load(raw, filtered);
                Check(load(.5f, .5f, raw, filtered) == left, "either stick has the same aim response");
                Check(load(raw, filtered, raw, filtered) == left, "two sticks retain single-stick speed");
            }
        }
        for (float sign : {-1.f, 1.f}) {
            Aim::acceleration = 0; Aim::deceleration = 0;
            Check(load(sign*60.5f, sign*6.5f) == sign*60.5f, "first update uses full current stick deflection");
            Check(load(-sign*60.5f, sign*40.5f) == -sign*60.5f, "first update reverses the stick turn");
            for (float tail : {45.5f, 19.5f, 2.5f})
                Check(static_cast<int>(load(.5f, sign*tail)) == 0, "release stops even while the game's filter coasts");
            Aim::acceleration = 50;
            Check(load(sign*60.5f, sign*6.5f) == sign*6.5f && load(.5f, sign*19.5f) == .5f,
                  "zero release works independently of stock acceleration");
            Aim::deceleration = 50;
            Check(load(.5f, sign*19.5f) == sign*19.5f, "stock release preserves the native coordinate");
            Aim::acceleration = 25;
            Check(load(sign*60.5f, sign*6.5f) == sign*33.5f, "partial smoothing blends calibrated and native input");
        }
    }
    Aim::acceleration = Aim::StockSmoothing;
    Aim::deceleration = Aim::StockSmoothing;
}

static void FirstPersonChecks() {
    namespace Aim = MM3D::FirstPersonAim;
    Aim::State state;
    std::array<U32, 16> regs{};
    for (float scale : {.25f, 1.f, 3.f}) {
        Aim::sensitivity = scale;
        std::array<U32, 64> fp{};
        state.Apply(Aim::PitchGain, regs, fp, 0, false);
        Check(std::bit_cast<float>(fp[1]) == 725.f * scale, "native first-person pitch gain");
        state.Apply(Aim::YawGain, regs, fp, 0, false);
        Check(std::bit_cast<float>(fp[1]) == -715.f * scale, "native first-person yaw gain");
        for (float delta : {-20.f, 0.f, 20.f}) {
            for (auto axis : {Aim::ZoomPitch, Aim::ZoomYaw}) {
                const unsigned dst = axis == Aim::ZoomPitch ? 1 : 0;
                fp[dst] = std::bit_cast<U32>(delta);
                fp[dst+1] = std::bit_cast<U32>(800.f);
                state.Apply(axis, regs, fp, 0, false);
                Check(std::bit_cast<float>(fp[dst]) == 800.f + delta * scale,
                      "zoom scales only the stick turn relative to the current angle");
            }
        }
    }
    Aim::sensitivity = 1.f;
    std::array<U32, 64> fp{};
    std::int64_t now = 0;
    const auto turn = [&](int pitch, int yaw) {
        now += 33333;
        regs[0] = pitch; regs[1] = 1;
        state.Apply(Aim::StickPitch, regs, fp, now, true);
        const int result = std::bit_cast<int>(regs[0]);
        regs[0] = yaw; regs[1] = 1;
        state.Apply(Aim::StickYaw, regs, fp, now, true);
        return std::array<int, 2>{result, std::bit_cast<int>(regs[0])};
    };
    Aim::mouse.Capture(true);
    Check(turn(310, -125) == std::array{310, -125}, "mouse capture preserves native stick turns");
    Aim::mouse.Move(2, -3);
    Check(turn(310, -125) == std::array{269, -152}, "relative mouse and stick add on both axes");
    Check(turn(310, -125) == std::array{310, -125}, "mouse stops on the next tick");
    now += 200000;
    Aim::mouse.Move(150, 80);
    Check(turn(0, 0) == std::array{0, 0}, "reentering first person discards stale motion");
    int sum = 0;
    for (unsigned i=0; i<100; ++i) {
        Aim::mouse.Move(.01, 0);
        sum += turn(0, 0)[1];
    }
    Check(sum == -14, "fractional relative motion survives multiple native updates");
    Aim::acceleration = 70.f; Aim::deceleration = 60.f;
    const auto rise = turn(100, -100);
    const auto fall = turn(0, 0);
    Check(rise[0] > 0 && rise[0] < 100 && rise[1] == -rise[0] &&
          fall[0] > 0 && fall[0] < rise[0], "stick ramps on input and release");
    for (unsigned i=0; i<30; ++i) turn(0, 0);
    now += 200000;
    turn(0, 0);
    Aim::mouse.Move(10, 0);
    Check(turn(0, 0)[1] == -137, "mouse bypasses stick response times");
    now += 200000;
    turn(0, 0);
    Aim::mouse.Move(.5 / (65536. / 360. * .075), 0);
    turn(0, 0);
    Check(turn(0, 0)[1] == 0 && turn(0, 0)[1] == 0, "stationary mouse stays still at a rounding boundary");
    Aim::acceleration = Aim::StockSmoothing; Aim::deceleration = Aim::StockSmoothing;
    fp[17] = std::bit_cast<U32>(150.f);
    const auto zoom_step = [&] {
        now += 33333;
        fp[1] = std::bit_cast<U32>(20.f); fp[2] = std::bit_cast<U32>(100.f);
        state.Apply(Aim::ZoomPitch, regs, fp, now, true);
        const float pitch = std::bit_cast<float>(fp[1]);
        fp[0] = std::bit_cast<U32>(-20.f); fp[1] = std::bit_cast<U32>(100.f);
        state.Apply(Aim::ZoomYaw, regs, fp, now, true);
        return std::array{pitch, std::bit_cast<float>(fp[0])};
    };
    Aim::mouse.Move(0, 75);
    Check(zoom_step() == std::array{632.f, 80.f}, "stick-to-zoom handoff keeps pending mouse counts");
    Aim::mouse.Move(10, -10);
    Check(zoom_step() == std::array{52.f, 12.f}, "magnification reduces only the added mouse step");
    // Model the native idle branch immediately after the ordinary aim turn.
    // With the physical stick neutral, each mouse turn must still advance the
    // gyro reference. Idle ticks must retain it until the next tiny correction.
    const U32 branch = Aim::Sites[Aim::IdleBranch].restoration;
    int heading = 0, reference = 0;
    const auto idle_tick = [&](double dx) {
        Aim::mouse.Move(dx, 0);
        const int yaw = turn(0, 0)[1];
        heading += yaw;
        regs[0] = 1; regs[15] = branch + 4;
        state.Apply(Aim::IdleBranch, regs, fp, now + 10, true);
        if (regs[15] == branch + 4) reference = heading;
        else Check(regs[15] == branch + 20, "native idle branch target");
        heading = reference;
    };
    idle_tick(0);
    for (int burst = 1; burst <= 3; ++burst) {
        for (int i=0; i<100; ++i) idle_tick(.01);
        for (int i=0; i<120; ++i) idle_tick(0);
        Check(heading == -std::lround(burst * 65536. / 360. * .075),
              "slow mouse-only aim resumes after idle and holds its heading");
    }
    for (int sign : {-1, 1}) {
        const auto sample = [&](int raw, int averaged, float rise, float fall) {
            return sign * Aim::CirclePadSample(sign * raw, sign * averaged, rise, fall);
        };
        Check(sample(90,30,0,50)==90 && sample(90,30,25,50)==60 &&
              sample(90,30,50,50)==30 && sample(90,30,100,50)==30, "below stock reduces startup averaging");
        Check(sample(0,60,50,0)==0 && sample(0,60,50,25)==30 && sample(0,60,50,50)==60,
              "release averaging is independent of startup");
        Check(sample(-60,30,0,50)==-60 && sample(60,60,0,0)==60, "reversal and held input");
    }
    Aim::mouse.Capture(false);
}

static void RecenterChecks() {
    namespace T = MM3D::TargetRecenter;
    Memory m;
    constexpr U32 play = 0x8000000, cam = play+0x408, player = 0x8010000;
    m.words[cam+0xa0] = play;
    m.words[play+0xa78] = 0;
    m.words[play+0x20dc] = m.words[cam+0xa4] = player;
    m.words[player+0xdfc] = 0;
    m.words[cam+0x158] = 10;
    m.words[cam+0x24] = 0x2012003c;
    Check(T::EntryTicks(m,cam,9) == 9, "native timing by default");
    T::enabled = true;
    Check(T::EntryTicks(m,cam,9) == 4, "ordinary no-target recenter uses OoT3D's four camera ticks");
    Check(T::EntryTicks(m,cam,30) == 30, "long scripted turn is preserved");
    for (U32 mode : {0u,9u,11u,14u,17u,31u}) {
        m.words[cam+0x158] = mode;
        Check(T::EntryTicks(m,cam,9) == 9, "only parallel targeting uses faster yaw");
    }
    m.words[cam+0x158] = 10;
    m.words[player+0xdfc] = 0x8020000;
    Check(T::EntryTicks(m,cam,9) == 9, "targeted actor keeps native timing");
    m.words[player+0xdfc] = 0;
    m.words[play+0xa78] = 1u<<16;
    Check(T::EntryTicks(m,cam,9) == 9, "subcamera handoff keeps native timing");
    m.words[play+0xa78] = 0;
    m.words[cam+0x24] = 0x2008003c;
    Check(T::EntryTicks(m,cam,9) == 9, "fixed-angle parallel camera keeps native timing");
    T::enabled = false;
}
static void DistanceChecks() {
    namespace D = MM3D::CameraDistance;
    Memory m;
    constexpr U32 play = 0x8000000, cam = play + 0x408, player = 0x8010000;
    constexpr U32 modes = 0x8020000, params = 0x8030000, sp = 0x8040000;
    m.words[0x656b04] = m.words[0x72f5c4] = 0x8050000;
    m.words[play + 0x13c] = 0x402;
    m.words[play + 0xa78] = 0;
    m.words[play + 0x20dc] = m.words[cam + 0xa4] = player;
    m.words[player]=0x020000;
    m.words[cam + 0xa0] = play;
    m.words[cam + 0x154] = 1u << 16;
    m.words[cam + 0x158] = 31;
    m.words[0x667894 + 12 + 8] = modes;
    m.words[modes] = 0xa0002;
    m.words[modes + 4] = params;
    m.words[params + 8] = 2u << 16 | 300;
    m.words[player + 0x1fc] = 4u << 24;
    m.words[player + 0x11db0] = m.words[player + 0x11db8] = 0;
    for (U32 a = sp - 0x38; a < sp + 0x4c; a += 4) m.Float(a, 0.f);
    m.Float(sp + 0x3c, 100.f);
    for (unsigned i = 0; i < 3; ++i) m.Float(player + 0x3c + 4*i, 0.f);
    std::array<U32,16> r{};
    std::array<U32,64> fp{};
    r[0] = play + 0x1f8; r[1] = sp + 0x34; r[2] = sp + 0x40; r[3] = sp + 0x28;
    r[4] = cam; r[13] = sp;
    const auto entry = r;
    D::FormOffset offset;
    D::GameplayViewHandoff view;
    D::multiplier = 2.f;
    D::Publish(m, r, fp, D::Restoration,offset,view);
    Check(r[15] == D::Restoration.collision && m.Float(r[2] + 8) == 200.f,
          "the scaled eye goes through native wall collision");
    m.Float(r[2] + 8, 140.f); // wall clips the requested 200-unit radius
    D::multiplier = 1.f; // changing the setting during a query must still unwind it
    D::Publish(m, r, fp, D::Restoration,offset,view);
    Check(r[13] == sp && r[15] == D::Restoration.look_at && r[14] == D::Restoration.publish + 4 &&
          std::equal(r.begin(), r.begin() + 4, entry.begin()) && m.Float(sp + 0x3c) == 140.f,
          "view receives the wall-tested eye and original aim");
    r = entry;
    const auto writes = m.writes;
    D::Publish(m, r, fp, D::Restoration,offset,view);
    Check(m.writes == writes && r[15] == D::Restoration.look_at, "1x runs the native view call directly");
    D::Vec at{}, eye{0,0,100};
    for (unsigned mode : {0u, 31u}) {
        m.words[cam + 0x158] = mode;
        eye = {0,0,100};
        Check(D::AdjustEye(m, cam, .5f, at, eye) && eye[2] == 50.f, "half-distance follow and orbit");
    }
    m.words[cam + 0x158] = 14;
    eye = {0,0,100};
    Check(D::AdjustEye(m, cam, 2.f, at, eye) && std::abs(eye[2]-292.8f) < .01f,
          "targeting protects Link's configured depth");
    eye = {0,0,400};
    Check(!D::AdjustEye(m, cam, 2.f, at, eye), "wider native lock-on framing is retained");
    for (unsigned mode : {6u, 11u, 12u, 13u}) {
        m.words[cam + 0x158] = mode;
        Check(!D::AdjustEye(m, cam, 2.f, at, eye), "first-person and dialogue cameras retain native framing");
    }
    // Follow can publish a longer camera ray even though the orbit that the
    // C-stick will inherit has already settled. Replay the four recorded forms.
    struct FollowSample { U32 form; float follow, orbit; };
    for (const auto sample : {FollowSample{4,178.25f,156.16f}, {2,254.98f,232.04f},
                              {1,271.66f,248.32f}, {3,161.09f,135.68f}, {0,380.f,350.f}}) {
        m.words[player+0x1fc] = sample.form << 24;
        for (unsigned i=0;i<3;++i) {
            m.Float(cam+0x50+4*i,0);
            m.Float(cam+0x74+4*i,i==2 ? sample.orbit : 0);
            m.Float(cam+0x5c+4*i,i==2 ? sample.follow : 0);
        }
        for (U32 mode : {0u,31u}) {
            m.words[cam+0x158] = mode;
            eye = {0,0,sample.follow};
            Check(D::AdjustEye(m,cam,1.f,at,eye,true) && std::abs(eye[2]-sample.orbit)<.001f,
                  "follow and C-stick entry use the same per-form orbit");
            Check(!D::AdjustEye(m,cam,1.f,at,eye,true),"settled C-stick framing stays steady");
            eye = {0,0,sample.follow};
            Check(D::AdjustEye(m,cam,1.5f,at,eye,true) && std::abs(eye[2]-1.5f*sample.orbit)<.001f,
                  "manual distance scales the matched orbit once");
        }
    }
    // From the actual publish hook, cover a shortened eye, direction of view,
    // interrupted collision return and the live checkbox at the default 1x.
    m.words[cam+0x158]=0;
    m.Float(cam+0x64,60.f);
    r=entry;
    m.Float(sp+0x34,84.f);m.Float(sp+0x3c,112.f);
    MM3D::FormCamera::use_c_stick_distance=true;
    D::Publish(m,r,fp,D::Restoration,offset,view);
    Check(r[15]==D::Restoration.collision && std::abs(m.Float(r[2])-36.f)<.001f &&
          std::abs(m.Float(r[2]+8)-48.f)<.001f,"matched eye respects native wall distance and view direction");
    MM3D::FormCamera::use_c_stick_distance=false;
    D::Publish(m,r,fp,D::Restoration,offset,view);
    Check(r[15]==D::Restoration.look_at && r[13]==sp,"disabling while applying a matched view restores the stack");
    m.words[play+0x148]=17;
    m.words[0x667894+17*12+8]=modes; // Dungeon follow row.
    D::form_percent[1]=-10;
    D::form_percent[2]=-20;
    D::form_percent[3]=25;
    unsigned tick=100;
    auto publish=[&](U32 index,U32 form,U32 setting,U32 mode,float native,float expected,float wall=70.f,float aim=0.f) {
        const U32 camera=cam+index*0x198;
        m.words[play+0xa78]=index<<16;
        m.words[camera+0xa0]=play;
        m.words[camera+0xa4]=index?0:player; // a subcamera may aim at another subject
        m.words[player+0x1fc]=form<<24;
        m.words[camera+0x154]=setting<<16;m.words[camera+0x158]=mode;
        D::WriteVec(m,sp+0x34,{0,0,native});D::WriteVec(m,sp+0x40,{0,0,aim});
        r=entry;r[4]=camera;
        D::Publish(m,r,fp,D::Restoration,offset,view,nullptr,tick);
        if(expected==native) {
            Check(r[15]==D::Restoration.look_at && m.Float(sp+0x3c)==native,"unmodified eye reaches view directly");
        } else {
            Check(r[15]==D::Restoration.collision && std::abs(m.Float(r[2]+8)-expected)<.002f,
                  "gameplay eye uses the expected form distance");
            m.Float(r[2]+8,wall);r[0]=1;
            D::Publish(m,r,fp,D::Restoration,offset,view,nullptr,tick);
            Check(r[13]==sp && r[0]==entry[0] && m.Float(sp+0x3c)==wall,"wall-tested result returns to original view");
        }
    };
    auto ramp=[&](U32 index,U32 form,U32 setting,U32 mode,float native,float from,float to) {
        for(unsigned i=0;i<=8;++i,++tick) {
            const float t=float(i)/8;
            publish(index,form,setting,mode,native,native*(1.f+(from+(to-from)*t*t*(3-2*t))/100.f));
        }
    };
    ramp(0,1,1,0,269.83f,0,-10);
    for(float radius:{272.45f,276.11f,280.44f,312.56f,453.2f})
        publish(0,1,80,0,radius,radius);
    tick+=40;
    ramp(0,1,1,21,186.2f,0,-10);
    publish(0,1,1,21,186.2f,167.58f);
    publish(0,1,1,10,271.5f,244.35f);
    ramp(0,2,1,31,232.6f,-10,-20);
    // Replay the captured TALK -> slot 1 RCIRC0 -> main TALK sequence.
    // Even with every distance adjustment enabled the original eye reaches
    // LookAt directly, without issuing a second orbit collision query.
    D::multiplier=1.5f;
    MM3D::FormCamera::use_c_stick_distance=true;
    publish(0,2,1,11,207.32f,207.32f);
    for(unsigned i=0;i<118;++i,++tick)publish(1,2,64,0,15.9978f,15.9978f);
    for(float radius:{12.9f,42.f,163.4f})publish(0,2,1,11,radius,radius);
    publish(1,2,1,0,90,90); // A scripted slot can borrow an ordinary follow row.
    m.words[player+0x11db0]=0x20000000;
    publish(0,2,1,0,90,90); // A script freezes the player on the main camera.
    m.words[player+0x11db0]=0;
    D::multiplier=1.f;
    MM3D::FormCamera::use_c_stick_distance=false;
    publish(0,2,1,6,5,5);
    const float zora_goal=*MM3D::FormCamera::NormalRadius(m,1,player,2);
    for(float progress:{0.f,.1f,.5f,1.f}) {
        publish(0,2,1,31,std::lerp(5.f,zora_goal,progress),std::lerp(5.f,zora_goal*.8f,progress));
        ++tick;
    }
    for(U32 mode:{0u,2u,21u,26u,31u})publish(0,2,1,mode,205,164);
    D::multiplier=1.5f;
    publish(0,2,1,0,200,240);
    D::multiplier=1.f;
    publish(1,2,27,1,30,30);
    publish(1,2,27,1,203.84f,203.84f);
    for(unsigned i=0;i<=8;++i,++tick)publish(1,3,27,1,60,60);
    const float deku_goal=*MM3D::FormCamera::NormalRadius(m,1,player,3);
    publish(0,3,1,0,deku_goal,deku_goal*1.25f);
    publish(0,3,17,31,135.68f,169.6f);
    D::form_percent[3]=0;
    ramp(0,3,1,31,200,25,0);
    publish(0,3,1,6,5,5);
    publish(0,3,1,0,15.5f,15.5f);
    publish(0,3,1,31,205,205);
    publish(1,3,27,1,30,30);
    // Replay every source/destination, including a form swap first observed on
    // release. Goron -> Deku held the outgoing shot for 46 ticks in the capture.
    m.words[params+8]=2u<<16|320;
    for(unsigned form=0;form<5;++form)for(unsigned dest=0;dest<5;++dest) {
        if(dest==form)continue;
        for(bool late_swap:{false,true}) {
            offset={};
            const float native=form==1?248.23657f:*MM3D::FormCamera::NormalRadius(m,1,player,form);
            const int outgoing=form==1?-17:20;
            D::form_percent[form]=outgoing;
            const int incoming=dest==3?0:-5;
            D::form_percent[dest]=incoming;
            const float goal=*MM3D::FormCamera::NormalRadius(m,1,player,dest);
            const float end=goal*(1.f+incoming/100.f);
            ramp(0,form,1,31,native,0,float(outgoing));
            publish(1,form,27,1,30,30);
            publish(1,form,27,1,native,native);
            for(unsigned i=0;i<46;++i,++tick)publish(1,late_swap?form:dest,27,1,native,native);
            for(float progress:{0.f,.02f,.1f,.25f,.5f,.8f,1.f}) {
                const float expected=std::lerp(native,end,progress);
                publish(0,dest,1,late_swap?0:31,std::lerp(native,goal,progress),expected);
                ++tick;
            }
            publish(0,dest,1,31,160,160*(1.f+incoming/100.f));
        }
    }
    // The first roll after an entrance changed the follow goal from 248.32 to
    // 130.56 while the eye was still moving outward. Keep the previous offset
    // on that frame, then complete the normal blend. Cover uncurling as well.
    for (U32 mode : {0u, 31u}) for (int preference : {-17, 20}) for (bool curled : {false, true}) {
        offset = {};
        view = {};
        D::form_percent[1] = preference;
        m.words[player+0x11db8] = curled ? MM3D::PlayerStateFlags3::GoronCurled : 0;
        m.words[player+0x11db0] = 0x20000000;
        constexpr float entry_radius = 209.58f;
        publish(0,1,1,0,entry_radius,entry_radius);
        m.words[player+0x11db0] = 0;
        const float goal = *MM3D::FormCamera::NormalRadius(m,1,player,1);
        const float native = curled ? 150.f : 246.78f;
        const float visible = std::lerp(entry_radius, goal * (1.f + preference / 100.f),
                                        (native - entry_radius) / (goal - entry_radius));
        ++tick;
        publish(0,1,1,mode,native,visible,visible);
        ++tick;
        m.words[player+0x11db8] ^= MM3D::PlayerStateFlags3::GoronCurled;
        ramp(0,1,1,mode,curled ? 149.f : 248.33f,(visible / native - 1.f) * 100.f,float(preference));
        m.words[player+0x11db8] = 0;
    }
    // On mask removal FREECAMERA published an adjusted eye, then the player
    // locked and NORMAL published nearly the same native pose for one tick.
    // The TRANSFORM subcamera opened on the following tick.
    for (const auto& [form,native,eye_drift,aim_drift] : {
             std::tuple{1u,248.30f,.19f,.03f}, std::tuple{2u,232.90f,.04f,.42f}}) {
        for (U32 mode : {0u,31u}) for (int preference : {-17,20}) {
            offset={};view={};
            D::form_percent[form]=preference;
            ramp(0,form,1,mode,native,0,float(preference));
            const float requested=native*(1.f+preference/100.f);
            const float visible=requested-4.f; // include a wall-shortened eye
            publish(0,form,1,mode,native,requested,visible);
            ++tick;
            m.words[player+0x11db0]=0x30000002;
            publish(0,form,1,0,native+eye_drift,visible,visible,aim_drift);
            ++tick;
            publish(1,form,27,1,30.f,30.f);
            ++tick;
            publish(1,form,27,1,native,native);
            m.words[player+0x11db0]=0;
        }
        // A script that moves the main camera on the same follow row also
        // releases the inherited pose, even if the unscaled eye stays still.
        offset={};view={};D::form_percent[form]=-17;
        ramp(0,form,1,0,native,0,-17);
        m.words[player+0x11db0]=0x30000002;
        publish(0,form,1,0,native,native,70.f,8.f);
        m.words[player+0x11db0]=0;
    }
    // The three maze entries in the Goron capture switch the shop's free
    // camera to a player-follow row. The active form percentage spans both.
    m.words[0x667894+0x3f*12+8]=modes;
    m.words[0x667894+0x39*12+8]=modes;
    for (U32 form : {1u,2u}) {
        offset={};view={};
        const int preference=form==1?-17:20;
        D::form_percent[form]=preference;
        const float scale=1.f+preference/100.f;
        ramp(0,form,0x3f,31,250.f,0,float(preference));
        for (const auto& [outside,inside] : {std::pair{253.835f,257.623f},
                                            std::pair{229.807f,231.768f},
                                            std::pair{248.190f,250.525f}}) {
            publish(0,form,0x3f,31,outside,outside*scale,outside*scale);
            ++tick;
            publish(0,form,0x39,0,inside,inside*scale,inside*scale);
            ++tick;
            publish(0,form,0x3f,0,outside,outside*scale,outside*scale);
            ++tick;
        }
        m.words[player+0x11db0]=0x20000000;
        publish(0,form,0x39,0,250.f,250.f); // Script takes control on the same row.
        m.words[player+0x11db0]=0;
        publish(1,form,0x39,0,180.f,180.f);
    }
    // The sign capture jumped from the tested Goron eye (205.33) to the
    // original 247.36 on the first TALK frame, before the lens moved.
    m.words[modes+11*8]=0x000d000e;
    m.words[cam+0xbc]=0x8051000;
    m.words[cam+0x2c]=30;
    for(int preference:{-17,25}) {
        offset={};view={};
        D::form_percent[1]=preference;
        ramp(0,1,1,31,245.70f,0,float(preference));
        const float shown=preference<0?205.33f:289.f;
        publish(0,1,1,31,247.36f,247.36f*(1.f+preference/100.f),shown);
        ++tick;
        m.words[cam+0x170]=0;
        publish(0,1,1,11,247.36f,shown,shown);
        m.words[cam+0x170]=1u<<16;
        for(unsigned left=30;left>0;--left) {
            ++tick;
            m.words[cam+0x4c]=left;
            const float weight=float(left*(left+1))/(30*31);
            const float native=std::lerp(179.39f,247.36f,weight);
            const float expected=std::lerp(179.39f,shown,weight);
            publish(0,1,1,11,native,expected,expected);
        }
        ++tick;
        m.words[cam+0x4c]=0;
        publish(0,1,1,11,179.39f,179.39f);
        publish(1,1,64,0,15.9978f,15.9978f);
    }
    // In the entrance capture the held eye and gameplay eye before scaling
    // were identical. The target travels independently throughout the shot.
    D::form_percent[1]=-17;
    offset={};view={};
    const U32 fixed_modes=modes+0x800;
    m.words[0x667894+80*12+8]=fixed_modes;m.words[fixed_modes]=0x0004002b;
    ramp(0,1,1,0,271.52f,0,-17);
    publish(0,1,1,0,271.52f,225.3616f,225.3616f);
    for(unsigned i=0;i<33;++i) {
        ++tick;
        publish(0,1,80,0,271.52f,225.3616f,225.3616f,-5.f*i);
    }
    ++tick;
    publish(0,1,80,0,100.f,100.f); // A new fixed point belongs to the game.
    // The shutter holds the outgoing gameplay eye for 17 frames, then cuts
    // across the doorway. A small movement of the aim is already visible
    // on the first held frame in the Goron capture.
    const U32 shutter_modes=fixed_modes+0x100;
    m.words[0x667894+8*12+8]=shutter_modes;m.words[shutter_modes]=0x00030046;
    for(U32 form:{1u,2u}) {
        offset={};view={};
        D::form_percent[form]=form==1?-17:20;
        const float native=251.49798f;
        const float requested=native*(1.f+D::form_percent[form].load()/100.f);
        const float shown=form==1?208.74332f:279.f; // A wall clips the wider Zora orbit.
        ramp(0,form,17,31,native,0,float(D::form_percent[form].load()));
        publish(0,form,17,31,native,requested,shown);
        m.words[cam+0x170]=1u<<16;
        for(unsigned i=0;i<17;++i) {
            ++tick;
            publish(0,form,8,0,native,shown,shown,.033f);
        }
        ++tick;
        m.words[cam+0x170]=2u<<16;
        publish(0,form,8,0,native,native); // The new phase owns even an identical eye.
        ++tick;
        publish(0,form,8,0,-179.2f,-179.2f);
    }
    // Spring water locks Goron for the scoop while the same free camera runs.
    // The first get-item frame copies that pose before moving to its own shot.
    offset={};view={};
    ramp(0,1,17,31,248.3f,0,-17);
    m.words[player+0x11db0]=0x30000000;
    for(unsigned i=0;i<67;++i,++tick)
        publish(0,1,17,31,248.3f,206.089f,206.089f);
    r=entry;r[4]=cam+0x198;
    m.words[play+0xa78]=1u<<16;
    m.words[r[4]+0xa0]=play;m.words[r[4]+0xa4]=0;
    m.words[r[4]+0x154]=21u<<16;m.words[r[4]+0x158]=0;
    D::WriteVec(m,sp+0x34,{0,0,248.3f});
    D::Publish(m,r,fp,D::Restoration,offset,view,nullptr,tick++);
    Check(r[15]==D::Restoration.look_at && std::abs(m.Float(sp+0x3c)-206.089f)<.002f,
          "an inherited pickup eye keeps the last wall-tested gameplay position");
    publish(1,1,21,0,170.4f,170.4f);
    publish(1,1,21,0,70.29f,70.29f);
    m.words[player+0x11db0]=0;
    for(auto& value:D::form_percent)value=0;
    // Exercise both sides of the free-orbit wall query with native registers.
    m.words[play+0xa78]=0;
    m.words[cam+0x158]=31;
    m.words[play+0x148]=7;
    m.words[player]=0x020000;
    m.Float(cam+0x10,2.f);
    for(unsigned i=0;i<3;++i)m.Float(cam+0x50+4*i,0.f);
    D::WallRecovery recovery;
    auto query=[&](unsigned tick,float obstruction,bool enabled=true) {
        r[1]=cam+0x50; r[2]=sp+0x18; r[4]=cam; r[13]=sp;
        D::WriteVec(m,r[2],{0,0,200});
        D::OrbitQuery(m,r,fp,recovery,tick,true,enabled);
        Check(r[0]==cam,"native wall query keeps camera argument");
        const float request=m.Float(sp+0x20);
        const bool hit=obstruction<request;
        r[0]=hit;
        if(hit)m.Float(sp+0x20,obstruction);
        D::OrbitQuery(m,r,fp,recovery,tick,false,enabled);
        Check(fp[0]==std::bit_cast<U32>(2.f),"native collision return restores S0");
        return r[0]?m.Float(sp+0x20):200.f;
    };
    Check(query(1,300)==200 && query(2,70)==70,"clear orbit and immediate obstruction");
    Check(query(3,300)==70 && query(4,300)==70 && query(5,300)==72.5f,"wall release holds then eases outward");
    Check(query(6,32)==32 && query(7,300)==32,"new wall wins during recovery");
    Check(query(8,300,false)==200 && query(9,300)==200,"disabling pullback clears recovery");
    query(10,40);
    Check(query(13,300)==200,"missing free-camera updates do not bridge a handoff");
    m.words[cam + 0x158] = 0;
    m.words[play + 0xa78] = 1u << 16;
    Check(!D::AdjustEye(m, cam, 2.f, at, eye), "a subcamera owns the screen");
}
int main() {
 try {
    RecenterChecks();
    ThirdPersonAimChecks();
    ResponseChecks();
    FirstPersonAxisChecks();
    FirstPersonChecks();
    DistanceChecks();
    Memory m; Engine engine;
    Service(m,nullptr,12345);
    const auto sampled=GetSnapshot();
    Check(sampled.valid && sampled.sampled_at_ms==12345 && sampled.eye[0]==0 && sampled.target[0]==3,
          "CPU camera snapshot publishes its sample time and direct eye/target readings");
    Check(m.writes==0,"timestamped camera sampling is read-only");
    Check(engine.Tick(m,55.f).active && m.writes==0,"inspection does not modify camera state");
    {
        Memory scripted;
        constexpr U32 base=0x08001000;
        // Actual vertical lens terms from the Song of Time falling sequence.
        // Reconstruct their native FOV without changing any projection values.
        for(const float lens : {2.423694849f,.9494589567f,.5159825087f,
                               .1044527665f,.04366129637f,.06434336305f}) {
            const float fov=2.f*std::atan(1.f/lens)*180.f/3.14159265358979323846f;
            scripted.Float(base+0x18,fov);scripted.Float(base+0x4c,fov);
            scripted.Float(base+0xd0,lens);
            const auto snapshot=engine.Tick(scripted,45.f);
            Check(snapshot.valid,"Song of Time wide-angle camera remains available for interpolation");
            Check(std::abs(snapshot.matrix_fov-fov)<.001f && snapshot.fov==fov,
                  "native cutscene FOV is reported without clamping");
        }
        Check(scripted.writes==0,"wide-angle snapshot validation is read-only");
        for(const U32 offset : {0x18u,0x4cu}) {
            for(const float invalid : {0.f,-1.f,180.f,181.f,
                    std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
                scripted.Camera(base);scripted.Float(base+offset,invalid);
                Check(!engine.Tick(scripted,45.f).valid,"degenerate and nonfinite FOV still rejected");
            }
        }
        scripted.Camera(base);scripted.Float(base+0x18,175.f);
        scripted.Float(base+0x1c,0.f);
        Check(!engine.Tick(scripted,45.f).valid,"wide-angle camera still requires valid clipping");
        scripted.Camera(base);scripted.Float(base+0x18,175.f);
        scripted.Float(base+0xd0,-.04366129637f);
        Check(!engine.Tick(scripted,45.f).valid,"wide-angle camera still requires positive projection");
    }
    {
        Memory cutscene;
        constexpr U32 context=0x08010000,game=0x08020000,projection=0x08001000;
        cutscene.words[0x72f5c0]=context;cutscene.words[context+0x16c]=game;
        cutscene.words[game+0x13c]=4<<8;cutscene.words[game+0xa78]=0;
        cutscene.words[game+0x408+0xa0]=game;
        cutscene.words[game+0x408+0x154]=9<<16;
        SetFov(65.f);SetCutsceneFov(49.f);
        Check(ConfiguredFov(cutscene,projection)==49.f,"existing cutscene default preserved");
        for(float fov:{45.f,60.f,70.f}) {
            SetCutsceneFov(fov);
            Check(ConfiguredFov(cutscene,projection)==fov,"scripted camera uses independent slider");
            Check(desired_fov.load()==65.f,"cutscene slider leaves gameplay setting alone");
            cutscene.words[game+0x408+0x154]=10<<16;
            Check(ConfiguredFov(cutscene,projection)==fov,"FREE0 camera uses cutscene slider too");
            cutscene.words[game+0x408+0x154]=0;
            Check(ConfiguredFov(cutscene,projection)==65.f,"gameplay keeps its configured FOV");
            cutscene.words[game+0x408+0x154]=9<<16;
        }
        SetCutsceneFov(45.f);
        const auto bits=std::bit_cast<U32>(40.f);
        Check(ProjectionValue(bits,ConfiguredFov(cutscene,projection))==bits,
              "45-degree cutscene setting preserves native animated lens exactly");
        Check(ConfiguredFov(cutscene,projection+4)==65.f,"other projections keep existing selection");
        // Last gameplay view and first FREE0 view at the Snowhead pillar strike.
        const std::array<float,6> last{472.48257f,727.67365f,31.240818f,278.2795f,665.f,-3.4614856f};
        const std::array<float,6> copied{472.48257f,727.67365f,31.240818f,278.29968f,665.0159f,-3.4266472f};
        const auto pose=[&](const auto& sample) {
            for(unsigned i=0;i<sample.size();++i)cutscene.Float(projection+0x28+4*i,sample[i]);
        };
        ProjectionHandoff handoff;
        cutscene.words[game+0x408+0x154]=50<<16;
        pose(last);
        Check(ConfiguredFov(cutscene,projection,&handoff,1)==65.f,"record gameplay lens at pillar");
        cutscene.words[game+0xa78]=1<<16;
        cutscene.words[game+0x5a0+0xa0]=game;
        cutscene.words[game+0x5a0+0x154]=10<<16;
        pose(copied);
        for(unsigned tick=2;tick<17;++tick)
            Check(ConfiguredFov(cutscene,projection,&handoff,tick)==65.f,"copied pillar view retains gameplay lens");
        auto changed_lens=handoff;
        cutscene.Float(projection+0x18,46.f);
        Check(ConfiguredFov(cutscene,projection,&changed_lens,17)==45.f,"scripted lens motion takes ownership");
        cutscene.Float(projection+0x18,45.f);
        cutscene.Float(projection+0x28,480.f);
        Check(ConfiguredFov(cutscene,projection,&handoff,17)==45.f,"scripted camera movement takes ownership");
        pose(copied);
        Check(ConfiguredFov(cutscene,projection,&handoff,18)==45.f,"scripted shot stays independent");
        SetCutsceneFov(100.f);Check(desired_cutscene_fov.load()==70.f,"cutscene FOV upper bound");
        SetCutsceneFov(0.f);Check(desired_cutscene_fov.load()==45.f,"cutscene FOV lower bound");
        SetCutsceneFov(std::numeric_limits<float>::quiet_NaN());
        Check(desired_cutscene_fov.load()==49.f,"invalid cutscene setting restores default");
        Check(cutscene.writes==0,"cutscene selection never changes guest camera data");
        SetFov(45.f);
    }
    m.words[CameraPointer]=0;
    Check(engine.Tick(m,55.f).active,"projection hook does not wait for published camera");
    m.words[0x18d414]=0;
    Check(!engine.Tick(m,55.f).active,"unsupported code rejected");
    for(float target : {46.f,55.f,65.f}) {
        const float result=std::bit_cast<float>(ProjectionValue(std::bit_cast<U32>(45.f),target));
        Check(std::abs(result-target)<.0001f,"normal gameplay maps to selected FOV");
    }
    Check(ProjectionInstruction(0x18d448,0xed940a13)==0xed940a13,"auxiliary projection untouched");
    Check(ProjectionInstruction(0x18d414,0)==0,"unexpected instruction never replaced");
    const auto native=std::bit_cast<U32>(40.f);
    Check(ProjectionValue(native,45.f)==native,"reset exactly preserves native FOV");
    std::cout<<"PASS projection selection, code guards, reset and no pointer dependency\n";
 } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
