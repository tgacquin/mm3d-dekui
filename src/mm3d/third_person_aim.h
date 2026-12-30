// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include "mm3d/camera_response.h"
#include "mm3d/first_person_aim.h"
#include "mm3d/guest_addresses.h"

namespace MM3D::ThirdPersonAim {

using U32 = std::uint32_t;
inline std::atomic<bool> enabled{false};
inline std::atomic<bool> disable_lock_on{false};

constexpr U32 MovePC = 0x23c4c8, TargetPC = 0x204d84, RecenterPC = 0x22b3cc;
constexpr U32 MoveSVC = 0xfffb78, TargetSVC = 0xfffb79, RecenterSVC = 0xfffb7a;
constexpr U32 MountedAimReturn = 0x226154;
constexpr U32 MountedGyroPC = 0x21c7f8, MountedGyroSVC = 0xfffb7d, FinishAim = 0x21ca94;
constexpr U32 LockedBranch = 0x204e2c, ParallelBranch = 0x204d98;
constexpr int PitchLimit = 14400;

constexpr U32 ServiceFor(U32 pc) {
    switch (pc) {
    case MountedGyroPC:
        return MountedGyroSVC;
    case MovePC:
        return MoveSVC;
    case TargetPC:
        return TargetSVC;
    case RecenterPC:
        return RecenterSVC;
    default:
        return 0;
    }
}

// Validate the saved registers used by MountedAimInput and the jump past
// the game's absolute gyro calculation to the shared pose update.
template <class Read>
bool MountedGyroMatches(Read read) {
    return read(0x226150) == 0xebffd915u && read(MountedAimReturn) == 0xe1d41cb2u &&
           read(0x21c5ac) == 0xe92d4fffu && read(0x21c5b4) == 0xed2d8b04u &&
           read(0x21c5b8) == 0xe24dd014u && read(0x21c680) == 0x0a00005cu &&
           read(MountedGyroPC) == 0xe59609bcu && read(0x21c7fc) == 0xe3100001u &&
           read(FinishAim) == 0xe2840801u && read(FinishAim + 4) == 0xe2800c1du;
}

// Both a new lock and an existing lock pass this branch before the game
// chooses a camera. Verify it independently so other builds keep manual aim.
template <class Read>
bool TargetMatches(Read read) {
    return read(0x204c90) == 0xe5840dfcu && read(0x204d78) == 0xe5950db8u &&
           read(TargetPC) == 0xea000028u && read(LockedBranch) == 0xe5950db0u &&
           read(LockedBranch + 4) == 0xe3c00803u && read(ParallelBranch) == 0xe5950db0u &&
           read(ParallelBranch + 4) == 0xe3100802u && read(0x204dc8) == 0xe5940dfcu;
}

// Only intercept the no-target branch of the parallel movement helper. Verify
// the sites together, including the saved LR layout and the native pose call.
template <class Read>
bool Matches(Read read) {
    return read(0x23a794) == 0xe3811020u && read(0x23a798) == 0xe5801db4u &&
           read(0x23a90c) == 0xebffc239u && read(0x22b3c8) == 0xe8bd41f0u &&
           read(RecenterPC) == 0xea002cd2u && read(0x207138) == 0xe1d713f4u &&
           read(0x20713c) == 0xe3a02e7du && read(0x23c420) == 0xe92d47f0u &&
           read(0x23c438) == 0xe24dd008u && read(0x23c480) == 0x0a000010u &&
           read(MovePC) == 0xe6ff0075u && read(0x23c4cc) == 0xebffb3f5u &&
           read(0x23c57c) == 0xe3a01001u && read(0x23c580) == 0xe1a00004u &&
           read(0x23c584) == 0xebfffafau && read(0x23c588) == 0xe320f000u &&
           read(0x23c590) == 0xea000014u && read(0x23c5e8) == 0xe3a00000u &&
           read(0x23c5ec) == 0xe28dd008u && read(0x23c5f4) == 0xe8bd87f0u;
}

enum class AimState {
    None,
    Bow,
    Hookshot,
    Bubble,
    RaisingFins,
    HoldingFins,
    ThrowingFins,
    ReturningFins
};
// Values in the high byte of the player's form word.
constexpr U32 ZoraForm = 2, DekuForm = 3, HumanForm = 4;
constexpr U32 Riding = 0x800000;
enum class AimUse { Controls, Reticle, Target };
constexpr U32 HeldActor = 0x8e4;
constexpr U32 RaiseFins = 0x23dcfc, HoldFins = 0x240c24, ThrowFins = 0x241020;
constexpr U32 FinsInFlight = 0x231410, CatchFins = 0x23dc24;

template <class Memory>
AimState EligibleAction(Memory& memory, U32 game, U32 player, AimUse use = AimUse::Controls) {
    constexpr U32 KoumeCruiseActive = 0x200000;
    const U32 camera = game + 0x408;
    if (!game || !player || (memory.Read(game + 0x13c).value_or(0) & 0xffff) != 0x402 ||
        memory.Read(game + 0x20dc) != player || (memory.Read(game + 0xa78).value_or(~0u) >> 16) ||
        memory.Read(camera + 0xa0) != game || memory.Read(camera + 0xa4) != player)
        return AimState::None;

    const U32 player_flags = memory.Read(player + 0x11db0).value_or(0);
    const U32 item_word = memory.Read(player + 0x1f8).value_or(0);
    const U32 item_slot = (item_word >> 16) & 255, item_action = item_word >> 24;
    const bool mounted = (player_flags & Riding) != 0;
    if ((memory.Read(player).value_or(0) & 0xffffff) != 0x020000 ||
        (mounted && use == AimUse::Controls))
        return AimState::None;
    const U32 form = memory.Read(player + 0x1fc).value_or(0) >> 24;
    const auto scene = memory.Read(game + 0x148);
    if (!scene)
        return AimState::None;
    switch (*scene & 0xffff) {
    case 0x11: // Honey & Darling
        // En_Fu sets this bit after the platform rises (0x425f24) and clears
        // it on both result paths. Only the third day is Target Shooting.
        if (mounted || memory.Read(GuestAddress::ActiveSave + 0x14) != 3u ||
            !(memory.Read(GuestAddress::WeekEventFlags + 8).value_or(0) & 1))
            return AimState::None;
        if (form == HumanForm && item_slot <= 4 && item_action == 9)
            return AimState::Bow; // The shop can assign the bow to B.
        if (form == DekuForm && item_slot == 0 && item_action == 0x12)
            return AimState::Bubble;
        return AimState::None;
    case 0x20: // Town Shooting Gallery
    case 0x24: // Swamp Shooting Gallery
        return AimState::None;
    case 0:
    case 0x45:
        if (memory.Read(GuestAddress::ActiveSave + 0x2c).value_or(~0u) & KoumeCruiseActive)
            return AimState::None;
        break;
    }

    // Outside the shop, only Epona's bow can use B here.
    if (form == HumanForm && item_slot <= 4 && (mounted || item_slot != 0) &&
        item_action >= 9 && item_action <= 12)
        return AimState::Bow;
    if (mounted)
        return AimState::None;
    if (form == HumanForm && item_slot >= 1 && item_slot <= 4 && item_action == 13)
        return AimState::Hookshot;
    if (item_slot == 0 && form == DekuForm && item_action == 0x12)
        return AimState::Bubble;
    if (item_slot == 0 && form == ZoraForm && item_action == 8) {
        // Fins have no held projectile. Check the upper-body action so ordinary
        // Zora attacks and the returning fins never take over the camera.
        switch (memory.Read(player + 0x11e20).value_or(0)) {
        case RaiseFins:
            return AimState::RaisingFins;
        case HoldFins:
            return AimState::HoldingFins;
        case ThrowFins:
            return AimState::ThrowingFins;
        case FinsInFlight:
        case CatchFins:
            return AimState::ReturningFins;
        }
    }
    return AimState::None;
}

// Parallel aim also sets 0x8000. Only the focus actor indicates lock-on.
// Fin input can begin before the camera switches to parallel mode.
template <class Memory>
AimState Current(Memory& memory, U32 game, U32 player, AimUse use = AimUse::Controls) {
    if (!game || !player || (memory.Read(game + 0x560).value_or(0) & 0xffff) != 4 ||
        memory.Read(player + 0xdfc) != 0u)
        return AimState::None;
    const U32 flags = memory.Read(player + 0x11db0).value_or(0);
    if (!(flags & 0x20000) && !(use == AimUse::Reticle && (flags & Riding)))
        return AimState::None;
    const auto action = EligibleAction(memory, game, player, use);
    return action == AimState::ReturningFins ? AimState::None : action;
}

template <class Memory>
bool Active(Memory& memory, U32 game, U32 player) {
    return Current(memory, game, player) != AimState::None;
}

// Keep the game's riding restrictions. Only the unlocked mounted bow calls
// the shared aim routine from 0x226150, so first-person input stays unchanged.
template <class Memory, class Registers>
bool MountedAimInput(Memory& memory, const Registers& regs) {
    // 0x21c5ac saves r0-r11 and LR, then d8-d9 and 20 bytes of locals.
    constexpr U32 first_person = 0x100000;
    const U32 sp = regs[13], player = regs[4];
    if (!enabled || !sp || !player || memory.Read(sp + 84) != MountedAimReturn ||
        (memory.Read(player + 0x11db0).value_or(0) & (Riding | first_person)) != Riding)
        return false;
    return Current(memory, memory.Read(sp + 36).value_or(0), player, AimUse::Reticle) == AimState::Bow;
}

// The native strafe step brakes when travel lags the requested heading by
// more than a quarter turn. Follow continuous stick arcs more closely while
// leaving abrupt reversals to the game. Angles wrap at one full turn.
constexpr U32 FollowStick(U32 current, U32 desired) {
    const int delta = std::int16_t(desired - current);
    if (delta < -0x4000 || delta > 0x4000)
        return current;
    return std::uint16_t(current + (3 * delta) / 4);
}

// The game's motion manager unwraps pitch and yaw before subtracting the
// first-person recenter reference. Use the same angles and native gains,
// taking differences so a stick turn never changes our gyro reference.
constexpr U32 GyroManager = 0x6b1df4;
struct GyroSample {
    float pitch{}, yaw{};
    std::int64_t time_us = -1;
};

template <class Memory>
GyroSample ReadGyro(Memory& memory, std::int64_t now_us) {
    if ((memory.Read(GuestAddress::MotionAndMapMode).value_or(1) & 0xff) !=
            0 || // Motion Controls off
        !memory.Read(GyroManager).value_or(0))
        return {};
    const auto pitch_bits = memory.Read(GyroManager + 0x1c),
               yaw_bits = memory.Read(GyroManager + 0x20);
    if (!pitch_bits || !yaw_bits)
        return {};
    const float pitch = std::bit_cast<float>(*pitch_bits), yaw = std::bit_cast<float>(*yaw_bits);
    if (!std::isfinite(pitch) || !std::isfinite(yaw))
        return {};
    return {pitch, yaw, now_us};
}

inline int GyroStep(float delta, float gain) {
    // A native recenter can wrap the accumulated angle by whole turns.
    if (!std::isfinite(delta) || !std::isfinite(gain) || gain <= 0 || gain > 10)
        return 0;
    constexpr float units_per_degree = 32767.f / 180.f;
    const float step = std::remainder(delta, 360.f) * gain * units_per_degree;
    return int(std::lround(std::clamp(step, -4096.f, 4096.f)));
}

struct Turn {
    int pitch{}, yaw{};
};

template <class Memory>
Turn GyroDelta(Memory& memory, const GyroSample& previous, const GyroSample& current) {
    if (previous.time_us < 0 || current.time_us < previous.time_us ||
        current.time_us - previous.time_us >= FirstPersonAim::SessionGapUs)
        return {};
    const auto gain = [&](U32 offset) {
        return std::bit_cast<float>(memory.Read(GyroManager + offset).value_or(0));
    };
    return {GyroStep(current.pitch - previous.pitch, gain(0x44)),
            GyroStep(current.yaw - previous.yaw, gain(0x40))};
}

// Leaving first person can zero pitch at 0x1fec1c. Keep just the initial
// angles until the first manual movement step. Never retain an actor pointer.
struct InitialAim {
    U32 game{}, player{}, rotation{};
    AimState aim{};
    std::int64_t time_us{};

    bool Matches(U32 current_game, U32 current_player, std::int64_t now_us) const {
        constexpr std::int64_t transition_us = 150'000;
        return player && player == current_player && game == current_game && disable_lock_on &&
               now_us >= time_us && now_us - time_us < transition_us;
    }
};

struct Motion {
    InitialAim initial{};
    U32 player{}, held{};
    AimState aim{};
    GyroSample gyro{};
    int yaw{}, pitch{};
    static int Step(int target, int current) {
        // Use the same response and signed rounding as the third-person camera.
        std::array<U32, 3> args{U32(target), U32(current), 0};
        std::array<U32, 1> floats{std::bit_cast<U32>(.5f)};
        CameraResponse::Prepare(args, floats);
        const int goal = std::int16_t(args[0]), delta = goal - current;
        if (U32(std::abs(delta)) < args[2])
            return goal;
        return current + int(.5f + delta * std::bit_cast<float>(floats[0]));
    }
};

// On horseback the rider turns relative to Epona. Wrap before clamping so
// a target across the signed-angle boundary stays on the correct side.
constexpr U32 MountedRotation(U32 heading, int yaw_offset, int pitch, int yaw_limit,
                              int pitch_up, int pitch_down) {
    const auto yaw = heading + std::clamp(yaw_offset, -yaw_limit, yaw_limit);
    return (yaw << 16) | std::uint16_t(std::clamp(pitch, -pitch_up, pitch_down));
}

template <class Memory, class Registers>
void HandoffTarget(Memory& memory, Registers& regs, Motion& motion, std::int64_t now_us) {
    regs[15] = LockedBranch; // displaced B
    if (!enabled || !disable_lock_on)
        return;
    const U32 player = regs[4], game = regs[6];
    if (regs[5] != player + 0x11000 || !player || !game)
        return;

    // Use the game's ranged stance checks (0x206e38..0x206e68). Equipping
    // an item alone must not take over melee, dialogue or scripted targeting.
    constexpr U32 targeting = 0x8000, friendly = 0x10000, parallel = 0x20000;
    constexpr U32 ranged = 0x8 | 0x1000000, talking = 0x2000000;
    const U32 flags = memory.Read(player + 0x11db0).value_or(0);
    if (!(flags & targeting) || !(flags & ranged) || (flags & talking) ||
        !(memory.Read(player + 0x11e2c).value_or(0) & 0xffff) ||
        memory.Read(player + 0x11dbc) != 0u)
        return;
    const bool mounted = (flags & Riding) != 0;
    // The mounted bow handler at 0x226130 requires the bow stance (0x2366a8).
    if (mounted && !(flags & 8))
        return;
    const auto aim = EligibleAction(memory, game, player, AimUse::Target);
    if (aim == AimState::None || aim == AimState::ReturningFins || aim == AimState::ThrowingFins)
        return;

    const U32 target = memory.Read(player + 0xdfc).value_or(0);
    if (target < 0x08000000 || target >= 0x3fe00000 || (target & 3) || target == player)
        return;
    // Use the same focus point that native aiming reads at 0x23a6f0.
    const auto delta = [&](U32 offset) {
        const auto coordinate = [&](U32 actor) {
            return std::bit_cast<float>(memory.Read(actor + offset).value_or(0x7fc00000u));
        };
        return coordinate(target) - coordinate(player);
    };
    const float x = delta(0x3c), y = delta(0x40), z = delta(0x44);
    const float distance = std::hypot(x, z);
    const auto body = memory.Read(player + 0xc0);
    if (!body || !std::isfinite(distance) || !std::isfinite(y) ||
        (distance < .001f && std::abs(y) < .001f))
        return;

    constexpr float units = 65536.f / 6.28318530718f;
    const U32 yaw = distance < .001f ? *body >> 16
                                    : std::uint16_t(std::lround(std::atan2(x, z) * units));
    const int pitch = std::clamp(int(std::lround(-std::atan2(y, distance) * units)),
                                 -PitchLimit, PitchLimit);
    if (mounted) {
        // Native limits from 0x21c5e4..0x21c63c. Only move the sight. The
        // horse owns body and travel yaw, and never runs the strafe helper.
        const U32 heading = *body >> 16;
        const auto rotation = MountedRotation(heading, std::int16_t(yaw - heading), pitch,
                                              0x5550, 6500, 3500);
        motion = {};
        memory.Write(player + 0x48, rotation);
    } else {
        const auto travel = memory.Read(player + 0x11e34);
        if (!travel)
            return;
        const U32 rotation = (yaw << 16) | std::uint16_t(pitch);
        motion = {};
        motion.initial = {game, player, rotation, aim, now_us};
        memory.Write(player + 0xc0, (*body & 0xffff) | (yaw << 16));
        memory.Write(player + 0x48, rotation);
        memory.Write(player + 0x11e34, (*travel & 0xffff) | (yaw << 16));
    }
    memory.Write(player + 0xdfc, 0);
    memory.Write(player + 0x11db0, (flags & ~friendly) | parallel);
    regs[15] = ParallelBranch; // Native no-target path clears the switch-target latch.
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs, U32 svc, Motion& motion, std::int64_t now_us = 0,
            FirstPersonAim::MouseTurn* mouse = nullptr) {
    if (svc == MountedGyroSVC) {
        // The game reaches this load only with motion controls enabled. Its
        // first-person reference isn't always initialized on horseback, and
        // a stick turn resets it. Add sensor deltas to the post-stick pose.
        regs[0] = memory.Read(regs[6] + 0x9bc).value_or(0); // displaced LDR
        const U32 player = regs[4];
        if (!MountedAimInput(memory, regs) || regs[6] != player + 0x12000)
            return;
        const auto focus = memory.Read(player + 0x48), body = memory.Read(player + 0xc0);
        if (!focus || !body || regs[5] > 32767 || regs[8] > 32767 || regs[9] > 32767)
            return;
        const auto previous = motion.player == player && motion.aim == AimState::None
                                  ? motion.gyro : GyroSample{};
        motion = {};
        motion.player = player;
        motion.gyro = ReadGyro(memory, now_us);
        const auto delta = GyroDelta(memory, previous, motion.gyro);
        if (delta.pitch || delta.yaw) {
            // r8/r9 are the asymmetric pitch limits. r5 limits yaw relative to Epona.
            const U32 heading = *body >> 16;
            const int yaw = std::int16_t((*focus >> 16) - heading) + delta.yaw;
            const int pitch = std::int16_t(*focus) + delta.pitch;
            memory.Write(player + 0x48, MountedRotation(heading, yaw, pitch, regs[5], regs[9], regs[8]));
        }
        regs[15] = FinishAim;
        return;
    }
    if (svc == TargetSVC) {
        HandoffTarget(memory, regs, motion, now_us);
        return;
    }
    if (svc == RecenterSVC) {
        // Forward walk calls the normal look-ahead routine *after* aiming.
        // Keep the aim pitch that the native pose call just applied. Other
        // callers and other actions still tail-call the original routine.
        regs[15] = (regs[14] == 0x23a910 && enabled.load() && Active(memory, regs[1], regs[0]))
                       ? regs[14]
                       : 0x23671c;
        return;
    }
    regs[0] = regs[5] & 0xffff; // displaced UXTH, for every vanilla path
    const Motion previous = motion;
    motion = {};
    if (!enabled.load())
        return;

    // The caller's return address identifies where speed and heading live
    // on the guest stack. Two callers put the arguments in reverse order.
    constexpr U32 start_moving = 0x2038b4;
    constexpr U32 forward_walk = 0x23a89c;
    const U32 player = regs[4], game = regs[10], stack_pointer = regs[13];
    if (regs[9] != player + 0x11e00)
        return;
    const AimState aim = Current(memory, game, player);
    const auto& initial = previous.initial;
    const bool entering = initial.Matches(game, player, now_us);
    if (entering && aim == AimState::None && memory.Read(player + 0xdfc) == 0u &&
        (memory.Read(player + 0x11db0).value_or(0) & 0x20000))
        motion.initial = initial;
    if (aim == AimState::None)
        return;
    const U32 caller = memory.Read(stack_pointer + 44).value_or(0);
    const bool reversed_arguments = caller == 0x23648c || caller == 0x23e874;
    if (!reversed_arguments && caller != start_moving && caller != 0x23c208 && caller != 0x230978 &&
        caller != forward_walk)
        return;
    if (regs[6] != stack_pointer + (reversed_arguments ? 48 : 52) ||
        regs[7] != stack_pointer + (reversed_arguments ? 52 : 48))
        return;

    const auto facing_flags = memory.Read(player + 0x11db4);
    if (!facing_flags)
        return;
    const auto speed_bits = memory.Read(regs[6]), heading_word = memory.Read(regs[7]);
    const auto body_rotation = memory.Read(player + 0xc0),
               focus_rotation = memory.Read(player + 0x48),
               travel_rotation = memory.Read(player + 0x11e34);
    const auto stick_x_bits = memory.Read(game + 0x80), stick_y_bits = memory.Read(game + 0x84),
               inversion_flags = memory.Read(0x7786fc);
    if (!speed_bits || !heading_word || !body_rotation || !focus_rotation || !travel_rotation ||
        !stick_x_bits || !stick_y_bits || !inversion_flags)
        return;
    const float stick_x = std::bit_cast<float>(*stick_x_bits),
                stick_y = std::bit_cast<float>(*stick_y_bits);
    const float move_speed = std::bit_cast<float>(*speed_bits);

    if (!std::isfinite(stick_x) || !std::isfinite(stick_y) || !std::isfinite(move_speed) ||
        move_speed < 0)
        return;

    // Free-camera mode 61 truncates the filtered C-stick and multiplies
    // by 12 for yaw and 6 for pitch before the signed velocity smoother.
    const auto axis = [](float input) { return int(std::clamp(input, -60.f, 60.f)); };
    const U32 held = memory.Read(player + HeldActor).value_or(0);
    const bool continue_motion = previous.player == player && previous.held == held &&
                                 (previous.aim == aim || (previous.aim == AimState::RaisingFins &&
                                                          aim == AimState::HoldingFins));
    motion.player = player;
    motion.held = held;
    motion.aim = aim;
    // The fins spawn several ticks after release. Keep the last aimed pose
    // through that windup, even if the stick is still tilted.
    Turn gyro;
    std::array<int, 2> pointer{};
    if (aim != AimState::ThrowingFins) {
        motion.yaw = Motion::Step(axis(stick_x) * ((*inversion_flags & 2) ? 12 : -12),
                                  continue_motion ? previous.yaw : 0);
        motion.pitch = Motion::Step(axis(stick_y) * ((*inversion_flags & 1) ? 6 : -6),
                                    continue_motion ? previous.pitch : 0);
        motion.gyro = ReadGyro(memory, now_us);
        if (continue_motion)
            gyro = GyroDelta(memory, previous.gyro, motion.gyro);
        if (mouse)
            pointer = mouse->Sample(player, now_us, true);
    }

    // Pitch is signed and clamped. Yaw wraps after one 16-bit turn.
    const bool use_initial = entering && (aim == initial.aim ||
                                         (initial.aim == AimState::RaisingFins &&
                                          aim == AimState::HoldingFins));
    const U32 start_pitch = use_initial ? initial.rotation : *focus_rotation;
    const U32 start_yaw = (use_initial ? initial.rotation : *body_rotation) >> 16;
    const int yaw_delta = motion.yaw + gyro.yaw + pointer[1];
    const int pitch = std::clamp(int(std::int16_t(start_pitch)) + motion.pitch + gyro.pitch + pointer[0],
                                 -PitchLimit, PitchLimit);
    if (std::abs(pitch) == PitchLimit)
        motion.pitch = 0;
    const U32 yaw = std::uint16_t(start_yaw + yaw_delta);
    const bool idle = move_speed == 0;
    const U32 desired_heading = idle ? yaw : std::uint16_t(*heading_word + yaw_delta);
    U32 travel_yaw = std::uint16_t(*travel_rotation + yaw_delta);
    if (!idle) {
        // Start in the requested direction even when stepping straight back.
        travel_yaw =
            caller == start_moving ? desired_heading : FollowStick(travel_yaw, desired_heading);
    }

    // Forward walk sets this per-frame bit at 0x23a794. Otherwise the
    // late facing update at 0x207138 steers the body toward travel by up
    // to 2000 angle units even when the right stick is centered.
    if (caller == forward_walk)
        memory.Write(player + 0x11db4, *facing_flags & ~0x20u);
    memory.Write(player + 0xc0, (*body_rotation & 0xffff) | (yaw << 16));
    memory.Write(player + 0x48, std::uint16_t(pitch) | (yaw << 16));
    memory.Write(player + 0x11e34, travel_yaw | (yaw << 16));
    memory.Write(regs[7], (*heading_word & 0xffff0000) | desired_heading);
    // Let the native pose call return its usual zero for strafe/idle.
    // This keeps the locked-on gait without braking mid-circle.
    regs[15] = 0x23c57c;
}
} // namespace MM3D::ThirdPersonAim
