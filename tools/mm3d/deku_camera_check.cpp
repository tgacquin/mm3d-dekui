// clang++ -std=c++20 -Isrc tools/mm3d/deku_camera_check.cpp -o /tmp/deku-camera-check
#include <cassert>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include "mm3d/form_camera.h"
using MM3D::CameraLive::U32;
struct Memory {
    std::unordered_map<U32,U32> words;
    std::optional<U32> Read(U32 p){auto i=words.find(p);return i==words.end()?std::nullopt:std::optional<U32>(i->second);}
    void Write(U32 p,U32 v){assert(words.contains(p));words[p]=v;}
};
static void FreeCameraChecks() {
    namespace F=MM3D::FormCamera;namespace C=MM3D::CameraLive;
    const U32 ctx=0x900000,game=0xa00000,actor=0xb00000,cam=game+0x408,modes=0xc00000,stack=0xd00000;
    Memory base;
    base.words={{0x72f5c0,ctx},{ctx+0x16c,game},{game+0x13c,0x400},{game+0xa78,0},
        {game+0x20dc,actor},{game+0x148,1},{actor,0x20000},{actor+0x1fc,3u<<24},
        {actor+0xdfc,0},{actor+0x11db0,0},{actor+0x11db8,0x2000},{actor+0x94,0},
        {cam+0xa0,game},{cam+0xa4,actor},{cam+0x158,31},{cam+0x170,0x10000},
        {cam+0x110,std::bit_cast<U32>(79.82338f)},{cam+0xf0,std::bit_cast<U32>(134.71121f)}};
    for(U32 setting:{1u,50u})base.words[0x667894+setting*12+8]=modes;
    for(U32 mode:{0u,1u,5u}) {
        const U32 p=modes+0x100+mode*0x40;
        base.words[modes+mode*8]=0xa0002;base.words[modes+mode*8+4]=p;
        base.words[p+8]=0x20140;base.words[p+28]=0x70000|(mode==5?80:45);
    }
    const auto lens=[&](Memory& m){return std::bit_cast<float>(*m.Read(cam+0x110));};
    // Scene 27: the stick interrupted the fall at 61.968 degrees, three
    // ticks before touchdown. Try either side of that timing with and without L.
    for(bool target:{false,true}) for(unsigned delay=1;delay<=30;++delay) {
        Memory m=base;
        F::ArrivalLens arrival;
        F::DekuFreeCamera deku;
        m.words[game+0x148]=27;m.words[cam+0x154]=50u<<16;
        m.words[cam+0x158]=5;m.words[actor+0x11db0]=0x40000;
        for(unsigned axis=0;axis<3;++axis) {
            m.words[cam+0x74+axis*4]=std::bit_cast<U32>(axis==0?131.46f:0.f);
            m.words[cam+0x50+axis*4]=0;
        }
        const auto request=[&](U32 next) {
            const U32 previous=m.words[cam+0x158];
            arrival.Observe(m,cam,next);
            deku.Observe(m,cam,previous,next);
            m.words[cam+0x158]=next;
            m.words[cam+0x170]=previous==next?1u<<16:0;
        };
        if(target) {
            request(31);
            deku.Step(m,cam);arrival.Step(m,cam);
            assert(deku.armed && !arrival.wide_return && lens(m)==79.82338f);
            m.words[actor+0x11db0]=0x68000;request(25);
            m.words[actor+0x11db0]=0x40000;request(5);
        }
        m.words[actor+0x11db8]=0;
        m.words[cam+0x110]=std::bit_cast<U32>(79.793655f);
        const auto next_lens=[](float fov){return fov-45.f<.1f?45.f:fov+(45.f-fov)*.05f;};
        for(unsigned tick=0;tick<delay;++tick) {
            if(tick==17){m.words[actor+0x94]=0x83;m.words[actor+0x11db0]=0;}
            const float before=lens(m);
            request(tick<17?1:0);
            assert(lens(m)==before);
            m.words[cam+0x110]=std::bit_cast<U32>(next_lens(before)); // native follow
        }
        if(delay==14)assert(std::abs(lens(m)-61.967995f)<.001f);
        for(unsigned frame=0;frame<130;++frame) {
            if(delay+frame==17){m.words[actor+0x94]=0x83;m.words[actor+0x11db0]=0;}
            request(31);
            const float expected=next_lens(lens(m));
            deku.Step(m,cam);arrival.Step(m,cam);
            assert(lens(m)==expected);
        }
        assert(lens(m)==45.f);
    }
    // Scene 27: pushing a block reached 70 degrees, then the stick took over
    // for 114 frames. All forms share the same push/pull camera mode.
    for (U32 form = 0; form <= 4; ++form) for (bool direct : {true, false}) {
        Memory m=base;
        F::ArrivalLens arrival;
        m.words[actor+0x1fc]=form<<24;
        m.words[game+0x148]=27;
        m.words[actor+0x94]=0x281;m.words[actor+0x11db8]=0;
        m.words[cam+0x154]=50u<<16;m.words[cam+0x158]=24;
        m.words[cam+0x110]=std::bit_cast<U32>(70.f);
        for(unsigned axis=0;axis<3;++axis) {
            m.words[cam+0x74+axis*4]=std::bit_cast<U32>(axis==0?84.8f:0.f);
            m.words[cam+0x50+axis*4]=0;
        }
        const auto pushing=m.words;
        arrival.Observe(m,cam,24);
        assert(m.words==pushing && !arrival.wide_return);
        if(!direct) {
            arrival.Observe(m,cam,0);
            assert(m.words==pushing);
            m.words[cam+0x158]=0;m.words[cam+0x110]=std::bit_cast<U32>(68.75f);
        }
        for(unsigned frame=0;frame<114;++frame) {
            arrival.Observe(m,cam,31);
            m.words[cam+0x158]=31;m.words[cam+0x170]=frame?1u<<16:0;
            auto expected=m.words;
            const float current=lens(m);
            expected[cam+0x110]=std::bit_cast<U32>(current-45.f<.1f?45.f:current+(45.f-current)*.05f);
            arrival.Step(m,cam);
            assert(m.words==expected);
        }
        assert(lens(m)==45.f);
        assert(std::abs(std::bit_cast<float>(C::ProjectionValue(m.words[cam+0x110],62.f))-62.f)<.001f);
    }
    // Scene 34. Charge released into parallel mode. The game deferred four
    // stick requests before handing the camera over at 63.26005 degrees.
    for (U32 form : {4u, 0u}) {
        Memory m = base;
        const auto bits = [](float value) { return std::bit_cast<U32>(value); };
        m.words[actor+0x1fc] = form << 24;
        m.words[actor+0x11db8] = 0;
        m.words[actor+0x94] = 0x81;
        m.words[game+0x148] = 34;
        m.words[cam+0x154] = 1u << 16;
        m.words[cam+0x158] = 17;
        m.words[cam+0x110] = bits(67.96398f);
        for (unsigned axis = 0; axis < 3; ++axis) {
            m.words[cam+0x74+axis*4] = bits(axis == 0 ? 168.72f : 0.f);
            m.words[cam+0x50+axis*4] = 0;
        }
        F::ArrivalLens arrival;
        m.words[actor+0x11db0] = 0x29000;
        arrival.Observe(m, cam, 31);
        assert(!arrival.wide_return); // Still charging.
        m.words[actor+0x11db0] = 0x28000;
        arrival.Observe(m, cam, 10);
        m.words[cam+0x158] = 10;
        m.words[actor+0x11db0] = 0;
        m.words[cam+0x110] = bits(66.936905f);
        for (int guard = 0; guard < 5; ++guard) {
            auto rejected = arrival;
            auto other = m;
            if (guard == 0) rejected = {}; // Ordinary parallel view.
            if (guard == 1) other.words[actor+0xdfc] = actor;
            if (guard == 2) other.words[game+0x148]++;
            if (guard == 3) other.words[cam+0x110] = bits(70.f);
            if (guard == 4) other.words[actor+0x1fc] = 2u << 24;
            rejected.Observe(other, cam, 31);
            assert(!rejected.wide_return);
        }
        for (float native : {66.936905f, 65.95501f, 65.01625f, 64.11834f, 63.26005f}) {
            m.words[cam+0x110] = bits(native);
            arrival.Observe(m, cam, 31);
            assert(lens(m) == native);
        }
        m.words[cam+0x158] = 31;
        for (unsigned frame = 0; frame < 110; ++frame) {
            m.words[cam+0x170] = frame ? 1u << 16 : 0;
            if (frame) arrival.Observe(m, cam, 31);
            auto expected = m.words;
            const float fov = lens(m);
            expected[cam+0x110] = bits(fov - 45.f < .1f ? 45.f : fov + (45.f - fov) * .05f);
            arrival.Step(m, cam);
            assert(m.words == expected);
        }
        assert(lens(m) == 45.f);
        assert(std::abs(std::bit_cast<float>(C::ProjectionValue(m.words[cam+0x110],65.f))-65.f)<.001f);
    }
    // Palace uses one follow setting. The grotto accepts the stick in setting
    // 17 and switches to 67 before the first orbit update. Offsets are synthetic.
    for(const auto [request_setting,orbit_setting]:{std::pair{1u,1u},{50u,50u},{17u,67u}})
    for(bool transition:{false,true}) {
        Memory m=base;F::DekuFreeCamera camera;
        const auto bits=[](float value){return std::bit_cast<U32>(value);};
        m.words[actor+0x94]=0x81;m.words[actor+0x11db8]=0;
        m.words[cam+0x158]=0;m.words[cam+0x154]=45u<<16;
        camera.Observe(m,cam,0,31);camera.Observe(m,cam,0,0);
        for(U32 row:{request_setting,orbit_setting})m.words[0x667894+row*12+8]=modes;
        m.words[cam+0x154]=request_setting<<16;m.words[cam+0x170]=(transition?20u:1u)<<16;
        m.words[cam+0xf0]=bits(115.94781f);m.words[game+0x84]=bits(-90.f);
        m.words[cam+0xe4]=bits(.01f);m.words[cam+0xe0]=bits(.001f);
        m.words[cam+0xf8]=bits(12);m.words[cam+0xfc]=bits(request_setting==17?5.f:55.f);m.words[cam+0x100]=bits(-15);
        camera.Observe(m,cam,0,31);m.words[cam+0x158]=31;m.words[cam+0x170]=0;
        m.words[cam+0x154]=orbit_setting<<16;
        for(unsigned tick=0;tick<80;++tick) {
            camera.Observe(m,cam,31,31);camera.Step(m,cam);
            m.words[stack+4]=0xbeef0000u|tick; // pitch and yaw already resolved by the stick
            std::array<U32,64> fp{};fp[0]=bits(180);fp[18]=bits(36);fp[19]=bits(-7);
            if(transition&&tick==1) {
                for(unsigned interrupt=0;interrupt<5;++interrupt) {
                    auto other=m;auto copy=camera;auto registers=fp;
                    if(interrupt==0)other.words[actor+0x94]=0; // ledge
                    if(interrupt==1)other.words[actor+0x11db8]=0x2200; // flower
                    if(interrupt==2)other.words[actor+0xdfc]=actor+0x8000; // target
                    if(interrupt==3)other.words[game+0x148]++; // new scene
                    if(interrupt==4)other.words[cam+0x154]=45u<<16; // scripted view
                    const auto before=other.words;copy.Step(other,cam);
                    copy.Distance(other,cam,registers,stack);
                    assert(!copy.recover_arrival_aim&&other.words==before);
                }
            }
            auto expected=m.words;camera.Distance(m,cam,fp,stack);
            assert(std::abs(std::bit_cast<float>(fp[0])-135.68f)<.001f);
            for(U32 offset:{0xf8u,0xfcu,0x100u}) {
                const float goal=offset==0xfc?29.f:0.f,rate=offset==0xfc?.001f:.01f;
                const float old=std::bit_cast<float>(expected[cam+offset]);
                const float adjusted=std::bit_cast<float>(m.words[cam+offset]);
                const float next=adjusted+(goal-adjusted)*rate;
                if(transition&&std::abs(goal-old)>=.1f)
                    assert(std::abs(next-(old+(goal-old)*.1f))<.0001f);
                else assert(old==adjusted);
                expected[cam+offset]=m.words[cam+offset]=bits(next);
            }
            assert(m.words==expected); // no writes to angles, distance, or lens
            m.words[cam+0x170]=1u<<16;
        }
        assert(!camera.recover_arrival_aim);
    }
    // Playground launch: the released target bit survives mode 5 -> 31.
    // Exercise the mode observer, entry and distance hooks in guest order.
    {
        Memory flight=base;
        const auto bits=[](float v){return std::bit_cast<U32>(v);};
        const U32 view=game+0x1f8;
        const float pose[]{-56.85842f,224.90372f,1006.0407f,-97.38462f,189.92569f,923.0769f};
        flight.words[C::CameraPointer]=view;
        for(unsigned i=0;i<6;++i)flight.words[view+0x28+4*i]=bits(pose[i]);
        flight.words[0x667894+17*12+8]=modes;
        flight.words[cam+0x154]=17u<<16;flight.words[cam+0x158]=5;flight.words[cam+0x170]=0x10008;
        flight.words[actor+0x11db0]=0x40000;flight.words[actor+0x11db8]=0x2200;
        flight.words[cam+0xf0]=bits(103.62797f);flight.words[cam+0x14]=0;flight.words[stack+4]=0x12340000;
        F::DekuFreeCamera pending;pending.Observe(flight,cam,5,31);
        for(unsigned scenario=0;scenario<9;++scenario) {
            auto m=flight;auto camera=pending;
            m.words[cam+0x158]=31;m.words[cam+0x170]=8;
            switch(scenario) {
            case 1:m.words[actor+0xdfc]=actor+0x400;break; // real target before entry
            case 2:m.words[actor+0x11db0]|=0x20000;break; // parallel targeting
            case 3:m.words[actor+0x94]=1;break;
            case 4:m.words[game+0x148]++;break;
            case 5:m.words[cam+0x154]=50u<<16;break;
            case 6:m.words[cam+0x170]=0x10008;break; // entry already passed
            case 7: // dialogue exits through mode 11
                camera={};m.words[cam+0x158]=11;camera.Observe(m,cam,11,31);
                m.words[cam+0x158]=31;break;
            case 8:m.words[actor+0x1fc]=4u<<24;break;
            }
            auto expected=m.words;camera.Step(m,cam);
            if(scenario){assert(m.words==expected);continue;}
            expected[cam+0x170]=0;
            assert(m.words==expected && camera.armed);
            F::Hook hook;std::array<U32,64> fp{};
            fp[0]=bits(190.84607f);fp[2]=bits(.8f);
            hook.Distance(m,cam,fp);camera.Distance(m,cam,fp,stack);
            const float previous=std::bit_cast<float>(fp[1]),rate=std::bit_cast<float>(fp[2]);
            const float next=previous+(std::bit_cast<float>(fp[0])-previous)*rate;
            assert(std::abs(next-107.4742f)<.001f);
            assert((m.words[stack+4]>>16)==0x1234 && std::abs(int(m.words[stack+4]&65535)-3778)<4);
            m.words[cam+0x170]=8;
            camera.Step(m,cam);assert(m.words[cam+0x170]==8); // only the observed handoff
        }
    }
    // Replay the last flower view, the first horizontal nudge, and vertical
    // steering back through the standing limit. Also release petals while high.
    for(bool release:{false,true}) {
        Memory m=base;F::DekuFreeCamera correction;F::Hook hook;
        constexpr U32 view=game+0x1f8;
        const std::array<float,6> pose={-113.6643f,-951.664f,2120.9653f,-133.32634f,-1053.1334f,2055.953f};
        for(unsigned i=0;i<pose.size();++i)m.words[view+0x28+i*4]=std::bit_cast<U32>(pose[i]);
        m.words[C::CameraPointer]=view;m.words[cam+0x154]=50u<<16;m.words[cam+0x158]=5;
        m.words[cam+0x110]=std::bit_cast<U32>(79.722f);
        correction.Observe(m,cam,5,31);m.words[cam+0x158]=31;
        if(!release) {
            auto vertical=correction;auto first=m;vertical.Step(first,cam);
            const int inherited=vertical.carried_pitch.value();
            first.words[cam+0x14]=static_cast<U32>(static_cast<std::uint16_t>(-300))<<16;
            first.words[stack+4]=0xabcd18e3;
            std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(227.49765f);
            hook.Distance(first,cam,fp);vertical.Distance(first,cam,fp,stack);
            assert(first.words[stack+4]==(0xabcd0000u|static_cast<U32>(inherited-300)));
            first.words[actor+0xdfc]=0xb10000;vertical.Step(first,cam);
            assert(!vertical.carried_pitch&&!vertical.easing_flight_distance);
        }
        float radius=115.208916f;int previous_pitch=0;
        for(unsigned tick=0;tick<100;++tick) {
            if(release&&tick==3){m.words[actor+0x11db8]=0;m.words[actor+0x94]=1;}
            correction.Step(m,cam);
            const int step=release||tick<2?0:tick==2?350:-600;
            const U32 yaw=(0x5555u+tick)<<16;
            m.words[cam+0x14]=static_cast<U32>(static_cast<uint16_t>(step))<<16;
            const int native_pitch=std::clamp(previous_pitch+step,-5461,6371);
            m.words[stack+4]=yaw|static_cast<uint16_t>(native_pitch);
            m.words[cam+0xf0]=std::bit_cast<U32>(radius);
            std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(227.49765f);fp[2]=std::bit_cast<U32>(.8f);
            hook.Distance(m,cam,fp);correction.Distance(m,cam,fp,stack);
            radius+=(std::bit_cast<float>(fp[0])-radius)*std::bit_cast<float>(fp[2]);
            const int pitch=static_cast<int16_t>(m.words[stack+4]);
            assert((m.words[stack+4]&0xffff0000u)==yaw);
            if(tick==0)assert(pitch>10200&&pitch<10260&&std::abs(radius-117.66545f)<.001f);
            if(tick==1||tick==2)assert(pitch==previous_pitch);
            if(tick>=3&&!release)assert(pitch==std::max(previous_pitch-600,-5461));
            if(tick>=3&&release)assert(pitch<=previous_pitch&&pitch>=6371);
            if(!release||tick<3)assert(lens(m)==79.722f);
            previous_pitch=pitch;
        }
        assert(!correction.carried_pitch&&!correction.easing_flight_distance);
        assert(std::abs(radius-135.68f)<.01f);
        if(release)assert(previous_pitch==6371);
        m.words[stack+4]=0x555518e3; // full upward input, already clamped by native code
        std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(227.49765f);
        correction.Distance(m,cam,fp,stack);assert(m.words[stack+4]==0x555518e3);
    }
    // The transformation capture keeps the main camera in setting 1. Free
    // stick asks for increasing distances as pitch rises, up to 227.49765.
    {
        Memory m=base;m.words[cam+0x154]=1u<<16;
        m.words[actor+0x94]=0x81;m.words[actor+0x11db8]=0;
        F::DekuFreeCamera correction;
        const auto check=[&](float request,float target) {
            correction.Step(m,cam);
            const auto before=m.words;std::array<U32,64> fp{};
            fp.fill(0x40404040);fp[0]=std::bit_cast<U32>(request);
            F::Hook hook;hook.Distance(m,cam,fp);auto expected=fp;
            correction.Distance(m,cam,fp,stack);
            assert(std::abs(std::bit_cast<float>(fp[0])-target)<.001f);
            expected[0]=fp[0];assert(fp==expected&&m.words==before);
        };
        m.words[actor+0x1fc]=4u<<24;check(156.16f,156.16f);
        m.words[actor+0x1fc]=3u<<24;
        for(float request:{172.5f,176.4f,227.49765f,110.f})check(request,135.68f);
        m.words[actor+0x94]=0;check(176.f,135.68f); // step off a ledge
        m.words[actor+0x11db8]=0x200;check(110.f,110.f); // flight can request a closer orbit
        m.words[actor+0x94]=1;check(175.f,175.f); // flower flag persists through touchdown
        m.words[actor+0x11db8]=0;check(175.f,135.68f);
        const U32 other=modes+0x400;
        m.words[0x667894+50*12+8]=other;m.words[other]=0xa0018;
        m.words[other+4]=other+0x100;m.words[other+0x108]=0x201b0;
        m.words[cam+0x154]=50u<<16;check(227.49765f,135.68f);
        m.words[actor+0xdfc]=0xb10000;check(175.f,175.f);
        m.words[actor+0xdfc]=0;m.words[cam+0x154]=27u<<16;check(175.f,175.f);
    }
    // Scene 112. The stick first moved five frames before the first water
    // bounce. Compare entering free camera then, on a bounce, or on land.
    for (bool target_first : {false, true}) for (int stick_start : {-1, 0, 5, 13, 29, 39}) {
        Memory m = base;
        F::DekuFreeCamera deku;
        F::Hook hook;
        m.words[game+0x148] = 112;
        m.words[0x667894+81*12+8] = modes;
        m.words[cam+0x154] = 81u << 16;
        m.words[cam+0x110] = std::bit_cast<U32>(45.f);
        m.words[actor+0x11db8] = 0;
        m.words[actor+0x94] = 0x81;
        const auto request = [&](U32 next) {
            const U32 previous = m.words[cam+0x158];
            deku.Observe(m,cam,previous,next);
            m.words[cam+0x158] = next;
            m.words[cam+0x170] = previous == next ? 1u << 16 : 0;
        };
        if (target_first) {
            m.words[actor+0x11db0] = 0x28000;
            request(MM3D::CamMode::Parallel);
            m.words[actor+0x11db0] = 0;
            request(0);
        }
        float radius = 104.6744f;
        for (int frame = -1; frame <= 41; ++frame) {
            const bool airborne = frame >= 0 && frame < 40;
            m.words[actor+0x11db0] = airborne ? 0x40000 : 0;
            m.words[actor+0x11db8] = airborne && frame >= 5 ? 0x200000 : 0;
            const bool bounce = frame == 5 || frame == 16 || frame == 28;
            m.words[actor+0x94] = !airborne ? 0x83 : bounce ? 0x60 : 0;
            if (frame < stick_start) {
                request(airborne ? 1 : 0);
                continue;
            }
            request(MM3D::CamMode::Free);
            m.words[cam+0xf0] = std::bit_cast<U32>(radius);
            const auto before = m.words;
            deku.Step(m,cam);
            std::array<U32,64> fp{};
            fp[0] = std::bit_cast<U32>(frame == 0 ? 216.90463f : 227.49765f);
            fp[2] = std::bit_cast<U32>(.8f);
            hook.Distance(m,cam,fp);
            deku.Distance(m,cam,fp,stack);
            const auto goal = std::bit_cast<float>(fp[0]);
            assert(std::abs(goal-135.68f) < .001f);
            assert(std::bit_cast<float>(fp[1]) == radius && std::bit_cast<float>(fp[2]) == .8f);
            assert(m.words == before && !deku.armed);
            radius += (goal-radius)*.8f;
        }
    }
    // A direct lock release can leave the old target bit on the outgoing
    // camera. Only apply the hop distance if free camera actually takes over.
    for (bool reacquired : {false, true}) {
        Memory m = base;
        F::DekuFreeCamera deku;
        m.words[cam+0x154] = 1u << 16;
        m.words[cam+0x158] = MM3D::CamMode::Parallel;
        m.words[cam+0x170] = 0x10008;
        m.words[actor+0x11db0] = 0x40000;
        m.words[actor+0x11db8] = 0x200000;
        deku.Observe(m,cam,MM3D::CamMode::Parallel,MM3D::CamMode::Free);
        m.words[cam+0x158] = MM3D::CamMode::Free;
        m.words[cam+0x170] = reacquired ? 8 : 0;
        std::array<U32,64> fp{};
        fp[0] = std::bit_cast<U32>(227.49765f);
        deku.Step(m,cam);
        deku.Distance(m,cam,fp,stack);
        const float expected = reacquired ? 227.49765f : 135.68f;
        assert(std::abs(std::bit_cast<float>(fp[0])-expected) < .001f);
    }
    // Four ledge jumps in the setting-50 capture. The pitch-based request
    // varies in the air, while the lens, follow target and native rate hold.
    {
        Memory m=base;F::DekuFreeCamera correction;
        m.words[cam+0x154]=50u<<16;m.words[cam+0x110]=std::bit_cast<U32>(45.f);
        const auto sample=[&](U32 ground,U32 flags,float request,float target) {
            m.words[actor+0x94]=ground;m.words[actor+0x11db8]=flags;
            const auto before=m.words;correction.Step(m,cam);
            std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(request);
            fp[1]=std::bit_cast<U32>(135.68f);fp[2]=std::bit_cast<U32>(.8f);
            auto expected=fp;correction.Distance(m,cam,fp,stack);
            assert(std::abs(std::bit_cast<float>(fp[0])-target)<.001f);
            expected[0]=fp[0];assert(fp==expected&&m.words==before);
        };
        sample(0,0,178.f,178.f); // an airborne camera with no preceding ground orbit
        for(float request:{178.38f,218.66f,218.70f,188.10f}) {
            sample(0x81,0,178.f,135.68f);
            sample(0,0x200000,request,135.68f);
            sample(0,0,request,135.68f);
            sample(0x83,0x100000,request,135.68f);
        }
        m.words[cam+0x154]=1u<<16;sample(0,0,200.f,135.68f);
        m.words[actor+0xdfc]=0xb10000;sample(0,0,200.f,200.f);
        m.words[actor+0xdfc]=0;sample(0,0,200.f,200.f);
        sample(0x81,0,200.f,135.68f);
        correction.Observe(m,cam,31,0);sample(0,0,200.f,200.f);
    }
    for(U32 setting:{1u,50u})for(float zoom:{45.f,65.f,70.f}) {
        Memory m=base;m.words[cam+0x154]=setting<<16;F::DekuFreeCamera correction;
        const auto before=m.words;correction.Step(m,cam);assert(correction.armed&&m.words==before);
        // Captured free-camera requests grow to227.5; native flight tops out
        // at135.68. Replace only S0 and leave all guest memory untouched.
        for(float request:{189.76141f,214.f,227.49765f,100.f}) {
            std::array<U32,64> fp;fp.fill(0x12345678);fp[0]=std::bit_cast<U32>(request);
            auto expected=fp;expected[0]=std::bit_cast<U32>(std::min(request,135.68f));
            correction.Distance(m,cam,fp,stack);
            assert(std::abs(std::bit_cast<float>(fp[0])-std::bit_cast<float>(expected[0]))<.0001f);
            expected[0]=fp[0];assert(fp==expected&&m.words==before);
        }
        // Runtime order: replay the displaced S1 load, then adjust S0 before
        // native smoothing. The recorded ~134.7 orbit must not jump to168.
        std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(227.49765f);
        F::Hook hook;hook.Distance(m,cam,fp);correction.Distance(m,cam,fp,stack);
        const float previous=std::bit_cast<float>(fp[1]),target=std::bit_cast<float>(fp[0]);
        assert(previous==134.71121f&&previous+(target-previous)*.38902783f<135.68f);
        // Reproduce fall while remaining in mode31, then land mid-recovery.
        m.words[actor+0x11db8]=0;
        float expected=79.82338f;
        for(unsigned update=0;update<130;++update) {
            if(update==14)m.words[actor+0x94]=1;
            const auto old=m.words;auto wanted=old;
            expected=expected-45<.1f?45:expected+(45-expected)*.05f;
            correction.Step(m,cam);wanted[cam+0x110]=std::bit_cast<U32>(expected);
            assert(m.words==wanted&&std::abs(lens(m)-expected)<.0001f);
            if(update==0)assert(lens(m)<79&&correction.recovering); // before landing
            const float output=std::bit_cast<float>(C::ProjectionValue(*m.Read(cam+0x110),zoom));
            assert(output>=zoom-.0001f);
            if(expected==45)assert(std::abs(output-zoom)<.0001f);
            // The free camera keeps the follow target through this flower descent.
            std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(227.49765f);
            hook.Distance(m,cam,fp);correction.Distance(m,cam,fp,stack);
            assert(std::abs(std::bit_cast<float>(fp[0])-135.68f)<.001f);
        }
        assert(lens(m)==45&&!correction.armed);
        // Ordinary hops cannot re-arm lens correction.
        m.words[actor+0x94]=0;m.words[cam+0x110]=std::bit_cast<U32>(60.f);
        auto unchanged=m.words;correction.Step(m,cam);assert(m.words==unchanged);
        // Relaunch can arm again; leaving free camera disarms immediately.
        m.words[actor+0x11db8]=0x200;correction.Step(m,cam);assert(correction.armed);
        correction.Observe(m,cam,31,1);assert(!correction.armed);
    }
    // Woodfall changes 50 -> 17 on the first grounded free-camera tick.
    // Also exercise a zone crossing after the descent has already started.
    for(float destination:{45.f,52.f})for(unsigned descent_ticks:{0u,45u}) {
        Memory m=base;F::DekuFreeCamera camera;
        constexpr U32 row=0xe00000,params=row+0x100;
        m.words[0x667894+17*12+8]=row;m.words[row]=0xa0002;m.words[row+4]=params;
        m.words[params+28]=(7u<<16)|static_cast<U32>(destination);
        m.words[cam+0x154]=50u<<16;m.words[cam+0x110]=std::bit_cast<U32>(78.302925f);
        m.words[actor+0x11db8]=0x01002000;
        camera.Step(m,cam);assert(camera.armed && lens(m)==78.302925f);
        m.words[actor+0x11db8]=0;
        for(unsigned i=0;i<descent_ticks;++i)camera.Step(m,cam);
        m.words[actor+0x94]=0x83;m.words[cam+0x154]=17u<<16;
        for(unsigned i=0;i<150;++i) {
            const float start=lens(m);
            const float expected=std::abs(start-destination)<.1f?destination:start+(destination-start)*.05f;
            auto expected_memory=m.words;expected_memory[cam+0x110]=std::bit_cast<U32>(expected);
            camera.Observe(m,cam,31,31);camera.Step(m,cam);
            assert(m.words==expected_memory);
            m.words[actor+0x94]=0x81;
            if(i==0) {
                for(unsigned interrupt=0;interrupt<4;++interrupt) {
                    auto interrupted=m;auto pending=camera;
                    switch(interrupt) {
                    case 0:interrupted.words[actor+0xdfc]=actor+0x8000;break;
                    case 1:interrupted.words[cam+0x170]|=8;break;
                    case 2:interrupted.words[cam+0x154]=45u<<16;break;
                    case 3:interrupted.words[cam+0x154]=50u<<16;
                           interrupted.words[cam+0x110]=std::bit_cast<U32>(65.f);break;
                    }
                    const auto before=interrupted.words;pending.Step(interrupted,cam);
                    assert(interrupted.words==before && !pending.armed);
                }
            }
        }
        assert(!camera.armed && lens(m)==destination);
    }
    // The stick capture stays in FREECAMERA. The native request is 181.1507
    // for 16 airborne ticks after petal release and the landing rate is .8.
    // Replay it once at the actual flight radius and once from a wider orbit.
    for(float radius:{135.68f,181.1507f}) {
        Memory m=base;F::DekuFreeCamera correction;F::Hook hook;
        m.words[cam+0x154]=50u<<16;correction.Step(m,cam);
        m.words[actor+0x11db8]=0;
        for(unsigned frame=0;frame<48;++frame) {
            m.words[actor+0x94]=frame<16?0:frame==16?0x83:0x81;
            m.words[cam+0xf0]=std::bit_cast<U32>(radius);
            correction.Step(m,cam);
            std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(181.1507f);
            fp[2]=std::bit_cast<U32>(.8f);
            hook.Distance(m,cam,fp);correction.Distance(m,cam,fp,stack);
            const float target=std::bit_cast<float>(fp[0]),rate=std::bit_cast<float>(fp[2]);
            assert(std::abs(target-135.68f)<.001f);
            if(frame<16)assert(rate==.2f);
            const float step=(target-radius)*rate;
            if(frame==16)assert(std::abs(step)<1.f);
            radius+=step;
        }
        assert(std::abs(radius-135.68f)<.001f&&correction.orbit==F::DekuFreeCamera::Orbit::GroundFollow);
        m.words[actor+0x94]=0;correction.Step(m,cam);
        std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(181.1507f);
        correction.Distance(m,cam,fp,stack);assert(std::abs(std::bit_cast<float>(fp[0])-135.68f)<.001f);
    }
    // Ownership, target, form, flower, malformed table and invalid lens guards.
    for(unsigned bad=0;bad<14;++bad) {
        Memory m=base;m.words[cam+0x154]=1u<<16;F::DekuFreeCamera correction;
        correction.Step(m,cam);assert(correction.armed);
        switch(bad) {
        case 0:m.words[actor+0x1fc]=4u<<24;break;
        case 1:m.words[game+0xa78]=1u<<16;break;
        case 2:m.words[cam+0xa0]=game+4;break;
        case 3:m.words[cam+0x170]|=8;break;
        case 4:m.words[actor+0xdfc]=0xdeadbeef;break;
        case 5:m.words[actor+0x11db0]=0x8000;break;
        case 6:m.words[actor+0x11db8]=0x100;break;
        case 7:m.words[cam+0x158]=5;break; // no-input flight stays native
        case 8:m.words[modes+5*8]=0xa0099;break;
        case 9:m.words[modes+0x100+5*0x40+8]=0x30000;break;
        case 10:m.words.erase(actor+0x94);break;
        case 11:m.words[actor+0x11db0]=0x800000;break;
        case 12:m.words[actor+0x94]=1;break;
        case 13:m.words[actor+0x11db8]=0;correction.Observe(m,cam,31,1);break;
        }
        const auto before=m.words;std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(227.f);auto expected=fp;
        correction.Distance(m,cam,fp,stack);assert(fp==expected&&m.words==before);
        if(bad<8||bad==10||bad==11){correction.Step(m,cam);assert(!correction.armed&&m.words==before);}
    }
    for(unsigned change=0;change<5;++change) {
        Memory m=base;m.words[cam+0x154]=1u<<16;F::DekuFreeCamera correction;
        correction.Step(m,cam);m.words[actor+0x11db8]=0;
        switch(change) {
        case 0:m.words[game+0x148]=2;break;
        case 1:m.words[cam+0x154]=45u<<16;break; // no normal follow parameters
        case 2:m.words[cam+0x110]=0x7fc00000;break;
        case 3:m.words[cam+0x110]=std::bit_cast<U32>(90.f);break;
        case 4:correction.Step(m,cam);m.words[cam+0x110]=std::bit_cast<U32>(60.f);break;
        }
        const auto before=m.words;correction.Step(m,cam);assert(m.words==before&&!correction.armed);
    }
}
int main(int argc,char** argv) {
    namespace C=MM3D::CameraLive;
    namespace F=MM3D::FormCamera;
    Memory m;
    FreeCameraChecks();
    const U32 context=0x900000,game=0xa00000,player=0xb00000,projection=0xc00000;
    const U32 cam=game+0x408,stack=0xd00000;
    m.words[0x72f5c0]=context;m.words[context+0x16c]=game;
    m.words[game+0x13c]=0x400;m.words[game+0xa78]=0;m.words[game+0x20dc]=player;
    m.words[player]=0x20000;m.words[player+0x1fc]=3u<<24;
    m.words[player+0xdfc]=0;m.words[player+0x11db0]=0;
    m.words[cam+0xa0]=game;m.words[cam+0xa4]=player;m.words[cam+0xbc]=0;
    m.words[cam+0x110]=std::bit_cast<U32>(45.f);
    m.words[C::CameraPointer]=projection;
    m.words[projection+4]=0;m.words[projection+8]=400;
    m.words[projection+12]=0;m.words[projection+16]=240;
    // Walk, burrow, launch, air stick, fall, land, target, and orbit again.
    // All remaining hooks must leave native Deku modes and distance untouched.
    struct Frame {U32 mode,flags,ground;float radius,lens;};
    constexpr Frame frames[]{
        {0,0,1,180,45},{15,0x100,1,160,80},{5,0x200,0,135,80},
        {31,0x2000,0,214,80},{1,0,0,150,70},{0,0,1,120,45},
        {9,0,1,85,45},{31,0,1,180,45}};
    for(float target:{45.f,65.f,70.f})for(U32 setting:{1u,50u}) {
        C::SetFov(target);assert(C::desired_fov==target);
        assert(std::abs(std::bit_cast<float>(C::ProjectionValue(std::bit_cast<U32>(45.f),target))-target)<.0001f);
        F::Hook hook;F::ArrivalOrbit orbit;F::ArrivalLens arrival;F::ScriptedViewReturn return_lens;F::EntryRecoveryOrbit entry;F::PullbackReturnAim aim;
        m.words[cam+0x154]=setting<<16;
        for(auto frame:frames) {
            m.words[player+0x11db8]=frame.flags;m.words[player+0x94]=frame.ground;
            m.words[cam+0x158]=frame.mode;m.words[cam+0x170]=0;
            m.words[cam+0xf0]=m.words[stack]=std::bit_cast<U32>(frame.radius);
            const auto before=m.words;
            std::array<U32,16> regs{};regs[0]=cam;regs[1]=frame.mode;regs[4]=cam;regs[13]=stack;
            assert(hook.RequestedMode(m,cam,frame.mode)==frame.mode);
            hook.ChangeMode(m,cam,frame.mode);arrival.Observe(m,cam,frame.mode);
            orbit.Observe(m,cam,frame.mode);
            hook.Entry(m,regs);orbit.Step(m,hook);arrival.Step(m,cam);return_lens.Step(m,cam,entry,aim);return_lens.ObserveView(m,cam);
            hook.Radius(m,regs);
            assert(!hook.saved&&m.words==before);
            // No flight option/session replaces or delays the user's zoom.
            const float configured=C::ConfiguredFov(m,projection);assert(configured==target);
            const U32 native=std::bit_cast<U32>(frame.lens);
            const U32 result=C::ProjectionValue(native,configured);
            if(target==45)assert(result==native);
            else {
                constexpr float rad=3.14159265358979323846f/360.f;
                const float scale=std::tan(target*rad)/std::tan(45.f*rad);
                assert(std::abs(std::tan(std::bit_cast<float>(result)*rad)/std::tan(frame.lens*rad)-scale)<.00001f);
            }
            assert(m.words==before);
        }
    }
    // The rejected normal-camera math hook is no longer translated.
    assert(F::Instruction(0x1b04a0,0xe1a06001)==0xe1a06001);
    // Preserve the separate scripted-camera framing rule.
    C::SetCutsceneFov(51);
    for(U32 setting:{9u,10u}) {
        m.words[cam+0x154]=setting<<16;C::SetFov(65);
        assert(C::ConfiguredFov(m,projection)==51);
        assert(C::ConfiguredFov(m,projection+4)==65);
    }
    if(argc>1) {
        Memory binary;std::ifstream code(argv[1],std::ios::binary);assert(code);
        U32 word;for(U32 at=0x100000;code.read(reinterpret_cast<char*>(&word),4);at+=4)binary.words[at]=word;
        assert(C::ChangeModeCodeMatches(binary));
        assert(F::CodeMatches(binary));
        binary.words[player+0x11db0]=0;binary.words[player+0x11db8]=0;
        const auto follow=F::NormalRadius(binary,F::GameplaySetting,player,3);
        assert(follow&&std::abs(*follow-135.68f)<.001f);
        for(U32 setting:{1u,17u,50u}) {
            assert(F::DekuFreeCamera::Parameter(binary,setting,5,2)==320.f);
            assert(F::DekuFreeCamera::Parameter(binary,setting,5,7)==80.f);
            assert(F::DekuFreeCamera::Parameter(binary,setting,1,7)==45.f);
            assert(F::DekuFreeCamera::Parameter(binary,setting,0,7)==45.f);
        }
        binary.words[C::ChangeModePC]^=1;assert(!C::ChangeModeCodeMatches(binary));
    }
    C::SetFov(45);
    std::cout<<"Native Deku camera, free-camera flight correction, and user zoom checks passed\n";
}
