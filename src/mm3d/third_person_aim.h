// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include "mm3d/camera_response.h"
#include "mm3d/guest_addresses.h"

namespace MM3D::ThirdPersonAim {

using U32 = std::uint32_t;
inline std::atomic<bool> enabled{false};

constexpr U32 MovePC = 0x23c4c8, RecenterPC = 0x22b3cc;
constexpr U32 MoveSVC = 0xfffb78, RecenterSVC = 0xfffb7a;

constexpr U32 ServiceFor(U32 pc) {
    switch (pc) {
    case MovePC:
        return MoveSVC;
    case RecenterPC:
        return RecenterSVC;
    default:
        return 0;
    }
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
constexpr U32 HeldActor = 0x8e4;
constexpr U32 RaiseFins = 0x23dcfc, HoldFins = 0x240c24, ThrowFins = 0x241020;
constexpr U32 FinsInFlight = 0x231410, CatchFins = 0x23dc24;

template <class Memory>
AimState EligibleAction(Memory& memory, U32 game, U32 player) {
    constexpr U32 KoumeCruiseActive = 0x200000;
    const U32 camera = game + 0x408;
    if (!game || !player || (memory.Read(game + 0x13c).value_or(0) & 0xffff) != 0x402 ||
        memory.Read(game + 0x20dc) != player || (memory.Read(game + 0xa78).value_or(~0u) >> 16) ||
        memory.Read(camera + 0xa0) != game || memory.Read(camera + 0xa4) != player)
        return AimState::None;

    const U32 player_flags = memory.Read(player + 0x11db0).value_or(0);
    const U32 item_word = memory.Read(player + 0x1f8).value_or(0);
    const U32 item_slot = (item_word >> 16) & 255, item_action = item_word >> 24;
    if ((memory.Read(player).value_or(0) & 0xffffff) != 0x020000 || (player_flags & 0x800000))
        return AimState::None;
    const U32 form = memory.Read(player + 0x1fc).value_or(0) >> 24;
    const auto scene = memory.Read(game + 0x148);
    if (!scene)
        return AimState::None;
    switch (*scene & 0xffff) {
    case 0x11: // Honey & Darling
    case 0x20: // Town Shooting Gallery
    case 0x24: // Swamp Shooting Gallery
        return AimState::None;
    case 0:
    case 0x45:
        if (memory.Read(GuestAddress::ActiveSave + 0x2c).value_or(~0u) & KoumeCruiseActive)
            return AimState::None;
        break;
    }

    // Human items use the four item slots. Scripted B-button archery stays native.
    if (form == HumanForm && item_slot >= 1 && item_slot <= 4) {
        if (item_action >= 9 && item_action <= 12)
            return AimState::Bow;
        if (item_action == 13)
            return AimState::Hookshot;
    }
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
AimState Current(Memory& memory, U32 game, U32 player) {
    if (!game || !player || (memory.Read(game + 0x560).value_or(0) & 0xffff) != 4 ||
        memory.Read(player + 0xdfc) != 0u || !(memory.Read(player + 0x11db0).value_or(0) & 0x20000))
        return AimState::None;
    const auto action = EligibleAction(memory, game, player);
    return action == AimState::ReturningFins ? AimState::None : action;
}

template <class Memory>
bool Active(Memory& memory, U32 game, U32 player) {
    return Current(memory, game, player) != AimState::None;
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

struct Motion {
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

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs, U32 svc, Motion& motion, std::int64_t now_us = 0) {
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
    int gyro_yaw = 0, gyro_pitch = 0;
    if (aim != AimState::ThrowingFins) {
        motion.yaw = Motion::Step(axis(stick_x) * ((*inversion_flags & 2) ? 12 : -12),
                                  continue_motion ? previous.yaw : 0);
        motion.pitch = Motion::Step(axis(stick_y) * ((*inversion_flags & 1) ? 6 : -6),
                                    continue_motion ? previous.pitch : 0);
        motion.gyro = ReadGyro(memory, now_us);
        if (continue_motion && previous.gyro.time_us >= 0 &&
            motion.gyro.time_us >= previous.gyro.time_us &&
            now_us - previous.gyro.time_us < 65000) {
            const auto gain = [&](U32 offset) {
                return std::bit_cast<float>(memory.Read(GyroManager + offset).value_or(0));
            };
            gyro_yaw = GyroStep(motion.gyro.yaw - previous.gyro.yaw, gain(0x40));
            gyro_pitch = GyroStep(motion.gyro.pitch - previous.gyro.pitch, gain(0x44));
        }
    }

    // Pitch is signed and clamped. Yaw wraps after one 16-bit turn.
    constexpr int pitch_limit = 14400;
    const int yaw_delta = motion.yaw + gyro_yaw;
    const int pitch = std::clamp(int(std::int16_t(*focus_rotation)) + motion.pitch + gyro_pitch,
                                 -pitch_limit, pitch_limit);
    if (std::abs(pitch) == pitch_limit)
        motion.pitch = 0;
    const U32 yaw = std::uint16_t((*body_rotation >> 16) + yaw_delta);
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
