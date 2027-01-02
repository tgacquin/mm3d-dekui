// clang++ -std=c++20 -Isrc tools/mm3d/form_camera_check.cpp -o /tmp/form-camera-check
#include <cassert>
#include <fstream>
#include <unordered_map>
#include "mm3d/camera_distance.h"
#include "mm3d/form_camera.h"
using namespace MM3D::FormCamera;
struct Memory {
    std::unordered_map<U32,U32> words;
    std::optional<U32> Read(U32 p){auto i=words.find(p);return i==words.end()?std::nullopt:std::optional<U32>(i->second);}
    void Write(U32 p,U32 v){assert(words.contains(p));words[p]=v;}
};
static void FixedViewReturnChecks() {
    constexpr U32 ctx=0x900000,game=0xa00000,cam=game+0x408,actor=0xb00000;
    constexpr U32 modes=0xc00000,params=modes+0x100,stack=0xd00000;
    const auto bits=[](float value){return std::bit_cast<U32>(value);};
    struct Shot {U32 setting,handler,index;float radius,fov;bool airborne=false,vertical_input=false;};
    for(const Shot shot:{Shot{44,0x30029,0,1164.4719f,60.f},Shot{31,0x40020,2,3100.f,45.f},
                         Shot{44,0x30029,0,1166.0804f,60.f,true},Shot{44,0x30029,0,1166.0804f,60.f,true,true}}) {
        const U32 source=cam+shot.index*0x198;
        Memory m;m.words={{0x72f5c0,ctx},{ctx+0x16c,game},{game+0x13c,0x400},
            {game+0xa78,shot.index<<16},{game+0x148,1},{game+0x20dc,actor},
            {cam+0xa0,game},{source+0xa0,game},{cam+0xa4,actor},{actor,0x20000},{actor+0x1fc,4u<<24},
            {actor+0x11db0,0},{actor+0x11db8,0},{actor+0xdfc,0},{source+0x158,0},
            {source+0x154,shot.setting<<16},{cam+0x170,1u<<16},{cam+0x110,bits(shot.fov)},
            {0x667894+12+8,modes},{modes,0xa0002},{modes+4,params},{params+4,0x10118},
            {params+8,0x20140},{params+28,0x7002d},{0x667894+shot.setting*12+8,modes+16},
            {modes+16,shot.handler},{stack,0},{stack+4,0x34901234}};
        for(U32 axis=0;axis<3;++axis)m.words[cam+0x74+4*axis]=m.words[cam+0x50+4*axis]=0;
        Hook orbit;ArrivalOrbit arrival;EntryRecoveryOrbit entry;ScriptedViewReturn view;PullbackReturnAim aim;
        std::array<U32,16> regs{};regs[0]=regs[4]=cam;regs[13]=stack;
        const auto request=[&](U32 mode){
            arrival.Observe(m,cam,mode);entry.Observe(m,cam,mode,orbit);orbit.ChangeMode(m,cam,mode);
        };
        const auto before=m.words;
        view.ObserveView(m,source);assert(view.fixed&&view.pending&&m.words==before);
        m.words[game+0xa78]=0;m.words[cam+0x154]=1u<<16;m.words[cam+0x158]=0;
        m.words[cam+0x170]=20u<<16;m.words[cam+0xf0]=m.words[cam+0x74]=bits(shot.radius);
        const float goal=NormalRadius(m,GameplaySetting,actor,4).value();
        request(0);view.ObserveView(m,cam);assert(view.pending);
        // A settled NORMAL orbit, a new action, room, form or target cancels the handoff.
        for(int scenario=0;scenario<5;++scenario) {
            auto other=m;auto interrupted=view;EntryRecoveryOrbit independent;PullbackReturnAim unused;
            if(scenario==0){other.words[cam+0xf0]=bits(goal);other.words[cam+0x110]=bits(45.f);}
            if(scenario==1)other.words[cam+0x158]=10;
            if(scenario==2)other.words[game+0x148]++;
            if(scenario==3)other.words[actor+0x1fc]=2u<<24;
            if(scenario==4)other.words[actor+0xdfc]=actor;
            interrupted.ObserveView(other,cam);other.words[cam+0x158]=31;
            const auto original=other.words;
            assert(!interrupted.Step(other,cam,independent,unused)&&other.words==original&&!independent.active&&!unused.pulled_back);
        }
        request(31);m.words[cam+0x158]=31;m.words[cam+0x170]=0;request(31);
        // First view in a new room. The captured aim was still ~53 units
        // high and ~46 sideways after distance and FOV had both returned.
        m.words[actor+0x94]=shot.airborne?0:0x81;
        m.words[actor+0x11db0]=shot.airborne?0x04080000:0;
        m.words[params+12]=0x3000a; // native setting 1 follows at 10 degrees
        m.words[game+0x84]=bits(shot.vertical_input?12.f:0.f);
        if(shot.airborne)m.words[stack+4]=0xda00038e; // -53 degree yaw, 5 degree pitch
        const U32 initial_angles=m.words[stack+4];
        for(U32 axis=0;axis<3;++axis)m.words[cam+0x5c+4*axis]=m.words[cam+0x74+4*axis];
        m.words[cam+0xe0]=m.words[cam+0xe4]=bits(.003f);
        m.words[cam+0xf8]=bits(34.f);m.words[cam+0xfc]=bits(35.2f+53.f);m.words[cam+0x100]=bits(32.f);
        const auto update=[&](float native_target,float native_result,bool stalled) {
            // A horizontal stick update has already set yaw at this hook.
            if(shot.airborne&&(m.words[actor+0x94]&1))m.words[stack+4]+=0x00600000u;
            const U32 native_angles=m.words[stack+4];
            orbit.Entry(m,regs,entry.Native(m,cam));
            if(view.Step(m,cam,entry,aim)){orbit.saved=false;arrival={};}
            arrival.Step(m,orbit);
            std::array<U32,64> fp{};fp[0]=bits(native_target);orbit.Distance(m,cam,fp);
            entry.ReturnDistance(cam,fp);
            fp[18]=bits(44.f);fp[19]=bits(-8.8f);
            aim.Framing(m,cam,fp,arrival.follow_aim,stack);
            for(U32 at:{0xf8u,0xfcu,0x100u}) {
                const float target=at==0xfc?35.2f:0.f;
                const float offset=std::bit_cast<float>(m.words[cam+at]);
                m.words[cam+at]=bits(offset+.003f*(target-offset)); // native aim step
            }
            assert(fp[0]==bits(stalled?goal:native_target));
            m.words[stack]=bits(native_result);entry.FinishReturn(m,regs,orbit);orbit.Radius(m,regs);
            aim.ObserveView(m,cam,orbit);view.ObserveView(m,cam,aim);
            assert((m.words[stack+4]>>16)==(native_angles>>16));
            if(!shot.airborne||shot.vertical_input)assert(m.words[stack+4]==native_angles);
            return std::bit_cast<float>(m.words[stack]);
        };
        // First two native outputs from Pirate Fortress. Never capture either as the orbit.
        const float first=shot.airborne?350.79266f:351.81866f;
        assert(update(151.f,first,false)==first);
        if(shot.airborne) {
            assert(aim.pulled_back&&aim.awaiting_landing&&m.words[stack+4]==initial_angles);
            assert(aim.landing_pitch.has_value()!=shot.vertical_input);
            for(unsigned interrupt=0;interrupt<4;++interrupt) {
                auto other=m;auto copy=aim;std::array<U32,64> fp{};
                if(interrupt==0)other.words[cam+0x158]=10; // user recenters before landing
                if(interrupt==1)other.words[game+0x148]++;
                if(interrupt==2)other.words[actor+0xdfc]=actor;
                if(interrupt==3)other.words[actor+0x1fc]=2u<<24;
                const auto before=other.words;
                copy.Framing(other,cam,fp,false,stack);
                assert(other.words==before&&!copy.pulled_back&&!copy.awaiting_landing&&!copy.landing_pitch);
            }
            m.words[actor+0x94]=0x108b; // landed on the very next captured update
            m.words[game+0x84]=bits(0.f);
        }
        assert(m.words[cam+0x110]==bits(shot.fov==60.f?59.25f:45.f));
        m.words[cam+0x170]=1u<<16;m.words[cam+0xf0]=bits(first);
        m.words[cam+0x74]=bits(351.76718f);request(31);
        assert(update(151.f,193.11752f,false)==193.11752f);
        m.words[cam+0xf0]=bits(193.11752f);
        assert(update(210.f,170.f,true)==170.f); // native destination would reverse direction
        m.words[cam+0xf0]=bits(170.f);
        assert(update(150.f,154.f,false)==goal&&orbit.saved&&!entry.active);
        m.words[cam+0xf0]=bits(goal);
        for(int i=0;i<150;++i)assert(update(210.f,180.f,false)==goal);
        assert(m.words[cam+0x110]==bits(45.f)&&!view.active&&!view.pending);
        if(shot.airborne&&!shot.vertical_input)
            assert(static_cast<std::int16_t>(m.words[stack+4])==std::lround(10.*65536./360.));
        assert(std::abs(std::bit_cast<float>(m.words[cam+0xf8]))<.1f);
        assert(std::abs(std::bit_cast<float>(m.words[cam+0xfc])-35.2f)<.1f);
        assert(std::abs(std::bit_cast<float>(m.words[cam+0x100]))<.1f&&!aim.pulled_back);
    }
}
static void DoorEntryChecks() {
    const U32 ctx=0x900000,game=0xa00000,actor=0xb00000,cam=game+0x408,stack=0xc00000;
    for(U32 form:{1u,2u,3u,4u}) {
        Memory m;m.words={{0x72f5c0,ctx},{ctx+0x16c,game},{game+0x13c,0x400},
            {game+0xa78,0},{game+0x148,0x36},{game+0x20dc,actor},{cam+0xa0,game},{cam+0xa4,actor},
            {actor,0x20000},{actor+0x1fc,form<<24},{actor+0x11db0,0},{actor+0x11db8,0},{actor+0xdfc,0},
            {cam+0x158,0},{cam+0x154,8u<<16},{cam+0x170,5u<<16},
            {cam+0x110,std::bit_cast<U32>(45.f)},{stack,0}};
        const U32 modes=0xd00000,params=0xe00000;
        m.words[0x667894+12+8]=modes;m.words[0x667894+50*12+8]=modes;m.words[modes]=0xa0002;m.words[modes+4]=params;
        m.words[params+8]=0x2012c;m.words[params+28]=0x7002d;
        for(U32 i=0;i<3;++i){m.words[cam+0x50+i*4]=0;m.words[cam+0x74+i*4]=std::bit_cast<U32>(i==2?61.752655f:0.f);}
        EntryRecoveryOrbit door;Hook hook;std::array<U32,16> regs{};regs[0]=regs[4]=cam;regs[13]=stack;
        const auto observe=[&](U32 request){door.Observe(m,cam,request,hook);hook.ChangeMode(m,cam,request);};
        // Recorded DOORC -> DUNGEON0 -> setting50, with repeated rejected
        // freecam requests and a native NORMAL request in the same update.
        observe(31);observe(0);m.words[cam+0x154]=17u<<16;observe(0);
        m.words[cam+0x170]=20u<<16;observe(31);
        m.words[cam+0x154]=50u<<16;m.words[cam+0x158]=31;m.words[cam+0x170]=0;observe(31);
        for(float native:{151.81636f,170.35558f,207.88098f,214.45802f}) {
            m.words[stack]=std::bit_cast<U32>(native);const auto before=m.words;
            const bool bypass=door.Native(m,cam);assert(bypass==(form!=3));
            hook.Entry(m,regs,bypass);hook.Radius(m,regs);
            assert(m.words==before&&!hook.saved); // no61.75 override; lens untouched
            m.words[cam+0x170]=1u<<16;observe(31);
        }
        // Snowhead shutter: use the last published, pre-collision gameplay radius even
        // when NORMAL briefly publishes ~61 before the first free-camera update.
        if(form!=3)for(U32 prior:{0u,31u}) {
            auto room=m;PullbackReturnAim history;EntryRecoveryOrbit recovery;Hook orbit;
            constexpr float goal=248.29178f;
            const auto bits=[](float v){return std::bit_cast<U32>(v);};
            const auto request=[&](U32 mode){recovery.Observe(room,cam,mode,orbit,history);};
            room.words[cam+0x154]=50u<<16;room.words[cam+0x158]=prior;
            for(U32 axis=0;axis<3;++axis)room.words[cam+0x5c+4*axis]=0;
            room.words[cam+0x64]=bits(100.f);room.words[cam+0x7c]=bits(goal);
            history.ObserveView(room,cam,orbit);
            assert(history.gameplay_orbit==goal);
            room.words[cam+0x154]=8u<<16;request(31);room.words[cam+0x158]=0;request(0);
            room.words[cam+0x7c]=room.words[cam+0xf0]=bits(60.83319f);
            history.ObserveView(room,cam,orbit);request(0);
            room.words[cam+0x154]=50u<<16;room.words[cam+0x170]=20u<<16;
            request(0);history.ObserveView(room,cam,orbit);request(31);room.words[cam+0x158]=31;
            for(float previous:{60.83319f,162.33217f,247.f}) {
                request(31);assert(recovery.Native(room,cam));
                room.words[cam+0xf0]=bits(previous);orbit.Entry(room,regs,true);
                std::array<U32,64> fp{};fp[0]=bits(162.33217f);fp[1]=bits(previous);
                recovery.ReturnDistance(cam,fp);assert(fp[0]==bits(goal));
                room.words[stack]=bits(previous==247.f?goal:previous+1.f);
                recovery.FinishReturn(room,regs,orbit);orbit.Radius(room,regs);
            }
            assert(orbit.saved&&orbit.radius==goal&&!recovery.active);
            assert(room.words[cam+0x64]==bits(100.f)); // collision eye untouched
        }
        // Leaving this freecam session restores ordinary orbit retention.
        observe(0);m.words[cam+0x158]=0;observe(31);m.words[cam+0x158]=31;
        m.words[cam+0x170]=0;hook.Entry(m,regs,door.Native(m,cam));
        assert(hook.saved==(form!=3));
        // Entering without stick must not exempt a much later freecam.
        door={};m.words[cam+0x154]=8u<<16;observe(0);
        m.words[cam+0x154]=50u<<16;m.words[cam+0x158]=0;m.words[cam+0x170]=1u<<16;observe(0);
        m.words[cam+0xf0]=std::bit_cast<U32>(300.f);observe(0);
        observe(31);m.words[cam+0x158]=31;assert(!door.Native(m,cam));
        // Dialogue exit: direct TALK->FREECAMERA and early/late takeover
        // during NORMAL's lens/distance recovery must all retain native orbit.
        for(unsigned normal_updates:{0u,1u,15u}) {
            door={};hook={};m.words[cam+0x158]=11;m.words[cam+0x170]=0x10008;
            m.words[cam+0x110]=std::bit_cast<U32>(30.f);m.words[cam+0xf0]=std::bit_cast<U32>(61.752655f);
            observe(normal_updates?0:31);
            for(unsigned i=0;i<normal_updates;++i) {
                m.words[cam+0x158]=0;m.words[cam+0x170]=1u<<16;observe(0);
            }
            observe(31);m.words[cam+0x158]=31;m.words[cam+0x170]=0x10008;
            bool bypass=door.Native(m,cam);assert(bypass==(form!=3));
            hook.Entry(m,regs,bypass);assert(!hook.saved&&!(m.words[cam+0x170]&8));
            m.words[stack]=std::bit_cast<U32>(151.81636f);const auto before=m.words;
            hook.Radius(m,regs);assert(m.words==before); // stale target cleanup still works
        }
        // Recorded first-person exit: Human goes directly6->31 at ~50 units;
        // Deku goes6->0->31 and already uses native distance. Also cover delayed
        // stick input during NORMAL recovery for Goron/Zora/Human. Bow/Hookshot
        // modes12/13 use the same native SUBJECT handler with different parameters.
        for(U32 aim_mode:{6u,12u,13u})for(unsigned normal_updates:{0u,1u,15u}) {
            door={};hook={};m.words[cam+0x154]=50u<<16;
            m.words[cam+0x158]=aim_mode;m.words[cam+0x170]=1u<<16;
            m.words[cam+0x110]=std::bit_cast<U32>(45.f);
            m.words[cam+0xf0]=std::bit_cast<U32>(49.99977f);
            m.words[cam+0x74+8]=std::bit_cast<U32>(49.99977f);
            observe(normal_updates?0:31);
            for(unsigned i=0;i<normal_updates;++i) {
                m.words[cam+0x158]=0;observe(0);
            }
            observe(31);m.words[cam+0x158]=31;m.words[cam+0x170]=0;
            for(float native:{151.81636f,170.35558f,207.88098f,227.49765f}) {
                hook.Entry(m,regs,door.Native(m,cam));assert(!hook.saved);
                m.words[stack]=std::bit_cast<U32>(native);const auto before=m.words;
                hook.Radius(m,regs);assert(m.words==before);
                m.words[cam+0x170]=1u<<16;observe(31);
            }
        }
        // The swamp web subcamera interrupts the main bow camera. The final
        // request can run before the active slot switches back to the main one.
        for(U32 handoff_index:{0u,1u})for(U32 outgoing_mode:{0u,12u}) {
            const U32 sub=cam+0x198;
            ArrivalOrbit arrival;
            const auto request=[&](U32 camera,U32 mode) {
                arrival.Observe(m,camera,mode);
                door.Observe(m,camera,mode,hook);
                hook.ChangeMode(m,camera,mode);
            };
            door={};hook={};m.words[cam+0x154]=1u<<16;
            m.words[game+0xa78]=0;m.words[cam+0x158]=12;request(cam,12);
            m.words[sub+0xa0]=game;m.words[sub+0xa4]=actor;
            m.words[game+0xa78]=1u<<16;
            request(sub,12);
            request(cam,0);m.words[cam+0x158]=0;request(cam,0);
            assert(!door.Native(m,sub));
            m.words[cam+0x158]=outgoing_mode;m.words[game+0xa78]=handoff_index<<16;
            request(cam,31);m.words[cam+0x158]=31;m.words[cam+0x170]=0;
            if(handoff_index)assert(!door.Native(m,cam));
            else request(sub,0); // a late update from the outgoing subcamera
            m.words[game+0xa78]=0;
            for(float distance:{105.569916f,145.06584f,156.16f}) {
                hook.Entry(m,regs,door.Native(m,cam));
                arrival.Step(m,hook);
                m.words[stack]=std::bit_cast<U32>(distance);
                hook.Radius(m,regs);
                assert(!hook.saved && std::bit_cast<float>(m.words[stack])==distance);
                m.words[cam+0x170]=1u<<16;request(cam,31);
            }
            request(cam,10); // L-target ends the recovered free-camera session
            m.words[cam+0x158]=0;request(cam,31);m.words[cam+0x158]=31;
            assert(!door.Native(m,cam));
        }
        // Ordinary bow exit overshot to 227.50 after a 156.16-unit orbit.
        // Repeat the same handoff behind a cutscene with the web's 136.64 baseline.
        for(U32 aim_mode:{6u,12u,13u})for(bool cutscene:{false,true}) {
            door={};hook={};
            const float goal=cutscene?136.64f:156.16f;
            m.words[game+0xa78]=0;m.words[cam+0x154]=1u<<16;
            m.words[cam+0x170]=1u<<16;m.words[cam+0x158]=cutscene?0:31;
            m.words[cam+0x74+8]=std::bit_cast<U32>(goal);
            m.words[cam+0x5c+8]=std::bit_cast<U32>(51.9f); // wall-shortened eye
            observe(aim_mode);m.words[cam+0x158]=aim_mode;observe(aim_mode);
            m.words[cam+0x74+8]=std::bit_cast<U32>(50.f);
            m.words[cam+0xf0]=std::bit_cast<U32>(50.f);
            if(cutscene) {
                const U32 sub=cam+0x198;
                m.words[game+0xa78]=1u<<16;door.Observe(m,sub,0,hook);
                observe(0);m.words[cam+0x158]=0;observe(0);
                m.words[game+0xa78]=0;
            }
            observe(31);m.words[cam+0x158]=31;
            float previous=50.f;bool completed=false;
            for(float native:{105.569916f,116.509125f,131.4603f,145.06584f,
                              157.2036f,227.49765f,145.57452f}) {
                hook.Entry(m,regs,door.Native(m,cam));
                m.words[cam+0xf0]=std::bit_cast<U32>(previous);
                std::array<U32,64> fp{};
                fp[1]=m.words[cam+0xf0];fp[0]=std::bit_cast<U32>(native);
                door.ReturnDistance(cam,fp);
                if(form!=3 && !completed && previous<goal) {
                    assert(std::bit_cast<float>(fp[0])==native);
                    fp[0]=fp[1];door.ReturnDistance(cam,fp);
                    assert(std::bit_cast<float>(fp[0])==goal); // stalled native target
                }
                m.words[stack]=std::bit_cast<U32>(native);
                door.FinishReturn(m,regs,hook);hook.Radius(m,regs);
                const float applied=std::bit_cast<float>(m.words[stack]);
                assert(applied==(form==3?native:completed?goal:std::min(native,goal)));
                completed|=applied==goal;
                previous=applied;observe(31);
            }
            observe(10);assert(!hook.saved&&!door.return_radius);
        }
        // A new lock, scene or form during recovery gives the camera back
        // to the game. A rejected aiming request never starts recovery.
        for(unsigned cancel=0;cancel<4;++cancel) {
            door={};hook={};
            m.words[actor+0x1fc]=form<<24;m.words[cam+0x154]=1u<<16;
            m.words[cam+0x158]=31;m.words[cam+0x74+8]=std::bit_cast<U32>(156.16f);
            observe(12);
            if(cancel!=3) {
                m.words[cam+0x158]=12;observe(31);m.words[cam+0x158]=31;
                assert(door.Native(m,cam)==(form!=3));
            }
            if(cancel==0)m.words[actor+0xdfc]=actor+0x1000;
            if(cancel==1)++m.words[game+0x148];
            if(cancel==2)m.words[actor+0x1fc]=(form==4?2u:4u)<<24;
            observe(31);
            assert(!door.Native(m,cam)&&!door.return_radius);
            m.words[actor+0xdfc]=0;m.words[actor+0x1fc]=form<<24;
        }
        // Reusing the main camera in another scene must discard the handoff.
        door={};m.words[cam+0x158]=12;observe(12);
        m.words[game+0xa78]=1u<<16;observe(0);
        ++m.words[game+0x148];m.words[game+0xa78]=0;m.words[cam+0x158]=31;
        assert(!door.Native(m,cam));
        // A completed first-person return must not exempt unrelated later orbits.
        door={};hook={};m.words[cam+0x158]=6;observe(0);
        m.words[cam+0x158]=0;m.words[cam+0x170]=1u<<16;
        m.words[cam+0xf0]=std::bit_cast<U32>(300.f);observe(0);
        observe(31);m.words[cam+0x158]=31;
        assert(!door.Native(m,cam));hook.Entry(m,regs,false);
        assert(hook.saved==(form!=3));
        // Camera/form ownership changes cannot carry the exemption forward.
        for(unsigned invalid=0;invalid<3;++invalid) {
            door={};m.words[cam+0x154]=8u<<16;m.words[game+0xa78]=0;
            m.words[actor+0x1fc]=form<<24;m.words[cam+0xa0]=game;observe(31);
            m.words[cam+0x154]=50u<<16;observe(31);
            if(invalid==0)m.words[game+0xa78]=1u<<16;
            if(invalid==1)m.words[actor+0x1fc]=(form==4?2u:4u)<<24;
            if(invalid==2)m.words[cam+0xa0]=game+4;
            assert(!door.Native(m,cam));
        }
    }
}
static void ArrivalOrbitChecks() {
    constexpr U32 ctx=0x900000, game=0xa00000, player=0xb00000, cam=game+0x408;
    constexpr U32 modes=0xc00000, params=modes+0x100, stack=0xd00000;
    Memory base;
    base.words={{0x72f5c0,ctx},{ctx+0x16c,game},{game+0x13c,0x400},{game+0xa78,0},
        {game+0x20dc,player},{cam+0xa0,game},{cam+0xa4,player},{player,0x20000},
        {player+0x1fc,4u<<24},{player+0x11db0,0},{player+0x11db8,0},{player+0xdfc,0},
        {cam+0x158,0},{cam+0x154,98u<<16},{cam+0x170,1u<<16},{cam+0x110,std::bit_cast<U32>(45.f)},
        {0x667894+12+8,modes},{modes,0xa0002},{modes+4,params},
        {params+4,0x10118},{params+8,0x20140},{stack+4,0xcafef00d}};
    for(unsigned i=0;i<3;++i) {
        base.words[cam+0x50+i*4]=0;
        base.words[cam+0x74+i*4]=0;
        base.words[cam+0x5c+i*4]=std::bit_cast<U32>(i==2?40.f:0.f);
    }
    // The shutter released into NORMAL for a few ticks before item aim took
    // over. The stick requested FREECAMERA directly from SUBJECT on release.
    for (U32 aim : {6u, 12u, 13u}) {
        auto m=base;
        const auto bits=[](float v){return std::bit_cast<U32>(v);};
        constexpr float goal=156.16f;
        m.words[game+0x148]=33;m.words[player+0x94]=0x81;
        m.words[0x667894+50*12+8]=modes;
        m.words[params+28]=0x7002d;
        m.words[cam+0x154]=50u<<16;m.words[cam+0x158]=31;
        m.words[cam+0x7c]=m.words[cam+0x64]=bits(goal);
        PullbackReturnAim history;
        Hook orbit;
        EntryRecoveryOrbit recovery;
        MM3D::CameraDistance::GameplayOrbitReturn shared;
        const auto publish=[&] {
            shared.Observe(m,cam,history,recovery.pending||recovery.active);
            history.ObserveView(m,cam,orbit);
        };
        const auto request=[&](U32 mode) {
            recovery.Observe(m,cam,mode,orbit,history);
            orbit.ChangeMode(m,cam,mode);
            m.words[cam+0x158]=mode;
        };
        publish();
        m.words[cam+0x154]=8u<<16;request(0);publish();
        m.words[cam+0x154]=50u<<16;
        for(float radius:{61.91f,63.92f,67.53959f}) {
            m.words[cam+0x7c]=m.words[cam+0xf0]=bits(radius);
            request(0);publish();
        }
        request(aim);publish();request(aim);
        m.words[cam+0xf0]=bits(50.f);
        request(31);
        assert(shared.Enter(m,cam,history,recovery));
        std::array<U32,16> regs{};regs[0]=regs[4]=cam;regs[13]=stack;
        orbit.Entry(m,regs,true);
        m.words[stack]=bits(96.71907f);
        recovery.FinishReturn(m,regs,orbit);
        assert(!orbit.saved && recovery.active && recovery.return_radius==goal);
        m.words[cam+0xf0]=m.words[stack];request(31);
        assert(shared.Enter(m,cam,history,recovery));
        m.words[stack]=bits(goal);recovery.FinishReturn(m,regs,orbit);
        assert(orbit.saved && orbit.radius==goal && !recovery.active);
    }
    // Replay the two observed BATTLE releases. The actor clears a few ticks
    // before the player flag. A grounded release keeps its ordinary behavior.
    for (auto [before, actual] : {std::pair{175.57709f,174.66435f},
                                  std::pair{156.45683f,175.90619f}}) {
        for (bool airborne : {true,false}) {
            auto m=base;
            const auto bits=[](float f){return std::bit_cast<U32>(f);};
            m.Write(cam+0x154,GameplaySetting<<16);
            m.words[game+0x148]=3;
            m.words[player+0x94]=1;
            m.Write(cam+0x7c,bits(before));
            PullbackReturnAim history;
            MM3D::CameraDistance::GameplayOrbitReturn comparison;
            const auto sample=[&](U32 mode,bool returning=false) {
                m.Write(cam+0x158,mode);
                const auto original=m.words;
                comparison.Observe(m,cam,history,returning);
                assert(m.words==original);
                history.ObserveView(m,cam);
            };
            sample(0);
            sample(14);
            m.Write(player+0x11db0,airborne?0x48000:0x8000);
            m.Write(player+0x94,airborne?0:1);
            m.Write(cam+0x7c,bits(actual));
            sample(31);
            assert(comparison.free_view && (airborne?comparison.proposed==before:!comparison.proposed));
            m.Write(player+0x94,1);
            sample(31);
            assert(airborne?comparison.proposed==before:!comparison.proposed);
            sample(0);
            assert(!comparison.proposed);
            sample(6); // first person through a recovering NORMAL frame
            m.Write(cam+0x7c,bits(50.f));
            sample(0,true);
            sample(31,true);
            assert(comparison.proposed==actual);
            ++m.words[game+0x148];
            sample(31);
            assert(!comparison.proposed);
        }
    }
    // Soaring capture: the stick reaches the dormant main camera before the
    // temporary slot releases it. Exercise a second setting and valid orbits too.
    for(U32 setting:{22u,19u}) for(float previous:{182.47998f,0.f,230.f,265.f}) {
        auto m=base;
        constexpr U32 sub=cam+0x198;
        const auto bits=[](float f){return std::bit_cast<U32>(f);};
        m.words[game+0x148]=34;m.words[player+0x94]=0x81;
        m.words[player+0x1fc]=1u<<24;
        m.words[cam+0x154]=GameplaySetting<<16;
        m.words[cam+0x158]=31;
        m.words[sub+0xa0]=game;m.words[sub+0xa4]=player;
        m.words[sub+0x154]=setting<<16;m.words[sub+0x158]=0;
        for(U32 axis=0;axis<3;++axis) {
            m.words[sub+0x50+4*axis]=0;
            m.words[sub+0x5c+4*axis]=bits(axis==2?199.01712f:0.f);
        }
        Hook orbit;
        PullbackReturnAim history;
        EntryRecoveryOrbit recovery;
        MM3D::CameraDistance::GameplayOrbitReturn shared;
        const auto publish=[&](U32 active) {
            shared.Observe(m,active,history,recovery.active);
            history.ObserveView(m,active,orbit,recovery.return_radius);
        };
        const float standing=*NormalRadius(m,GameplaySetting,player,1);
        // Repeat the handoff after the player has established a different orbit.
        for(float before:{previous,255.f}) {
            orbit={};
            if(before) {
                m.words[cam+0x64]=m.words[cam+0x7c]=bits(before);
                publish(cam);
            }
            m.words[game+0xa78]=1u<<16;
            publish(sub);
            assert(!shared.Enter(m,cam,history,recovery) && !recovery.return_radius);
            m.words[game+0xa78]=0;
            float live=199.01712f;
            m.words[cam+0x7c]=m.words[cam+0xf0]=bits(live);
            const auto unchanged=m.words;
            assert(shared.Enter(m,cam,history,recovery));
            const float expected=before<217.28f?standing:before;
            assert(recovery.return_radius==expected && m.words==unchanged);
            std::array<U32,16> regs{};
            regs[0]=regs[4]=cam;regs[13]=stack;
            orbit.Entry(m,regs,true);
            for(float next:{(live+expected)*.5f,expected}) {
                std::array<U32,64> fp{};
                fp[0]=bits(182.47998f);fp[1]=bits(live);
                recovery.ReturnDistance(cam,fp);
                assert(fp[0]==bits(expected));
                m.words[stack]=bits(next);
                recovery.FinishReturn(m,regs,orbit);
                assert(orbit.saved==(next==expected));
                m.words[cam+0xf0]=bits(next);live=next;
            }
            assert(!shared.Enter(m,cam,history,recovery));
            m.words[stack]=bits(182.47998f);
            orbit.Radius(m,regs);
            assert(m.words[stack]==bits(expected));
        }
    }
    // Different temporary views use the same accepted return. If gameplay
    // hasn't published yet, finish the native return at the form's follow radius.
    for(U32 temporary_mode:{6u,11u,12u,13u})for(bool sampled:{false,true}) {
        auto m=base;
        const auto bits=[](float f){return std::bit_cast<U32>(f);};
        m.words[player+0x94]=1;m.words[game+0x148]=73;
        m.Write(cam+0x154,GameplaySetting<<16);
        m.Write(cam+0x7c,bits(143.f));
        PullbackReturnAim history;
        MM3D::CameraDistance::GameplayOrbitReturn shared;
        Hook orbit;
        EntryRecoveryOrbit recovery;
        if(sampled)history.ObserveView(m,cam);
        m.Write(cam+0x158,temporary_mode);
        shared.Observe(m,cam,history,false);
        history.ObserveView(m,cam);
        recovery.Observe(m,cam,31,orbit,history);
        m.Write(cam+0x158,31);
        m.words[cam+0xf0]=bits(50.f);
        assert(shared.Enter(m,cam,history,recovery));
        const float goal=sampled ? 143.f : *NormalRadius(m,GameplaySetting,player,4);
        assert(recovery.return_radius==goal);
        std::array<U32,16> regs{};regs[4]=cam;regs[13]=stack;
        m.words[stack]=bits(goal);
        recovery.FinishReturn(m,regs,orbit);
        assert(orbit.saved && orbit.radius==goal && !shared.Enter(m,cam,history,recovery));
    }
    // Release targeting during a side hop. The free-orbit entry radius can
    // still be inside the normal walking range, on either side of the old orbit.
    for (U32 form : {4u, 2u, 1u}) for (U32 lock : {10u, 9u, 14u}) {
        for (U32 intermediate : {31u, 0u, 1u, 21u}) for (bool airborne : {false, true}) {
            auto m = base;
            Hook orbit;
            EntryRecoveryOrbit entry;
            ArrivalOrbit arrival;
            MM3D::CameraDistance::GameplayOrbitReturn shared;
            PullbackReturnAim history;
            std::array<U32, 16> regs{};
            regs[0] = cam;
            regs[13] = stack;
            m.words[player+0x1fc] = form << 24;
            m.words[game+0x148] = 3;
            m.words[cam+0x154] = GameplaySetting << 16;
            m.words[cam+0x158] = 0;
            const auto bits = [](float v){return std::bit_cast<U32>(v);};
            const bool corridor = airborne && intermediate==31 && lock==10 && form==4;
            const float goal = corridor ? 156.11813f : *NormalRadius(m, GameplaySetting, player, form) * .95f;
            const float temporary = corridor ? 87.84f : goal + (lock == 14 ? 4.f : -4.f);
            const auto request = [&](U32 mode) {
                arrival.Observe(m, cam, mode);
                entry.Observe(m, cam, mode, orbit, history);
                orbit.ChangeMode(m, cam, mode);
                m.words[cam+0x158] = mode;
            };
            m.words[cam+0x7c] = bits(goal);
            m.words[player+0x94] = 1;
            if(corridor)m.words[cam+0x64]=bits(21.098604f); // visible eye at the wall
            history.ObserveView(m, cam, orbit);
            m.words[player+0x11db0] = 0x8000;
            request(lock);
            m.words[cam+0x7c] = m.words[cam+0xf0] = bits(temporary);
            history.ObserveView(m, cam, orbit);
            request(lock);
            m.words[player+0x94] = airborne ? 0u : 1u;
            m.words[player+0x11db0] = airborne ? (lock==10 ? 0x68000u : 0x48000u) : 0u;
            if (intermediate != 31) {
                request(intermediate);
                history.ObserveView(m, cam, orbit);
            }
            request(31);
            for (int tick = 0; tick < 141; ++tick) {
                if(corridor && tick==2)entry.Observe(m,cam,0,orbit,history); // declined request
                m.words[cam+0x170] = tick ? 1u<<16 : 0;
                if (tick == 4) m.words[player+0x94] = 1; // stick still held on landing
                if (tick == 5) m.words[player+0x11db0] = 0;
                if (corridor && (tick==0 || tick==42)) {
                    const U32 row = tick==0 ? 61 : 50;
                    m.words[0x667894+row*12+8] = modes;
                    m.words[cam+0x154] = row<<16;
                    m.words[cam+0x170] = 0;
                }
                const bool native = shared.Enter(m, cam, history, entry);
                if (!tick) assert(native == airborne);
                orbit.Entry(m, regs, native);
                arrival.Step(m, orbit);
                const float previous = std::bit_cast<float>(m.words[cam+0xf0]);
                std::array<U32, 2> fp{bits(temporary), bits(previous)};
                entry.ReturnDistance(cam, fp);
                const float wanted = std::bit_cast<float>(fp[0]);
                m.words[stack] = bits(previous + (wanted - previous) * .1f);
                entry.FinishReturn(m, regs, orbit);
                orbit.Radius(m, regs);
                if (!tick && airborne) {
                    const float first = std::bit_cast<float>(m.words[stack]);
                    assert(std::abs(first-goal) < std::abs(temporary-goal) && first != goal);
                }
                m.words[cam+0xf0] = m.words[cam+0x7c] = m.words[stack];
                m.words[cam+0x64] = corridor && tick<32 ? bits(32.f) : m.words[stack];
                shared.Observe(m,cam,history,entry.active);
                history.ObserveView(m,cam,orbit,entry.active ? entry.return_radius : std::nullopt);
                if(airborne)assert(history.gameplay_orbit==goal);
                request(31);
            }
            assert(orbit.saved && orbit.radius == (airborne ? goal : temporary));
            assert(!entry.active && m.words[stack+4] == 0xcafef00d);
        }
    }
    // Backing out of bow lock-on briefly publishes NORMAL with the battle
    // target flag still set, then SUBJECT, then FREECAMERA on stick input.
    for(bool normal_frame:{false,true})for(bool sampled:{false,true}) {
        auto m=base;Hook orbit;PullbackReturnAim history;EntryRecoveryOrbit recovery;
        const auto bits=[](float value){return std::bit_cast<U32>(value);};
        const float standing=*NormalRadius(m,GameplaySetting,player,4);
        const float goal=sampled&&!normal_frame?149.f:standing;
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        const auto request=[&](U32 next) {
            recovery.Observe(m,cam,next,orbit,history);orbit.ChangeMode(m,cam,next);
            m.words[cam+0x158]=next;
        };
        m.words[game+0x148]=0x36;m.words[cam+0x154]=GameplaySetting<<16;
        m.words[cam+0x158]=31;m.words[cam+0x7c]=bits(goal);
        if(sampled)history.ObserveView(m,cam,orbit);
        m.words[player+0xdfc]=m.words[cam+0xbc]=0xf00000;
        m.words[player+0x11db0]=0x8008;request(14);
        m.words[cam+0x170]=0x10008;m.words[cam+0x7c]=bits(248.91838f);
        history.ObserveView(m,cam,orbit);
        m.words[player+0xdfc]=0;m.words[player+0x11db0]=8;
        if(normal_frame){
            request(0);m.words[cam+0x7c]=bits(241.65913f);history.ObserveView(m,cam,orbit);
        }
        request(12);history.ObserveView(m,cam,orbit);request(12);
        m.words[cam+0xf0]=m.words[cam+0x7c]=bits(50.f);
        request(31);m.words[cam+0x170]=8;
        assert(recovery.Native(m,cam));orbit.Entry(m,regs,true);
        assert(m.words[cam+0x170]==0 && recovery.return_radius==goal);
        for(float calculated:{106.f,142.f,171.f,342.8243f}) {
            m.words[stack]=bits(calculated);
            recovery.FinishReturn(m,regs,orbit);orbit.Radius(m,regs);
            assert(m.words[stack]==bits(std::min(calculated,goal)));
            m.words[cam+0xf0]=m.words[stack];
        }
        assert(orbit.saved&&orbit.radius==goal);
    }
    // Goron roll captures: keep the C-stick held while the roll ends, both
    // before and after its short orbit has settled. A curled orbit already
    // inside the allowed range also needs to recover on standing.
    for(const auto [entry_radius,curled_frames]:{std::pair{193.3099f,50},std::pair{158.57089f,74},
                                                std::pair{126.f,100},std::pair{193.3099f,4}}) {
        auto m=base;ArrivalOrbit arrival;Hook orbit;
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        m.words[player+0x1fc]=1u<<24;m.words[player+0x11db8]=0x81000;
        m.words[cam+0x154]=GameplaySetting<<16;m.words[cam+0x158]=2;
        m.words[cam+0x7c]=std::bit_cast<U32>(entry_radius);
        arrival.Observe(m,cam,31);
        m.words[cam+0x158]=31;m.words[cam+0x170]=0;
        float expected=entry_radius;
        bool reached_standing_distance=false;
        for(int frame=0;frame<curled_frames+120;++frame) {
            if(frame==curled_frames-2)m.words[player+0x11db8]=0x1000;
            if(frame==curled_frames)m.words[player+0x11db8]=0;
            arrival.Observe(m,cam,31);
            orbit.Entry(m,regs);arrival.Step(m,orbit);
            constexpr float native=152.13988f;
            assert(orbit.saved);
            m.words[stack]=std::bit_cast<U32>(native);
            orbit.Radius(m,regs);
            const float goal=frame<curled_frames?std::min(entry_radius,130.56f):248.32f;
            expected=std::abs(expected-goal)<.1f?goal:expected+(goal-expected)*.1f;
            assert(std::abs(std::bit_cast<float>(m.words[stack])-expected)<.001f);
            if(frame>=curled_frames && expected==goal)reached_standing_distance=true;
            assert(m.words[stack+4]==0xcafef00d);
            m.words[cam+0x7c]=m.words[stack]; // next frame's pre-collision eye
            m.words[cam+0x170]=1u<<16;
        }
        assert(reached_standing_distance && !arrival.pending && orbit.saved && std::abs(expected-248.32f)<.001f);
    }
    // Setting 17 capture: FREECAMERA stayed active for 150 upright updates
    // with a saved 130.56001 orbit. Replay without a preceding mode change.
    for(bool witnessed_curl:{false,true}) {
        auto m=base;Hook orbit;ArrivalOrbit arrival;
        const auto bits=[](float v){return std::bit_cast<U32>(v);};
        m.words[player+0x1fc]=1u<<24;m.words[player+0x94]=0x81;
        m.words[cam+0x154]=17u<<16;m.words[cam+0x158]=31;
        m.words[0x667894+17*12+8]=modes;
        const float start=witnessed_curl?126.f:130.56001f;
        m.words[cam+0x7c]=bits(start);
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        orbit.Entry(m,regs);
        if(witnessed_curl) {
            m.words[player+0x11db8]=MM3D::PlayerStateFlags3::GoronCurled;
            arrival.Observe(m,cam,31);arrival.Step(m,orbit);
            assert(orbit.radius==start && arrival.waiting_for_uncurl);
            m.words[player+0x11db8]=0;
        } else {
            for(int guard=0;guard<5;++guard) {
                auto other=m;auto held=orbit;ArrivalOrbit idle;
                if(guard==0)held.radius=132.f; // nearby legitimate saved distance
                if(guard==1)held.radius=235.f; // wall shortened only the visible eye
                if(guard==2)other.words[player+0x94]=0;
                if(guard==3)other.words[player+0xdfc]=0xb10000;
                if(guard==4)other.words[game+0xa78]=1u<<16;
                const float before=held.radius;
                idle.Step(other,held);
                assert(held.radius==before && !idle.pending);
            }
        }
        const float walking_radius=*NormalRadius(m,GameplaySetting,player,1);
        for(unsigned frame=0;frame<150;++frame) {
            const float before=orbit.radius;
            arrival.Observe(m,cam,31);orbit.Entry(m,regs);arrival.Step(m,orbit);
            m.words[stack]=bits(148.23271f);orbit.Radius(m,regs);
            assert(orbit.radius>=before && orbit.radius<=walking_radius);
            if(!frame)assert(orbit.radius>start && orbit.radius<walking_radius);
            assert(m.words[stack]==bits(orbit.radius) && m.words[cam+0x110]==bits(45.f));
        }
        assert(orbit.radius==walking_radius && !arrival.pending && !arrival.waiting_for_uncurl);
    }
    // The turtle pulls back from Link. The owl pushes in on Goron Link.
    // Exercise immediate stick takeover and one interrupted NORMAL update.
    struct Conversation { U32 form; float goal, visible, talk_distance, lens, stick_target; };
    for(const Conversation shot:{Conversation{4,152.99577f,80.f,561.4f,55.f,227.49765f},
                                 Conversation{1,248.32f,252.1f,169.18196f,35.f,199.69118f}})
    for(bool through_normal:{false,true})for(bool saved:{false,true}) {
        const bool wide=shot.talk_distance>shot.visible;
        auto m=base; PullbackReturnAim aim; ScriptedViewReturn view; EntryRecoveryOrbit orbit;
        const float goal=shot.goal;
        m.words[player+0x1fc]=shot.form<<24;
        Hook follow;follow.camera=cam;follow.player=player;follow.form=shot.form;follow.saved=saved;follow.radius=goal;
        std::array<U32,16> regs{};regs[0]=regs[4]=cam;regs[13]=stack;
        const auto bits=[](float v){return std::bit_cast<U32>(v);};
        const auto observe=[&](U32 mode) {
            m.words[cam+0x158]=mode;
            aim.ObserveView(m,cam,follow);view.ObserveView(m,cam,aim);
        };
        m.words[params+28]=0x7002d;m.words[game+0x148]=5;m.words[cam+0x154]=1u<<16;
        m.words[cam+0x7c]=bits(saved?180.f:goal);m.words[cam+0x64]=bits(shot.visible);
        m.words[cam+0xf0]=bits(shot.stick_target);m.words[stack]=0;
        observe(31);assert(aim.gameplay_orbit==goal);
        m.words[player+0xdfc]=player+0x500;observe(9);
        assert(!aim.pulled_back&&!view.pending);
        m.words[cam+0x64]=m.words[cam+0x7c]=m.words[cam+0xf0]=bits(shot.talk_distance);
        m.words[cam+0x110]=bits(shot.lens);observe(11);
        assert(aim.pulled_back==wide && view.pending && view.talk_orbit==goal);
        // Once NORMAL has already recovered, later stick input is independent.
        auto settled=m; auto idle_view=view; auto idle_aim=aim;
        settled.words[player+0xdfc]=0;settled.words[cam+0x158]=0;
        settled.words[cam+0x7c]=settled.words[cam+0x64]=settled.words[cam+0xf0]=bits(goal);
        settled.words[cam+0x64]=bits(shot.visible);settled.words[cam+0x110]=bits(45.f);
        idle_aim.ObserveView(settled,cam);idle_view.ObserveView(settled,cam,idle_aim);
        assert(!idle_view.pending);
        m.words[player+0xdfc]=0;m.words[player+0x11db0]=0x18000;m.words[cam+0x170]=8;
        if(through_normal){m.words[cam+0x110]=bits(45.f);observe(0);assert(view.pending);}
        observe(31);
        const auto before=m.words;
        assert(!view.Step(m,cam,orbit,aim)&&m.words==before&&view.pending);
        auto interrupted=view;auto locked=m;locked.words[player+0xdfc]=player+0x700;
        assert(!interrupted.Step(locked,cam,orbit,aim)&&!interrupted.pending&&!interrupted.active);
        m.words[player+0x11db0]=0;m.words[cam+0x170]=1u<<16;
        bool reached_goal=false;
        for(unsigned i=0;i<120;++i){
            orbit.Observe(m,cam,31,follow);
            follow.Entry(m,regs,orbit.Native(m,cam));
            const bool started=view.Step(m,cam,orbit,aim);
            assert(started==(i==0));
            if(started) {
                follow.saved=false;
                assert(orbit.source==EntryRecoveryOrbit::DestinationSource::Dialogue&&orbit.return_radius==goal);
                assert(m.words[cam+0x110]==bits(through_normal?45.f:shot.lens+(45.f-shot.lens)*.05f));
            }
            std::array<U32,2> fp{bits(shot.stick_target),m.words[cam+0xf0]};
            orbit.ReturnDistance(cam,fp);
            if(orbit.active)assert(fp[0]==bits(goal));
            const float current=std::bit_cast<float>(fp[1]);
            m.words[stack]=bits(current+.2f*(std::bit_cast<float>(fp[0])-current));
            orbit.FinishReturn(m,regs,follow);follow.Radius(m,regs);
            m.words[cam+0x7c]=m.words[cam+0xf0]=m.words[stack];
            reached_goal|=m.words[stack]==bits(goal);
            observe(31);
        }
        assert(reached_goal && follow.saved);
        const float final_distance=std::bit_cast<float>(m.words[cam+0xf0]);
        assert(std::abs(final_distance-goal)<.001f);
        assert(m.words[cam+0x64]==bits(shot.talk_distance)); // wall-adjusted eye stays native
        assert(m.words[cam+0x110]==bits(45.f)&&!view.active&&!view.pending&&!orbit.active);
    }
    // Same-room pullbacks can be TALK (signs and NPCs), a fixed main camera,
    // or a temporary camera while the main free camera continues to tick.
    for(U32 shot:{0u,11u,32u})for(bool wide:{false,true}) {
        auto m=base;PullbackReturnAim recovery;
        const auto bits=[](float v){return std::bit_cast<U32>(v);};
        constexpr U32 sub=cam+0x198;
        const U32 view=shot==32?sub:cam;
        m.words[game+0x148]=5;m.words[player+0x94]=0x81;
        m.words[player+0x1fc]=(shot==11?3u:4u)<<24;
        m.words[cam+0x154]=1u<<16;m.words[cam+0x158]=31;
        m.words[cam+0x64]=bits(135.68f);
        recovery.ObserveView(m,cam);
        m.words[game+0xa78]=(view==sub?1u:0u)<<16;m.words[view+0xa0]=game;
        m.words[view+0x158]=shot==11?11:0;m.words[view+0x154]=(shot==11?1u:9u)<<16;
        for(U32 axis=0;axis<3;++axis) {
            m.words[view+0x50+4*axis]=0;
            m.words[view+0x5c+4*axis]=bits(axis==2?(wide?330.12f:138.f):0.f);
        }
        std::array<U32,64> fp{};fp[18]=bits(36);fp[19]=bits(-7.2f);
        const auto shot_memory=m.words;
        recovery.ObserveView(m,view);
        if(view==sub)recovery.Framing(m,cam,fp,false,stack);
        assert(m.words==shot_memory&&recovery.pulled_back==wide);
        m.words[game+0xa78]=0;m.words[cam+0x158]=31;m.words[cam+0x154]=1u<<16;
        m.words[cam+0xfc]=bits(68.8f);m.words[cam+0xe0]=bits(.01f);
        for(unsigned interrupt=0;interrupt<5;++interrupt) {
            auto other=m;auto copy=recovery;
            if(interrupt==0)other.words[game+0x148]++;
            if(interrupt==1)other.words[player+0xdfc]=0xb10000;
            if(interrupt==2)other.words[player+0x94]=0;
            if(interrupt==3)other.words[cam+0x158]=10; // L-target
            const auto before=other.words;copy.Framing(other,cam,fp,interrupt==4,stack);
            assert(!copy.pulled_back&&other.words==before);
        }
        for(int tick=0;tick<22;++tick) {
            auto expected=m.words;
            recovery.Framing(m,cam,fp,false,stack);
            const float adjusted=std::bit_cast<float>(m.words[cam+0xfc]);
            expected[cam+0xfc]=bits(adjusted);assert(m.words==expected);
            m.words[cam+0xfc]=bits(adjusted+(28.8f-adjusted)*.01f);
            recovery.ObserveView(m,cam);
        }
        const float remaining=std::bit_cast<float>(m.words[cam+0xfc])-28.8f;
        assert(std::abs(remaining-40*std::pow(wide?.9f:.99f,22))<.001f);
    }
    for(float start:{652.66473f,61.f,148.f})for(unsigned delay:{0u,10u,120u}) {
        Memory m=base;ArrivalOrbit arrival;Hook orbit;
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        const auto observe=[&](U32 request){
            arrival.Observe(m,cam,request);orbit.ChangeMode(m,cam,request);
        };
        observe(31); // denied while scripted
        m.words[cam+0x154]=1u<<16;observe(0);
        m.words[cam+0x170]=20u<<16;
        float distance=start;
        const float target=std::clamp(start,136.64f,156.16f);
        for(unsigned i=0;i<delay;++i) {
            m.words[cam+0xf0]=std::bit_cast<U32>(distance);observe(0);
            distance+=(target-distance)*.1f;m.words[cam+0x170]=1u<<16;
        }
        m.words[cam+0xf0]=m.words[cam+0x7c]=std::bit_cast<U32>(distance);
        observe(31);
        // Once NORMAL has settled, retain its exact sampled distance.
        const float expected_target=delay==120?distance:target;
        m.words[cam+0x158]=31;m.words[cam+0x170]=0;
        for(unsigned i=0;i<120;++i) {
            observe(31); // a second request in one tick must not move the camera
            observe(31);
            m.words[stack]=std::bit_cast<U32>(287.66843f);
            auto expected=m.words;
            orbit.Entry(m,regs);arrival.Step(m,orbit);orbit.Radius(m,regs);
            distance=std::abs(expected_target-distance)<.1f?expected_target:distance+(expected_target-distance)*.1f;
            const float applied=std::bit_cast<float>(m.words[stack]);
            assert(std::abs(applied-distance)<.001f);
            if(start>600&&delay==0&&i==0)assert(std::abs(applied-603.0143f)<.001f);
            expected[stack]=m.words[stack];assert(m.words==expected&&regs[2]==stack);
            m.words[cam+0x170]=1u<<16;
        }
        assert(!arrival.pending&&std::abs(orbit.radius-expected_target)<.001f);
    }
    // Area-entry capture: NORMAL resumes after the exit shot, then the stick
    // takes over in row 17. Row 1 restarts FREECAMERA while it is pulling out.
    for(U32 form:{1u,2u})for(bool new_scene:{false,true})for(bool inside_range:{false,true}) {
        auto m=base;ArrivalOrbit arrival;Hook orbit;
        const auto bits=[](float f){return std::bit_cast<U32>(f);};
        m.words[player+0x1fc]=form<<24;m.words[game+0x148]=2;
        m.words[0x667894+17*12+8]=modes;
        m.words[cam+0x154]=(new_scene?1u:80u)<<16;
        arrival.Observe(m,cam,0);
        if(new_scene)m.words[game+0x148]=3;
        const float goal=*NormalRadius(m,GameplaySetting,player,form);
        float distance=goal*(204.33545f/248.32f);
        m.words[cam+0xf0]=bits(distance);
        m.words[cam+0x154]=1u<<16;arrival.Observe(m,cam,0);
        m.words[cam+0x154]=17u<<16;arrival.Observe(m,cam,0);
        if(inside_range)distance=goal*.96f; // stick input later in native recovery
        m.words[cam+0xf0]=m.words[cam+0x7c]=bits(distance);
        arrival.Observe(m,cam,31);
        m.words[cam+0x158]=31;
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        for(unsigned tick=0;tick<130;++tick) {
            if(tick==54)m.words[cam+0x154]=1u<<16;
            m.words[cam+0x170]=(tick==0||tick==54)?0:1u<<16;
            m.words[stack]=bits(156.55f);m.words[stack+4]=0x12340000u+tick;
            arrival.Observe(m,cam,31);orbit.Entry(m,regs);arrival.Step(m,orbit);
            const auto before=m.words;
            orbit.Radius(m,regs);
            distance=std::abs(goal-distance)<.1f?goal:distance+(goal-distance)*.1f;
            auto expected=before;expected[stack]=bits(distance);
            assert(m.words==expected);
            m.words[cam+0xf0]=m.words[cam+0x7c]=m.words[stack];
        }
        assert(!arrival.pending&&orbit.radius==goal);
    }
    // Stationary Gorman Track handoff. Change yaw on every tick and exercise
    // vertical input both on the first tick and during the recovery.
    for(int pitch_degrees:{10,-5,60})for(int manual_tick:{-1,0,12}) {
        Memory m=base;ArrivalOrbit arrival;Hook orbit;
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        std::array<U32,64> fp{};fp[18]=std::bit_cast<U32>(44.f);fp[19]=std::bit_cast<U32>(-8.8f);
        const auto bits=[](float f){return std::bit_cast<U32>(f);};
        m.words[cam+0x154]=1u<<16;m.words[cam+0x170]=20u<<16;
        m.words[params+12]=(3u<<16)|static_cast<std::uint16_t>(pitch_degrees);
        m.words[cam+0x7c]=bits(652.66473f);
        m.words[cam+0xfc]=bits(47.f);m.words[cam+0xe0]=bits(.001f);
        arrival.Observe(m,cam,31);
        m.words[cam+0x158]=31;m.words[cam+0x170]=0;
        int pitch=4050; // 22.25 degrees
        const int goal=std::lround(std::min(pitch_degrees,35)*(65536.f/360.f));
        for(int frame=0;frame<120;++frame) {
            const U32 yaw=(0x8800u+frame*41u)<<16;
            if(frame==manual_tick)pitch-=170;
            const U32 angles=yaw|static_cast<std::uint16_t>(pitch);
            m.words[stack+4]=angles;m.words[stack]=bits(260);
            m.words[game+0x84]=bits(frame==manual_tick?-12.f:0.f);
            orbit.Entry(m,regs);arrival.Step(m,orbit);
            auto expected=m.words;
            arrival.Framing(m,regs,fp);
            const int next=static_cast<std::int16_t>(m.words[stack+4]);
            if(manual_tick>=0&&frame>=manual_tick)assert(next==pitch);
            else assert(std::abs(next-goal)<=std::abs(pitch-goal));
            expected[stack+4]=yaw|static_cast<std::uint16_t>(next);
            const float offset=std::bit_cast<float>(expected[cam+0xfc]);
            const float adjusted=std::bit_cast<float>(m.words[cam+0xfc]);
            const float native=std::abs(35.2f-adjusted)<.1f?35.2f:adjusted+(35.2f-adjusted)*.001f;
            if(std::abs(35.2f-offset)>1.f)assert(std::abs(native-(offset+(35.2f-offset)*.1f))<.0001f);
            expected[cam+0xfc]=bits(adjusted);assert(m.words==expected);
            m.words[cam+0xfc]=bits(native);
            orbit.Radius(m,regs);pitch=next;m.words[cam+0x170]=1u<<16;
        }
        assert(!arrival.follow_pitch&&!arrival.follow_aim&&!arrival.pending);
        assert(manual_tick>=0?pitch!=goal:pitch==goal);
        assert(std::abs(std::bit_cast<float>(m.words[cam+0xfc])-35.2f)<.1f);
    }
    // Ocarina capture: the main NORMAL camera accepts the stick while the
    // temporary camera still owns the view. Collision shortened the second
    // captured 42-unit shot to 16.585339 before it was copied to the main eye.
    for(U32 index:{1u,2u})for(bool already_orbiting:{false,true})
    for(float inherited:{41.994358f,16.585339f}) {
        Memory m=base;ArrivalOrbit arrival;Hook orbit;
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        const U32 sub=cam+index*0x198;
        m.words[cam+0x154]=1u<<16;m.words[cam+0x158]=already_orbiting?31:0;
        m.words[sub+0xa0]=game;m.words[sub+0xa4]=player;
        const float before_song=inherited<30.f?160.7682f:150.f;
        const float goal=already_orbiting?before_song:std::min(before_song,156.16f);
        m.words[cam+0xf0]=m.words[cam+0x7c]=std::bit_cast<U32>(before_song);
        if(already_orbiting)orbit.Entry(m,regs);
        m.words[game+0xa78]=index<<16;
        for(U32 requested:{0u,31u,31u}) {
            arrival.Observe(m,sub,0);arrival.Observe(m,cam,already_orbiting?31:requested);
            if(requested==31)m.words[cam+0x158]=31;
        }
        assert(arrival.pending==!already_orbiting);
        if(!already_orbiting) {
            Hook temporary;
            arrival.Step(m,temporary);
            assert(arrival.pending);
        }
        m.words[game+0xa78]=0;m.words[cam+0x170]=already_orbiting?1u<<16:0;
        m.words[cam+0x7c]=std::bit_cast<U32>(inherited);
        float expected=inherited;
        for(unsigned frame=0;frame<120;++frame) {
            arrival.Observe(m,cam,31);orbit.Entry(m,regs);arrival.Step(m,orbit);
            m.words[stack]=std::bit_cast<U32>(102.57225f);orbit.Radius(m,regs);
            const float applied=std::bit_cast<float>(m.words[stack]);
            expected=std::abs(expected-goal)<.1f?goal:expected+(goal-expected)*.1f;
            assert(std::abs(applied-(already_orbiting?before_song:expected))<.001f);
            m.words[cam+0x7c]=m.words[stack];
            m.words[cam+0x170]=1u<<16;
        }
        assert(!arrival.pending&&std::abs(orbit.radius-goal)<.001f);
    }
    // A short eye without an arrival, or one handed back to native recovery,
    // cannot become a retained gameplay orbit.
    for(bool native_orbit:{false,true}) {
        Memory m=base;ArrivalOrbit arrival;Hook orbit;
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        m.words[cam+0x154]=1u<<16;m.words[cam+0x170]=20u<<16;
        if(native_orbit)arrival.Observe(m,cam,31);
        m.words[cam+0x158]=31;m.words[cam+0x170]=0;
        m.words[cam+0x7c]=std::bit_cast<U32>(16.585339f);
        m.words[stack]=std::bit_cast<U32>(102.57225f);
        const auto before=m.words;
        orbit.Entry(m,regs,native_orbit);arrival.Step(m,orbit);orbit.Radius(m,regs);
        assert(!orbit.saved&&m.words==before);
    }
    // Shop entry: the last NORMAL request sees setting 1. The first orbit
    // update already sees 63, then the same main camera crosses 74 and 63.
    for(bool manual_pitch:{false,true}) {
        Memory m=base;ArrivalOrbit arrival;ArrivalLens lens;Hook orbit;
        const auto bits=[](float value){return std::bit_cast<U32>(value);};
        for(U32 setting:{63u,74u}) {
            const U32 table=modes+setting*0x400, row=table+0x100;
            m.words[0x667894+setting*12+8]=table;m.words[table]=0xa0002;m.words[table+4]=row;
            m.words[row+8]=0x20000|(setting==63?220u:400u);
            m.words[row+12]=0x30000|(setting==63?15u:14u);
            m.words[row+28]=0x70000|(setting==63?55u:45u);
        }
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        std::array<U32,64> fp{};fp[18]=bits(44);fp[19]=bits(-8.8f);
        m.words[cam+0x154]=1u<<16;m.words[cam+0x170]=20u<<16;
        m.words[cam+0x7c]=bits(94.73986f);m.words[cam+0x110]=bits(60);
        m.words[cam+0xe0]=m.words[cam+0xe4]=bits(.001f);
        m.words[cam+0xf8]=bits(16);m.words[cam+0xfc]=bits(46);m.words[cam+0x100]=bits(-20);
        arrival.Observe(m,cam,31);orbit.ChangeMode(m,cam,31);
        m.words[cam+0x158]=31;
        int pitch=4000;float expected_fov=60;
        for(unsigned tick=0;tick<180;++tick) {
            const U32 setting=tick<36||tick>=91?63:74;
            const bool entry=tick==0||tick==36||tick==91;
            m.words[cam+0x154]=setting<<16;m.words[cam+0x170]=entry?0:1u<<16;
            m.words[game+0x84]=bits(manual_pitch&&tick==3?12.f:0.f);
            arrival.Observe(m,cam,31);orbit.Entry(m,regs);arrival.Step(m,orbit);
            lens.Step(m,cam);
            if(tick==36) {
                if(manual_pitch)assert(!arrival.follow_pitch);
                else assert(arrival.follow_pitch==std::lround(14.f*(65536.f/360.f)));
            }
            const float goal=setting==63?55.f:45.f;
            expected_fov=std::abs(expected_fov-goal)<.1f?goal:expected_fov+(goal-expected_fov)*.05f;
            assert(std::abs(std::bit_cast<float>(m.words[cam+0x110])-expected_fov)<.001f);
            m.words[stack+4]=0xabcd0000u|static_cast<std::uint16_t>(pitch);
            arrival.Framing(m,regs,fp);
            const int next=static_cast<std::int16_t>(m.words[stack+4]);
            if(tick==0)assert(next<pitch);
            if(manual_pitch&&tick>=3)assert(next==pitch);
            assert((m.words[stack+4]>>16)==0xabcd);
            pitch=next;
            for(U32 offset:{0xf8u,0xfcu,0x100u}) {
                float value=std::bit_cast<float>(m.words[cam+offset]);
                const float target=offset==0xfc?35.2f:0.f;
                if(tick==0)assert(std::abs(target-value)<(offset==0xf8?15.f:offset==0xfc?10.f:19.f));
                value=std::abs(target-value)<.1f?target:value+(target-value)*.001f;
                m.words[cam+offset]=bits(value);
            }
            m.words[stack]=bits(173.89125f);orbit.Radius(m,regs);
            m.words[cam+0x7c]=m.words[stack]; // next native entry inherits the corrected eye
            if(tick==0)assert(std::abs(orbit.radius-98.92987f)<.001f);
            if(tick==1) {
                for(unsigned interruption=0;interruption<3;++interruption) {
                    auto other=m;auto framing=arrival;auto optics=lens;auto orbit_copy=orbit;
                    if(interruption==0)other.words[player+0xdfc]=0xb10000;
                    if(interruption==1)other.words[game+0xa78]=1u<<16;
                    if(interruption==2)other.words[cam+0x154]=44u<<16;
                    const auto before=other.words;
                    orbit_copy.Entry(other,regs);framing.Step(other,orbit_copy);
                    framing.Framing(other,regs,fp);optics.Step(other,cam);
                    assert(!framing.pending&&!framing.follow_pitch&&!framing.follow_aim);
                    assert(!optics.active&&other.words==before);
                }
            }
        }
        assert(std::abs(orbit.radius-136.64f)<.001f);
        assert(m.words[cam+0xf8]==bits(0)&&m.words[cam+0x100]==bits(0));
        assert(std::abs(std::bit_cast<float>(m.words[cam+0xfc])-35.2f)<.1f);
    }
    // The chest capture changes follow settings 1 -> 61 during the pull.
    // A different action and another follow profile must take the same route.
    for(U32 source_mode:{20u,21u,0u})for(U32 setting:{61u,17u}) {
        Memory m=base;ArrivalOrbit arrival;Hook orbit;
        std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
        m.words[0x667894+setting*12+8]=modes+0x200;
        m.words[modes+0x200]=0xa0002;m.words[modes+0x204]=params+0x200;
        m.words[params+0x204]=0x100b4;m.words[params+0x208]=0x200f0;
        m.words[params+0x20c]=0x3000f;
        m.words[cam+0x154]=setting<<16;m.words[cam+0x158]=source_mode;
        m.words[cam+0x170]=0x10008;m.words[cam+0x7c]=std::bit_cast<U32>(71.2052f);
        arrival.Observe(m,cam,31);orbit.ChangeMode(m,cam,31);
        m.words[cam+0x158]=31;m.words[cam+0x170]=8;
        for(unsigned tick=0;tick<120;++tick) {
            arrival.Observe(m,cam,31);orbit.Entry(m,regs);arrival.Step(m,orbit);
            m.words[stack]=std::bit_cast<U32>(tick==0?422.3499f:192.21387f);
            orbit.Radius(m,regs);
            assert(orbit.radius==std::bit_cast<float>(m.words[stack]));
            assert(!arrival.follow_pitch&&!arrival.follow_aim);
            if(tick==0&&source_mode!=0)assert(orbit.radius==71.2052f);
            if(tick==1)assert(orbit.radius>71.2052f&&orbit.radius<100.f);
            m.words[cam+0x170]=1u<<16;
        }
        assert(!arrival.pending&&std::abs(orbit.radius-156.16f)<.001f);
    }
    // Keep an in-range orbit, and guard against an invalid or interrupted handoff.
    for(unsigned scenario=0;scenario<9;++scenario) {
        Memory m=base;ArrivalOrbit arrival;Hook orbit;std::array<U32,16> regs{};
        regs[0]=cam;regs[13]=stack;m.words[cam+0x154]=1u<<16;
        m.words[cam+0x170]=(scenario==0?1u:20u)<<16;
        arrival.Observe(m,cam,31);
        if(scenario==1){
            m.words[cam+0xf0]=std::bit_cast<U32>(150.f);m.words[cam+0x170]=1u<<16;
            arrival.Observe(m,cam,0);
        }
        if(scenario==2)m.words[cam+0x154]=2u<<16;
        if(scenario==3)m.words[player+0x11db0]=0x800000;
        if(scenario==4)m.words[player+0xdfc]=0xb10000;
        if(scenario==5)m.words[modes]=0xa0005;
        if(scenario==6)m.words[player+0x1fc]=1u<<24;
        m.words[cam+0x158]=31;m.words[cam+0x170]=scenario==7?8:0;
        const float initial=scenario<2?148.f:240.f;
        m.words[cam+0x7c]=std::bit_cast<U32>(initial);m.words[stack]=std::bit_cast<U32>(180.f);
        orbit.Entry(m,regs,scenario==8);arrival.Step(m,orbit);orbit.Radius(m,regs);
        assert((!arrival.pending||scenario==7)&&std::bit_cast<float>(m.words[stack])==(scenario==8?180.f:initial));
    }
}
int main(int argc,char** argv){
    FixedViewReturnChecks();
    DoorEntryChecks();
    ArrivalOrbitChecks();
    Memory m;Hook hook;const U32 context=0x900000,game=0xa00000,player=0xb00000,cam=game+0x408,stack=0xc00000;
    m.words[0x72f5c0]=context;m.words[context+0x16c]=game;
    m.words[game+0x13c]=0x400;m.words[game+0xa78]=0;
    m.words[cam+0xa0]=game;m.words[cam+0xa4]=player;m.words[game+0x20dc]=player;
    m.words[player]=0x20000;
    std::array<U32,16> regs{};regs[0]=cam;regs[13]=stack;
    for(bool match_follow:{false,true})for(U32 form:{1u,2u,4u}){
        use_c_stick_distance=match_follow;
        hook={};m.words[player+0x1fc]=form<<24;m.words[cam+0x158]=31;m.words[cam+0x170]=0;
        for(unsigned i=0;i<3;++i){m.words[cam+0x50+i*4]=0;m.words[cam+0x74+i*4]=std::bit_cast<U32>(i==2?230.f:0.f);}
        // +F0 can still carry a stale lock-on/interpolation sample.
        m.words[cam+0xf0]=std::bit_cast<U32>(195.f);
        auto before=m.words;hook.Entry(m,regs);assert(m.words==before&&regs[4]==cam&&hook.radius==230);
        m.words[cam+0x170]=1u<<16;
        // Replay both observed branches: 277 -> 184 -> 165, and normal ~160.
        for(float calculated:{277.f,184.f,165.f,160.f,170.65639f,159.63138f,157.42638f,174.62465f,163.53f,160.55363f}){
            m.words[stack]=std::bit_cast<U32>(calculated);m.words[stack+4]=0x12345678;
            before=m.words;auto expected=before;expected[stack]=std::bit_cast<U32>(230.f);
            hook.Radius(m,regs);assert(m.words==expected&&regs[2]==stack);
            hook.Entry(m,regs);assert(hook.radius==230);
        }
        // Distance diagnostic replays only S1; S0 must not be clobbered there.
        std::array<U32,64> fp{};fp.fill(0xabcdef01);auto expected=fp;expected[1]=m.words[cam+0xf0];
        hook.Distance(m,cam,fp);assert(fp==expected);
        // A second real lock-on escapes Restoration's sticky free camera.
        regs[0]=cam;regs[1]=9;regs[14]=0x7d08fc;regs[15]=LockPC+4;
        hook.LockMode(m,regs);assert(regs[0]==0&&regs[15]==regs[14]);
        // Battle mode (14), unlock, then orbit captures the new visible distance.
        hook.ChangeMode(m,cam,14);assert(!hook.saved);
        hook.ChangeMode(m,cam,0);
        regs[0]=cam;m.words[cam+0x74+8]=std::bit_cast<U32>(240.f);m.words[cam+0x170]=0;
        hook.Entry(m,regs);assert(hook.saved&&hook.radius==240);
        // Switching forms cannot write the old form's radius into the new one.
        m.words[player+0x1fc]=3u<<24;m.words[stack]=std::bit_cast<U32>(120.f);
        before=m.words;hook.Radius(m,regs);assert(m.words==before);
    }
    // Fierce Deity holds its entry orbit only with matching follow distance enabled.
    hook={};m.words[player+0x1fc]=0;regs[0]=cam;
    use_c_stick_distance=true;
    hook.Entry(m,regs);assert(hook.saved && hook.radius==240.f);
    hook.Radius(m,regs);assert(std::bit_cast<float>(m.words[stack])==240.f);
    use_c_stick_distance=false;
    for(U32 form:{0u,3u,5u}){
        m.words[player+0x1fc]=form<<24;regs[0]=cam;regs[1]=9;regs[15]=LockPC+4;
        hook.Entry(m,regs);assert(!hook.saved);
    }
    for(U32 form:{0u,1u,2u,3u,4u,5u})for(U32 mode:{9u,10u}) {
        Memory lock=m;
        lock.words[player+0x1fc]=form<<24;
        regs[0]=cam;regs[1]=mode;regs[15]=LockPC+4;hook.LockMode(lock,regs);
        if(form<5)assert(regs[0]==0 && regs[15]==regs[14]);
        else assert(regs[0]==cam && regs[3]==mode-9 && regs[15]==LockPC+4);
        lock.words[player+0xdfc]=0;
        for(U32 previous:{10u,31u}) {
            lock.words[cam+0x158]=previous;
            lock.words[player+0x11db0]=0x20000;
            assert(hook.RequestedMode(lock,cam,31)==(form<5?10u:31u));
            lock.words[player+0x11db0]=0;
            assert(hook.RequestedMode(lock,cam,31)==31);
        }
    }
    m.words[player+0x1fc]=2u<<24;
    for(U32 mode:{0u,11u,14u,31u}){
        regs[0]=cam;regs[1]=mode;regs[15]=LockPC+4;hook.LockMode(m,regs);
        assert(regs[3]==mode-9&&regs[0]==cam&&regs[15]==LockPC+4);
    }
    // Recorded 0 -> 31 transition retained lock-on bit3 for exactly one
    // frame. Clear just that bit before the native handler chooses its aim.
    for(U32 previous:{0u,9u,14u,31u}) {
        hook={};regs[0]=cam;regs[4]=cam;regs[1]=31;
        m.words[cam+0x158]=previous;m.words[cam+0x170]=0x10048;
        hook.ChangeMode(m,cam,31);m.words[cam+0x158]=31;
        const auto before=m.words;auto expected=before;
        if(previous==0)expected[cam+0x170]&=~8u;
        hook.Entry(m,regs);assert(m.words==expected);
    }
    // Playground flight and the hookshot climb both left +BC and bit 3
    // populated when stick control began without a player-owned target.
    for(U32 previous:{5u,22u})for(U32 form:{0u,1u,2u,3u,4u}) {
        Memory frame=m;
        constexpr U32 modes=0xd00000,params=0xd10000,old_target=0x97d8190;
        frame.words[0x667894+12+8]=modes;frame.words[modes]=0xa0002;frame.words[modes+4]=params;
        frame.words[cam+0x154]=1u<<16;frame.words[cam+0x158]=previous;
        frame.words[cam+0xbc]=old_target;frame.words[player+0xdfc]=0;
        frame.words[player+0x1fc]=form<<24;
        frame.words[player+0x11db0]=previous==22?0x2008:0x40000;
        for(unsigned scenario=0;scenario<7;++scenario) {
            auto state=frame;Hook orbit;auto registers=regs;registers[0]=cam;
            orbit.ChangeMode(state,cam,31);state.words[cam+0x158]=31;
            state.words[cam+0x170]=0x48;
            if(scenario==1)state.words[player+0xdfc]=old_target; // reacquired before entry
            if(scenario==2)state.words[player+0x11db0]|=0x20000; // parallel targeting
            if(scenario==3)state.words[player+0x11db0]|=0x8000; // active lock
            if(scenario==4)state.words[cam+0x170]|=0x10000; // ongoing orbit
            if(scenario==5)state.words[modes]=0x40020; // scripted follow setting
            if(scenario==6)state.words[player+0x11db0]|=0x800000; // mounted
            auto expected=state.words;
            if(!scenario)expected[cam+0x170]=0x40;
            orbit.Entry(state,registers);
            assert(state.words==expected);
        }
    }
    // Recorded second enemy lock: mode31 remains requested even though bit3
    // rises again. Friendly targets use KEEPON and enemies use BATTLE.
    const U32 enemy=0xd00000;m.words[cam+0xbc]=enemy;
    m.words[player+0x11db0]=0x8000;m.words[player+0xdfc]=enemy;
    for(U32 form:{0u,1u,2u,3u,4u,5u})for(U32 category:{4u,5u,6u,9u})
    for(U32 active:{0u,8u})for(U32 previous:{0u,9u,10u,14u,31u}) {
        m.words[player+0x1fc]=form<<24;m.words[enemy]=(category<<16)|0x123;
        m.words[cam+0x170]=0x10000|active;m.words[cam+0x158]=previous;
        const auto before=m.words;
        const bool locked=form<5 && active && previous!=0;
        const U32 locked_mode=category==5 || category==9 ? 14u : 9u;
        assert(hook.RequestedMode(m,cam,31)==(locked?locked_mode:31u));
        for(U32 requested:{0u,9u,10u,14u,5u})assert(hook.RequestedMode(m,cam,requested)==requested);
        // First orbit frame after unlock must still take the stale-flag fix.
        m.words[cam+0x158]=0;assert(hook.RequestedMode(m,cam,31)==31);
        m.words[cam+0x158]=previous;assert(m.words==before);
    }
    // Replay held-stick frames: enter battle once and never alternate 14/31.
    for(U32 form:{0u,1u,2u,3u,4u})for(U32 category:{5u,9u}) {
        hook={};m.words[player+0x1fc]=form<<24;m.words[enemy]=(category<<16)|0x123;
        // Captured active enemy lock has bit15, with bit16 absent.
        m.words[player+0x11db0]=0x8000;m.words[player+0xdfc]=enemy;
        m.words[cam+0x170]=0x10008;m.words[cam+0x158]=31;
        unsigned transitions=0;
        for(unsigned frame=0;frame<120;++frame) {
            const auto effective=hook.RequestedMode(m,cam,31);
            assert(effective==14);
            transitions+=m.words[cam+0x158]!=effective;
            hook.ChangeMode(m,cam,effective);m.words[cam+0x158]=effective;
        }
        assert(transitions==1);
        // Unlock keeps its native transition, then clears only the stale flag
        // and recaptures the free-camera distance without retaining battle.
        assert(hook.RequestedMode(m,cam,0)==0);hook.ChangeMode(m,cam,0);
        m.words[cam+0x158]=0;
        assert(hook.RequestedMode(m,cam,31)==31);hook.ChangeMode(m,cam,31);
        m.words[cam+0x158]=31;regs[0]=cam;hook.Entry(m,regs);
        assert(m.words[cam+0x170]==0x10000);
        assert(hook.saved==SupportedForm(form));
        assert(hook.RequestedMode(m,cam,31)==31);
    }
    // Clock Town dog capture: Deku NORMAL -> FREECAMERA retained bit3,
    // then native radius jumped151.38 ->280.21 ->183.83. Deku needs stale
    // target cleanup too, without adopting the other forms' radius override.
    for(U32 previous:{0u,14u}) {
        hook={};m.words[player+0x1fc]=3u<<24;m.words[cam+0x158]=previous;
        m.words[cam+0x170]=0x10048;m.words[player+0x11db0]=0;m.words[player+0xdfc]=0;
        const auto before=m.words;
        hook.ChangeMode(m,cam,31);assert(m.words==before&&hook.release_target);
        m.words[cam+0x158]=31;regs[0]=cam;hook.Entry(m,regs);
        auto expected=before;expected[cam+0x158]=31;expected[cam+0x170]=0x10040;
        assert(m.words==expected&&!hook.saved&&!hook.release_target);
        m.words[stack]=std::bit_cast<U32>(159.7f);const auto untouched=m.words;
        hook.Radius(m,regs);assert(m.words==untouched);
    }
    // An active Deku target and flower-flight takeover retain native state.
    for(U32 previous:{14u,5u}) {
        hook={};m.words[cam+0x158]=previous;m.words[cam+0x170]=0x10008;
        m.words[player+0x11db0]=0x8000;m.words[player+0xdfc]=enemy;
        hook.ChangeMode(m,cam,31);assert(!hook.release_target);
        m.words[cam+0x158]=31;const auto before=m.words;
        hook.Entry(m,regs);assert(m.words==before&&!hook.saved);
    }
    // Recorded release at 222.084: mode14/request31, camera bit3 and enemy
    // pointer linger, but player_flags/player_target both become zero.
    for(U32 form:{1u,2u,4u}) {
        hook={};m.words[player+0x1fc]=form<<24;m.words[cam+0x158]=14;
        m.words[cam+0x170]=0x10048;m.words[player+0x11db0]=0;
        m.words[player+0xdfc]=0;
        const auto before=m.words;
        assert(hook.RequestedMode(m,cam,31)==31);
        hook.ChangeMode(m,cam,31);assert(m.words==before&&hook.release_target);
        m.words[cam+0x158]=31;regs[0]=cam;hook.Entry(m,regs);
        auto expected=before;expected[cam+0x158]=31;expected[cam+0x170]=0x10040;
        assert(m.words==expected&&hook.saved&&hook.radius==240);
        for(unsigned frame=0;frame<60;++frame) {
            assert(hook.RequestedMode(m,cam,31)==31);
            hook.ChangeMode(m,cam,31);hook.Entry(m,regs);
            assert(m.words==expected&&hook.radius==240);
        }
        // A fresh enemy lock must still enter battle, and stay there with stick.
        m.words[player+0x11db0]=0x8000;m.words[player+0xdfc]=enemy;
        m.words[cam+0x170]|=8;
        assert(hook.RequestedMode(m,cam,31)==14);
        hook.ChangeMode(m,cam,14);m.words[cam+0x158]=14;
        assert(hook.RequestedMode(m,cam,31)==14);
    }
    m.words[cam+0xbc]=0;assert(hook.RequestedMode(m,cam,31)==31);
    // Replay arrival at the actual free-camera handler, including a handover
    // delayed until after the mode request and temporary loss of ground contact.
    const U32 modes=0xe00000,params=0xe00100;
    m.words[0x667894+12+8]=modes;m.words[0x667894+24+8]=modes;
    m.words[modes+4]=params;m.words[params+28]=(7u<<16)|45;
    m.words[player+0x11db0]=0;m.words[player+0x11db8]=0;m.words[player+0xdfc]=0;
    m.words[cam+0xe8]=std::bit_cast<U32>(.015810627f);
    for(U32 f:{1u,2u,3u,4u})for(U32 kind:{2u,24u})
    for(float starting_radius:{300.f,183.42578f,172.50275f}) {
        ArrivalLens arrival;Hook orbit;m.words[player+0x1fc]=f<<24;
        m.words[modes]=(10u<<16)|kind;
        const U32 maximum=kind==2?320:300;m.words[params+8]=(2u<<16)|maximum;
        m.words[cam+0x154]=1u<<16;m.words[cam+0x158]=0;
        m.words[cam+0x170]=0;m.words[cam+0x110]=std::bit_cast<U32>(59.84f);
        m.words[game+0xa78]=1u<<16; // Soaring subcamera still active
        arrival.Observe(m,cam,31);assert(!arrival.active);
        m.words[cam+0x158]=31;arrival.Step(m,cam);assert(!arrival.active);
        m.words[game+0xa78]=0;
        for(unsigned axis=0;axis<3;++axis) {
            m.words[cam+0x50+axis*4]=0;
            m.words[cam+0x74+axis*4]=std::bit_cast<U32>(axis==2?starting_radius:0.f);
        }
        const float heights[]={0,80,74,36,44};
        const float destination=float(maximum)*(.8f*heights[f]+13.6f)*.01f;
        assert(std::abs(*NormalRadius(m,1,player,f)-destination)<.0001f);
        if(f==4&&kind==2)assert(std::abs(destination-156.16f)<.0001f);
        if(f==3&&kind==24)assert(std::abs(destination-127.2f)<.0001f);
        float expected_fov=59.84f;
        regs[0]=cam;regs[4]=cam;regs[13]=stack;
        for(unsigned frame=0;frame<180;++frame) {
            m.words[player+0x94]=frame%4==0?0:0x81;
            m.words[stack]=std::bit_cast<U32>(270.f);
            auto before=m.words;
            const auto ease=[](float from,float to){return std::abs(from-to)<.1f?to:from+(to-from)*.05f;};
            expected_fov=ease(expected_fov,45.f);
            arrival.Observe(m,cam,31);arrival.Step(m,cam);
            orbit.Entry(m,regs);orbit.Radius(m,regs);
            before[cam+0x110]=std::bit_cast<U32>(expected_fov);
            // Arrival lens recovery must not replace the native distance.
            before[stack]=std::bit_cast<U32>(SupportedForm(f)?starting_radius:270.f);assert(m.words==before);
            m.words[cam+0x170]=0x10000;
        }
        assert(expected_fov==45.f);
        assert(arrival.active); // keep corrected baseline while orbiting
        arrival.Observe(m,cam,9);assert(!arrival.active);
    }
    {
        ArrivalLens lens;
        m.words[player+0x1fc]=1u<<24;
        m.words[cam+0x158]=2;m.words[cam+0x170]=0;
        m.words[cam+0x110]=std::bit_cast<U32>(69.153366f);
        lens.Observe(m,cam,31);
        m.words[cam+0x158]=31;
        for(unsigned frame=0;frame<150;++frame) {
            lens.Step(m,cam);
            m.words[cam+0x170]=0x10000;
        }
        assert(lens.active&&m.words[cam+0x110]==std::bit_cast<U32>(45.f));
    }
    {
        // Zora swim capture: mode 2 widens the lens, then mode 21 starts
        // narrowing it before the held C-stick takes over at 65.955795 degrees.
        auto swim=m;
        ArrivalLens lens;
        swim.words[player+0x1fc]=2u<<24;
        swim.words[player+0x11db0]=0x80000;
        swim.words[player+0x11db8]=0x8000;
        swim.words[cam+0x154]=2u<<16;
        swim.words[cam+0x158]=2;
        swim.words[cam+0x110]=std::bit_cast<U32>(80.38453f);
        lens.Observe(swim,cam,21);
        swim.words[cam+0x158]=21;
        swim.words[cam+0x110]=std::bit_cast<U32>(65.955795f);
        lens.Observe(swim,cam,31);
        swim.words[cam+0x158]=31;
        swim.words[cam+0x170]=0;
        for(unsigned frame=0;frame<150;++frame) {
            const float fov=std::bit_cast<float>(swim.words[cam+0x110]);
            auto expected=swim.words;
            expected[cam+0x110]=std::bit_cast<U32>(fov-45.f<.1f?45.f:fov+(45.f-fov)*.05f);
            lens.Observe(swim,cam,31);
            lens.Step(swim,cam);
            assert(swim.words==expected);
            swim.words[cam+0x170]=1u<<16;
        }
        assert(swim.words[cam+0x110]==std::bit_cast<U32>(45.f));
    }
    {
        // Ground roll release: two native NORMAL updates precede the first stick input.
        auto roll=m;
        roll.words[player+0x1fc]=1u<<24;
        roll.words[player+0x94]=0x81;
        roll.words[player+0x11db8]=0;
        roll.words[game+0x148]=0x11;
        ArrivalLens lens;
        roll.words[cam+0x158]=2;
        for(float fov:{69.75279f,68.51515f}) {
            roll.words[cam+0x110]=std::bit_cast<U32>(fov);
            const auto before=roll.words;
            lens.Observe(roll,cam,0);
            assert(roll.words==before);
            roll.words[cam+0x158]=0;
        }
        roll.words[cam+0x110]=std::bit_cast<U32>(67.33939f);
        lens.Observe(roll,cam,31);
        roll.words[cam+0x158]=31;
        roll.words[cam+0x170]=0;
        for(unsigned frame=0;frame<130;++frame) {
            const auto fov=std::bit_cast<float>(roll.words[cam+0x110]);
            auto expected=roll.words;
            expected[cam+0x110]=std::bit_cast<U32>(fov-45.f<.1f?45.f:fov+(45.f-fov)*.05f);
            lens.Step(roll,cam);
            assert(roll.words==expected);
            roll.words[cam+0x170]=1u<<16;
            lens.Observe(roll,cam,31);
        }
        assert(roll.words[cam+0x110]==std::bit_cast<U32>(45.f));
    }
    for(bool direct:{false,true}) {
        // Both ramp captures: the stick took over either directly from the
        // jump at 74.86658 degrees or during the airborne return at 66.20647.
        auto ramp=m;
        ramp.words[player+0x1fc]=1u<<24;
        ramp.words[player+0x94]=0;
        ramp.words[game+0x148]=0x11;
        ramp.words[cam+0x158]=26;
        ramp.words[cam+0x110]=std::bit_cast<U32>(direct?74.86658f:75.37f);
        ArrivalLens lens;
        if(direct) {
            ramp.words[player+0x11db8]=0x81000;
            ramp.words[player+0x94]=0x800;
            const auto jumping=ramp.words;
            lens.Observe(ramp,cam,26);
            assert(ramp.words==jumping && !lens.wide_return);
        } else {
            lens.Observe(ramp,cam,21);
            ramp.words[cam+0x158]=21;
            ramp.words[cam+0x110]=std::bit_cast<U32>(69.93f);
            lens.Observe(ramp,cam,21);
            ramp.words[cam+0x110]=std::bit_cast<U32>(66.20647f);
        }
        lens.Observe(ramp,cam,31);
        ramp.words[cam+0x158]=31;
        ramp.words[cam+0x170]=0;
        for(unsigned frame=0;frame<167;++frame) {
            if(direct && frame==4)ramp.words[player+0x11db8]=0;
            if(frame==24)ramp.words[player+0x94]=0x81;
            const float current=std::bit_cast<float>(ramp.words[cam+0x110]);
            auto expected=ramp.words;
            expected[cam+0x110]=std::bit_cast<U32>(current-45.f<.1f?45.f:current+(45.f-current)*.05f);
            lens.Observe(ramp,cam,31);
            lens.Step(ramp,cam);
            assert(ramp.words==expected);
            ramp.words[cam+0x170]=1u<<16;
        }
        assert(lens.active&&ramp.words[cam+0x110]==std::bit_cast<U32>(45.f));
    }
    {
        // Second shoreline landing: fast swim -> jump -> still -> one NORMAL
        // update -> free camera. The native lens then stayed at 63.87665.
        auto shore=m;
        shore.words[game+0x148]=0x17;
        shore.words[player+0x1fc]=2u<<24;
        shore.words[cam+0x170]=0;
        ArrivalLens lens;
        const auto request=[&](U32 setting,U32 previous,U32 next,float fov) {
            shore.words[cam+0x154]=setting<<16;
            shore.words[cam+0x158]=previous;
            shore.words[cam+0x110]=std::bit_cast<U32>(fov);
            auto before=shore.words;
            lens.Observe(shore,cam,next);
            assert(shore.words==before); // native swim and landing still own the lens
        };
        request(2,2,1,76.45179f);
        request(1,1,1,76.45179f);
        request(1,1,16,74.8792f);
        request(1,16,16,64.56503f);
        request(1,16,0,64.26353f);
        const auto landing=lens;
        for(unsigned interruption=0;interruption<5;++interruption) {
            lens=landing;
            auto original=shore;
            if(interruption==0)shore.words[game+0x148]++;
            if(interruption==1)shore.words[player+0x1fc]=4u<<24;
            if(interruption==2)request(1,0,11,64.1f); // dialogue
            if(interruption==3)shore.words[game+0xa78]=1u<<16;
            request(1,0,31,interruption==4?70.f:63.87665f);
            shore.words[cam+0x158]=31;
            auto before=shore.words;lens.Step(shore,cam);
            assert(!lens.active&&shore.words==before);
            shore=original;
        }
        lens=landing;
        request(1,0,31,63.87665f);
        shore.words[cam+0x158]=31;
        for(int frame=0;frame<140;++frame) {
            lens.Observe(shore,cam,31);
            auto expected=shore.words;
            const float fov=std::bit_cast<float>(expected[cam+0x110]);
            expected[cam+0x110]=std::bit_cast<U32>(fov-45.f<.1f?45.f:fov+(45.f-fov)*.05f);
            lens.Step(shore,cam);
            assert(shore.words==expected);
            shore.words[cam+0x170]=1u<<16;
        }
        assert(shore.words[cam+0x110]==std::bit_cast<U32>(45.f));
    }
    // Ordinary gameplay, active lock-on, and flight never start arrival recovery.
    for(U32 f:{1u,2u,3u,4u})for(float native:{45.f,65.f,79.800156f,80.f}) {
        ArrivalLens arrival;m.words[player+0x1fc]=f<<24;
        m.words[cam+0x158]=31;m.words[cam+0x170]=0;
        m.words[cam+0x110]=std::bit_cast<U32>(native);
        const auto before=m.words;arrival.Step(m,cam);assert(!arrival.active&&m.words==before);
    }
    m.words[player+0x1fc]=3u<<24;m.words[cam+0x110]=std::bit_cast<U32>(59.84f);
    for(U32 flags:{0x100u,0x200u,0x2000u}) {
        ArrivalLens arrival;m.words[player+0x11db8]=flags;
        arrival.Step(m,cam);assert(!arrival.active);
    }
    m.words[player+0x11db8]=0;
    for(U32 phase:{8u,0x10000u}) {
        ArrivalLens arrival;m.words[cam+0x170]=phase;
        arrival.Step(m,cam);assert(!arrival.active);
    }
    ArrivalLens arrival;m.words[cam+0x170]=0;arrival.Step(m,cam);assert(arrival.active);
    // Do not apply stale recovery to a new form or a native lens override.
    m.words[player+0x1fc]=4u<<24;
    auto before=m.words;arrival.Step(m,cam);assert(!arrival.active&&m.words==before);
    arrival.Step(m,cam);assert(arrival.active);
    m.words[cam+0x110]=std::bit_cast<U32>(80.f);
    before=m.words;arrival.Step(m,cam);assert(!arrival.active&&m.words==before);
    // Ocarina capture: main FREECAMERA retains phase1 and its173.02684 orbit,
    // but the returning ITEM1 subcamera overwrites FOV45.198944 with69.160095.
    // Recover only that lens, even though there is no fresh mode31 entry.
    const U32 subcam=cam+0x198;
    m.words[subcam+0xa0]=game;m.words[subcam+0xa4]=player;
    // Disable only Restoration's movable ocarina camera. The main camera,
    // other subcamera states, and all non-free-camera requests remain native.
    for(U32 index:{0u,1u,2u})for(U32 state:{1u,0x13u,0x14u,0x15u})
    for(U32 candidate:{cam,subcam})for(U32 requested:{0u,5u,9u,10u,14u,31u}) {
        m.words[game+0xa78]=index<<16;m.words[subcam+0x154]=state<<16;
        const auto before=m.words;
        const bool ocarina=index==1&&state==0x13&&candidate==subcam&&requested==31;
        assert(hook.RequestedMode(m,candidate,requested)==(ocarina?0u:requested));
        assert(m.words==before);
    }
    m.words[game+0xa78]=1u<<16;m.words[subcam+0x154]=0x13u<<16;
    m.words[subcam+0xa0]=0;
    assert(hook.RequestedMode(m,subcam,31)==31);
    m.words[subcam+0xa0]=game;
    m.words[game+0x13c]=0;
    assert(hook.RequestedMode(m,subcam,31)==31);
    m.words[game+0x13c]=0x400;
    // Capture replays: chest (Deku), ocarina and bottle. The last published
    // chest frame is 59.69585, then the main camera actually receives 59.725506.
    // A fourth shot exercises a narrower lens and another subcamera slot.
    m.words[game+0x148]=0x17;
    struct Shot { U32 setting,index; float published,received,goal; };
    for(const Shot shot: {Shot{18,1,59.69585f,59.725506f,45.f},Shot{19,1,69.f,69.160095f,45.f},
                          Shot{20,1,65.f,65.f,45.f},Shot{44,2,34.9f,35.f,55.f}}) {
        for(U32 f:{1u,2u,3u,4u}) {
            auto replay=m;ScriptedViewReturn lens;EntryRecoveryOrbit entry;PullbackReturnAim aim;
            const U32 sub=cam+shot.index*0x198;
            replay.words[params+28]=(7u<<16)|static_cast<U32>(shot.goal);
            replay.words[player+0x1fc]=f<<24;replay.words[player+0x11db8]=0;
            replay.words[cam+0x154]=1u<<16;replay.words[cam+0x158]=31;replay.words[cam+0x170]=0x10000;
            replay.words[cam+0x110]=std::bit_cast<U32>(shot.goal);
            replay.words[game+0xa78]=shot.index<<16;replay.words[sub+0xa0]=game;replay.words[sub+0xa4]=enemy;
            replay.words[sub+0x154]=shot.setting<<16;replay.words[sub+0x110]=std::bit_cast<U32>(shot.published);
            const auto behind_shot=replay.words;
            lens.ObserveView(replay,sub);lens.Step(replay,cam,entry,aim);lens.Step(replay,sub,entry,aim);
            assert(lens.pending&&!lens.active&&replay.words==behind_shot);
            float expected=shot.received;
            replay.words[game+0xa78]=0;replay.words[cam+0x110]=std::bit_cast<U32>(expected);
            for(unsigned frame=0;frame<180;++frame) {
                auto before=replay.words;lens.Step(replay,cam,entry,aim);lens.ObserveView(replay,cam);
                expected=std::abs(expected-shot.goal)<.1f?shot.goal:expected+(shot.goal-expected)*.05f;
                before[cam+0x110]=std::bit_cast<U32>(expected);
                assert(replay.words==before); // lens only; orbit, aim and actors are untouched
            }
            assert(expected==shot.goal&&!lens.active&&!lens.pending);
            if(shot.goal==45.f)assert(std::abs(std::bit_cast<float>(MM3D::CameraLive::ProjectionValue(
                replay.words[cam+0x110],65.f))-65.f)<.001f);
        }
    }
    // Inverted Time returns through ten NORMAL publications before the
    // player's first stick input. The orbit settles, but FREECAMERA holds FOV.
    for (unsigned scenario=0; scenario<3; ++scenario) {
        auto shot=m;ScriptedViewReturn view;EntryRecoveryOrbit orbit;PullbackReturnAim aim;
        shot.words[player+0x1fc]=4u<<24;
        shot.words[cam+0x154]=1u<<16;shot.words[cam+0x158]=0;shot.words[cam+0x170]=1u<<16;
        shot.words[params+28]=0x7002d;
        shot.words[game+0xa78]=1u<<16;shot.words[subcam+0x154]=22u<<16;
        view.ObserveView(shot,subcam);
        shot.words[game+0xa78]=0;
        for (float fov : {74.03319f,73.3992f,72.65122f,71.75949f,70.73519f,69.6206f,
                          68.46882f,67.33098f,66.23044f,65.17613f}) {
            shot.words[cam+0x110]=std::bit_cast<U32>(fov);
            const auto before=shot.words;
            view.ObserveView(shot,cam);
            assert(view.pending && shot.words==before);
        }
        if (scenario) {
            // NORMAL finishes unaided, or another lens takes over.
            shot.words[cam+0x110]=std::bit_cast<U32>(scenario==1?45.f:72.f);
            view.ObserveView(shot,cam);assert(!view.pending);
        }
        shot.words[cam+0x158]=31;
        auto expected=shot.words;
        for (unsigned tick=0;tick<150;++tick) {
            assert(!view.Step(shot,cam,orbit,aim));
            if (!scenario) {
                float lens=std::bit_cast<float>(expected[cam+0x110]);
                expected[cam+0x110]=std::bit_cast<U32>(lens-45.f<.1f?45.f:lens+(45.f-lens)*.05f);
            }
            assert(shot.words==expected && !orbit.active);
        }
        assert(!view.active);
    }
    // Replay the captured Deku -> Goron handoff. The subcamera sees both
    // identities and the first stick update inherits the outgoing radius.
    for(U32 from:{1u,2u,3u,4u})for(U32 to:{1u,2u,4u}) {
        auto shot=m;ScriptedViewReturn view;EntryRecoveryOrbit entry;PullbackReturnAim aim;Hook orbit;
        shot.words[player+0x1fc]=from<<24;shot.words[player+0x11db8]=0;
        shot.words[cam+0x154]=1u<<16;shot.words[cam+0x158]=31;shot.words[cam+0x170]=1u<<16;
        shot.words[cam+0x110]=std::bit_cast<U32>(45.f);
        shot.words[game+0xa78]=1u<<16;shot.words[subcam+0x158]=1;shot.words[subcam+0x154]=27u<<16;
        view.ObserveView(shot,subcam);
        const float inherited=from==3?135.35262f:NormalRadius(shot,GameplaySetting,player,from).value();
        shot.words[player+0x1fc]=to<<24;
        view.ObserveView(shot,subcam);view.ObserveView(shot,subcam);
        assert(view.form_changed==(from!=to));
        shot.words[game+0xa78]=0;shot.words[cam+0xf0]=std::bit_cast<U32>(inherited);
        assert(view.Step(shot,cam,entry,aim)==(from!=to));
        if(from==to)continue;
        assert(entry.active && entry.source==EntryRecoveryOrbit::DestinationSource::FormChange && !aim.pulled_back);
        const auto goal=NormalRadius(shot,GameplaySetting,player,to).value();
        assert(entry.return_radius==goal);
        std::array<U32,64> fp{};fp[0]=std::bit_cast<U32>(151.69525f);fp[1]=shot.words[cam+0xf0];
        entry.ReturnDistance(cam,fp);assert(fp[0]==std::bit_cast<U32>(goal));
        std::array<U32,16> r{};r[4]=cam;r[13]=0xd01000;shot.words[r[13]]=fp[0];
        entry.FinishReturn(shot,r,orbit);assert(orbit.saved && orbit.radius==goal && !entry.active);
    }
    // A main-camera jump/target/native view between the shot and a later
    // free-camera update must end the handoff. Also interrupt mid-recovery.
    for(unsigned scenario=0;scenario<12;++scenario) {
        auto shot=m;ScriptedViewReturn lens;EntryRecoveryOrbit entry;PullbackReturnAim aim;
        shot.words[player+0x1fc]=3u<<24;shot.words[player+0x11db8]=0;
        shot.words[cam+0x154]=1u<<16;shot.words[cam+0x158]=31;shot.words[cam+0x170]=0x10000;
        shot.words[game+0xa78]=1u<<16;
        if(scenario==0)shot.words[subcam+0xa0]=0;
        if(scenario==1)shot.words[game+0xa78]=4u<<16;
        if(scenario==2)shot.words[cam+0xa4]=enemy;
        lens.ObserveView(shot,subcam);
        shot.words[game+0xa78]=0;shot.words[cam+0xa4]=player;
        shot.words[cam+0x110]=std::bit_cast<U32>(59.725506f);
        if(scenario==3)shot.words[cam+0x170]|=8;
        if(scenario==4)shot.words[player+0x1fc]=1u<<24;
        if(scenario==5)shot.words[player+0x11db8]=0x200;
        if(scenario==6){shot.words[cam+0x158]=1;lens.ObserveView(shot,cam);shot.words[cam+0x158]=31;}
        if(scenario==7){lens.Step(shot,cam,entry,aim);assert(lens.active);shot.words[cam+0x110]=std::bit_cast<U32>(60.f);}
        if(scenario==8)shot.words[game+0x148]++;
        if(scenario==9)shot.words[cam+0x110]=0x7fc00000;
        if(scenario==10)shot.words[player+0xdfc]=enemy;
        if(scenario==11){lens.Step(shot,cam,entry,aim);assert(lens.active);shot.words[cam+0x158]=10;lens.ObserveView(shot,cam);}
        const auto before=shot.words;lens.Step(shot,cam,entry,aim);assert(shot.words==before&&!lens.pending&&!lens.active);
    }
    // A second shot takes ownership during recovery. Only its final live lens
    // is used when the main camera resumes in a different ordinary follow row.
    {
        auto shot=m;ScriptedViewReturn lens;EntryRecoveryOrbit entry;PullbackReturnAim aim;
        shot.words[player+0x1fc]=4u<<24;shot.words[cam+0x154]=1u<<16;
        shot.words[cam+0x158]=31;shot.words[cam+0x170]=1u<<16;
        shot.words[game+0xa78]=1u<<16;lens.ObserveView(shot,subcam);
        shot.words[game+0xa78]=0;shot.words[cam+0x110]=std::bit_cast<U32>(65.f);
        lens.Step(shot,cam,entry,aim);assert(lens.active);
        const U32 next=cam+2*0x198;
        shot.words[next+0xa0]=game;shot.words[game+0xa78]=2u<<16;lens.ObserveView(shot,next);
        auto before=shot.words;lens.Step(shot,next,entry,aim);lens.Step(shot,cam,entry,aim);
        assert(lens.pending&&!lens.active&&shot.words==before);
        shot.words[game+0xa78]=0;shot.words[cam+0x110]=std::bit_cast<U32>(35.f);
        shot.words[cam+0x154]=2u<<16;shot.words[params+28]=0x70037;
        lens.Step(shot,cam,entry,aim);assert(shot.words[cam+0x110]==std::bit_cast<U32>(36.f));
    }
    assert(Instruction(PC,Word)==(0xef000000|SVC)&&Instruction(PC,0)==0);
    if(argc>1){
        Memory code;std::ifstream file(argv[1],std::ios::binary);assert(file);
        U32 word,address=0x100000;while(file.read(reinterpret_cast<char*>(&word),4)){code.words[address]=word;address+=4;}
        assert(CodeMatches(code));
        for(U32 setting:{6u,14u,31u,44u,45u,86u})assert(FixedView(code,setting));
        assert(!FixedView(code,GameplaySetting));
        assert(MM3D::CameraDistance::Matches(code,MM3D::CameraDistance::Restoration));
        assert(NormalFov(code,55)==45.f); // chest capture's returning gameplay camera
        code.words[player+0x11db0]=code.words[player+0x11db8]=0;
        assert(std::abs(NormalRadius(code,1,player,4,true).value()-136.64f)<.001f);
        assert(std::abs(NormalRadius(code,1,player,4).value()-156.16f)<.001f);
        assert(std::abs(NormalRadius(code,2,player,4).value()-146.4f)<.001f);
        // Exercise the real follow rows and both signed native parameter loads.
        // All fallback paths must replay the maximum store verbatim.
        for(U32 setting:{61u,2u}) {
            const bool normal1=setting==61;
            const auto site=normal1?Normal1Store:Normal3Store;
            assert(FollowStoreMatches(code,site));
            assert(Instruction(site,LimitWord)==(0xef000000|(normal1?Normal1SVC:Normal3SVC)));
            const auto row=NormalParams(code,setting).value();
            const auto original_low=NormalRadius(code,setting,player,4,true).value();
            const auto original_high=NormalRadius(code,setting,player,4).value();
            for(unsigned guard=0;guard<6;++guard) {
                code.words[0x72f5c0]=context;code.words[context+0x16c]=game;
                code.words[game+0xa78]=guard==2?1u<<16:0;
                code.words[game+0x13c]=0x400;code.words[game+0x20dc]=player;
                code.words[cam+0xa0]=game;code.words[cam+0xa4]=player;
                code.words[player]=0x20000;code.words[player+0x1fc]=4u<<24;
                code.words[player+0x11db0]=guard==4?0x800000:0;
                code.words[player+0x11db8]=0;
                code.words[cam+0x154]=(guard==5?1:setting)<<16;
                code.words[cam+0x158]=guard==1?20:0;
                code.words[cam+4]=std::bit_cast<U32>(original_low);code.words[cam+8]=0;
                std::array<U32,16> registers{};std::array<U32,64> fp{};
                registers[4]=cam;registers[0]=row+(normal1?12:0)+(guard==3?4:0);
                fp[0]=std::bit_cast<U32>(original_high);
                StoreFollowLimits(code,registers,fp,normal1);
                assert(std::abs(std::bit_cast<float>(code.words[cam+4])-(guard?original_low:136.64f))<.001f);
                assert(std::abs(std::bit_cast<float>(fp[0])-(guard?original_high:156.16f))<.001f);
                assert(code.words[cam+8]==fp[0]);
            }
        }
        // Verify aiming IDs against native NORMAL0/DUNGEON0/DUNGEON2 tables:
        // Pictograph, Bow and Hookshot all select the SUBJECT camera handler.
        for(U32 setting:{1u,17u,50u}) {
            auto modes=code.Read(0x667894+setting*12+8);assert(modes);
            for(U32 mode:{6u,12u,13u})assert(code.Read(*modes+mode*8)==0x90011u);
        }
        for(U32 pc:{PC,EntryPC,RadiusPC,LockPC}){code.words[pc]^=1;assert(!CodeMatches(code));code.words[pc]^=1;}
    }
}
