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
