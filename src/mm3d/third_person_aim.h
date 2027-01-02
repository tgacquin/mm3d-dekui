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
#include "mm3d/guest_layout.h"
#include "mm3d/third_person_aim_hooks.h"

namespace MM3D::ThirdPersonAim {

inline std::atomic<bool> enabled{false};
inline std::atomic<bool> disable_lock_on{true};

constexpr int PitchLimit = 14400;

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

enum class AimUse { Controls, Reticle, Target, FinInput };

constexpr U32 TargetButton = 0x200; // Logical L after shoulder remapping.

constexpr U32 RaiseFins = 0x23dcfc, HoldFins = 0x240c24, ThrowFins = 0x241020;
constexpr U32 FinsInFlight = 0x231410, CatchFins = 0x23dc24;

template <class Memory>
AimState EligibleAction(Memory& memory, U32 game, U32 player, AimUse use = AimUse::Controls) {
    constexpr U32 KoumeCruiseActive = 0x200000;
    const U32 camera = game + PlayField::MainCamera;
    if (!game || !player ||
        (memory.Read(game + PlayField::StateWord).value_or(0) & 0xffff) != GameplayState ||
        memory.Read(game + PlayField::Player) != player ||
        (memory.Read(game + PlayField::CameraIndices).value_or(~0u) >> 16) ||
        memory.Read(camera + CamField::Game) != game ||
        memory.Read(camera + CamField::Player) != player)
        return AimState::None;

    const U32 player_flags = memory.Read(player + LinkField::Flags1).value_or(0);
    const U32 item_word = memory.Read(player + LinkField::ItemActionWord).value_or(0);
    const U32 item_slot = (item_word >> LinkField::SlotShift) & 255,
              item_action = item_word >> LinkField::ActionShift;
    const bool mounted = (player_flags & PlayerStateFlags1::Riding) != 0;
    if ((memory.Read(player).value_or(0) & ActorIdAndCategory) != PlayerActor ||
        (mounted && use == AimUse::Controls))
        return AimState::None;
    const U32 form = memory.Read(player + LinkField::ItemAndForm).value_or(0) >> LinkField::FormShift;
    const auto scene = memory.Read(game + PlayField::SceneWord);
    if (!scene)
        return AimState::None;
    switch (*scene & 0xffff) {
    case SceneId::HoneyAndDarling:
        // En_Fu sets this bit after the platform rises (0x425f24) and clears
        // it on both result paths. Only the third day is Target Shooting.
        if (mounted || memory.Read(GuestAddress::Day) != 3u ||
            !(memory.Read(GuestAddress::WeekEventFlags + 8).value_or(0) & 1))
            return AimState::None;
        if (form == LinkForm::Human && item_slot <= 4 && item_action == ItemAction::Bow)
            return AimState::Bow; // The shop can assign the bow to B.
        if (form == LinkForm::Deku && item_slot == 0 && item_action == ItemAction::Bubble)
            return AimState::Bubble;
        return AimState::None;
    case SceneId::TownShootingGallery:
    case SceneId::SwampShootingGallery:
        return AimState::None;
    case 0:
    case 0x45:
        if (memory.Read(GuestAddress::EventFlags).value_or(~0u) & KoumeCruiseActive)
            return AimState::None;
        break;
    }

    // Outside the shop, only Epona's bow can use B here.
    if (form == LinkForm::Human && item_slot <= 4 && (mounted || item_slot != 0) &&
        item_action >= ItemAction::Bow && item_action <= ItemAction::LightArrow)
        return AimState::Bow;
    if (mounted)
        return AimState::None;
    if (form == LinkForm::Human && item_slot >= 1 && item_slot <= 4 &&
        item_action == ItemAction::Hookshot)
        return AimState::Hookshot;
    if (item_slot == 0 && form == LinkForm::Deku && item_action == ItemAction::Bubble)
        return AimState::Bubble;
    if (item_slot == 0 && form == LinkForm::Zora && item_action == ItemAction::Fins) {
        // The camera can still report parallel aim on the frame L goes up.
        // Only the input hook needs to see that frame to lower readied fins.
        if (use != AimUse::FinInput &&
            !(memory.Read(GuestAddress::HeldButtons).value_or(0) & TargetButton))
            return AimState::None;

        // Fins have no held projectile. Check the upper-body action so ordinary
        // Zora attacks and the returning fins never take over the camera.
        switch (memory.Read(player + LinkField::UpperBodyAction).value_or(0)) {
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
    if (!game || !player ||
        (memory.Read(game + PlayField::MainCamera + CamField::ModeWord).value_or(0) & 0xffff) !=
            CamMode::ParallelAim ||
        memory.Read(player + LinkField::FocusActor) != 0u)
        return AimState::None;
    const U32 flags = memory.Read(player + LinkField::Flags1).value_or(0);
    if (!(flags & PlayerStateFlags1::Parallel) &&
        !(use == AimUse::Reticle && (flags & PlayerStateFlags1::Riding)))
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
    const U32 sp = regs[13], player = regs[4];
    if (!enabled || !sp || !player || memory.Read(sp + 84) != MountedAimReturn ||
        (memory.Read(player + LinkField::Flags1).value_or(0) &
         (PlayerStateFlags1::Riding | PlayerStateFlags1::FirstPerson)) != PlayerStateFlags1::Riding)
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
    const U32 flags = memory.Read(player + LinkField::Flags1).value_or(0);
    if (!(flags & PlayerStateFlags1::Targeting) || !(flags & PlayerStateFlags1::RangedStance) ||
        (flags & PlayerStateFlags1::Talking) ||
        !(memory.Read(player + LinkField::DrawTimerWord).value_or(0) & 0xffff) ||
        memory.Read(player + 0x11dbc) != 0u)
        return;
    const bool mounted = (flags & PlayerStateFlags1::Riding) != 0;
    // The mounted bow handler at 0x226130 requires the bow stance (0x2366a8).
    if (mounted && !(flags & 8))
        return;
    const auto aim = EligibleAction(memory, game, player, AimUse::Target);
    if (aim == AimState::None || aim == AimState::ReturningFins || aim == AimState::ThrowingFins)
        return;

    const U32 target = memory.Read(player + LinkField::FocusActor).value_or(0);
    if (target < 0x08000000 || target >= 0x3fe00000 || (target & 3) || target == player)
        return;
    // Use the same focus point that native aiming reads at 0x23a6f0.
    const auto delta = [&](U32 offset) {
        const auto coordinate = [&](U32 actor) {
            return std::bit_cast<float>(memory.Read(actor + offset).value_or(0x7fc00000u));
        };
        return coordinate(target) - coordinate(player);
    };
    const float x = delta(LinkField::FocusPosition);
    const float y = delta(LinkField::FocusPosition + 4);
    const float z = delta(LinkField::FocusPosition + 8);
    const float distance = std::hypot(x, z);
    const auto body = memory.Read(player + LinkField::BodyRotation);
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
        memory.Write(player + LinkField::FocusRotation, rotation);
    } else {
        const auto travel = memory.Read(player + LinkField::TravelRotation);
        if (!travel)
            return;
        const U32 rotation = (yaw << 16) | std::uint16_t(pitch);
        motion = {};
        motion.initial = {game, player, rotation, aim, now_us};
        memory.Write(player + LinkField::BodyRotation, (*body & 0xffff) | (yaw << 16));
        memory.Write(player + LinkField::FocusRotation, rotation);
        memory.Write(player + LinkField::TravelRotation, (*travel & 0xffff) | (yaw << 16));
    }
    memory.Write(player + LinkField::FocusActor, 0);
    memory.Write(player + LinkField::Flags1,
                 (flags & ~PlayerStateFlags1::Friendly) | PlayerStateFlags1::Parallel);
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
        const auto focus = memory.Read(player + LinkField::FocusRotation),
                   body = memory.Read(player + LinkField::BodyRotation);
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
            memory.Write(player + LinkField::FocusRotation,
                         MountedRotation(heading, yaw, pitch, regs[5], regs[9], regs[8]));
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
        regs[15] = (regs[14] == AfterAimPose && enabled.load() && Active(memory, regs[1], regs[0]))
                       ? regs[14]
                       : NativeLookAhead;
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
    constexpr U32 saved_return = 44, first_argument = 48, second_argument = 52;
    const U32 player = regs[4], game = regs[10], stack_pointer = regs[13];
    if (regs[9] != player + LinkField::ActionBlock)
        return;
    const AimState aim = Current(memory, game, player);
    const auto& initial = previous.initial;
    const bool entering = initial.Matches(game, player, now_us);
    if (entering && aim == AimState::None && memory.Read(player + LinkField::FocusActor) == 0u &&
        (memory.Read(player + LinkField::Flags1).value_or(0) & PlayerStateFlags1::Parallel))
        motion.initial = initial;
    if (aim == AimState::None)
        return;
    const U32 caller = memory.Read(stack_pointer + saved_return).value_or(0);
    const bool reversed_arguments = caller == 0x23648c || caller == 0x23e874;
    if (!reversed_arguments && caller != start_moving && caller != 0x23c208 && caller != 0x230978 &&
        caller != forward_walk)
        return;
    if (regs[6] != stack_pointer + (reversed_arguments ? first_argument : second_argument) ||
        regs[7] != stack_pointer + (reversed_arguments ? second_argument : first_argument))
        return;

    const auto facing_flags = memory.Read(player + LinkField::Flags2);
    if (!facing_flags)
        return;
    const auto speed_bits = memory.Read(regs[6]), heading_word = memory.Read(regs[7]);
    const auto body_rotation = memory.Read(player + LinkField::BodyRotation),
               focus_rotation = memory.Read(player + LinkField::FocusRotation),
               travel_rotation = memory.Read(player + LinkField::TravelRotation);
    const auto stick_x_bits = memory.Read(game + PlayField::StickX),
               stick_y_bits = memory.Read(game + PlayField::StickY),
               inversion_flags = memory.Read(GuestAddress::AimInversion);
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
    const U32 held = memory.Read(player + LinkField::HeldActor).value_or(0);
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
        memory.Write(player + LinkField::Flags2,
                     *facing_flags & ~PlayerStateFlags2::FaceTravelDirection);
    memory.Write(player + LinkField::BodyRotation, (*body_rotation & 0xffff) | (yaw << 16));
    memory.Write(player + LinkField::FocusRotation, std::uint16_t(pitch) | (yaw << 16));
    memory.Write(player + LinkField::TravelRotation, travel_yaw | (yaw << 16));
    memory.Write(regs[7], (*heading_word & 0xffff0000) | desired_heading);
    // Let the native pose call return its usual zero for strafe/idle.
    // This keeps the locked-on gait without braking mid-circle.
    regs[15] = ResumeMovement;
}
} // namespace MM3D::ThirdPersonAim
