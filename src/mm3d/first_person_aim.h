// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>

namespace MM3D::FirstPersonAim {

using U32 = std::uint32_t;
inline std::atomic<float> sensitivity{1.f};
constexpr float StockSmoothing = 50.f;
inline std::atomic<float> acceleration{StockSmoothing}, deceleration{StockSmoothing},
    mouse_sensitivity{1.f};
inline std::atomic<bool> mouse_enabled{false};
inline std::atomic<std::int64_t> last_aim_us{-1};
constexpr std::int64_t SessionGapUs = 65'000;

// The desktop event loop produces relative counts. Take both axes together once per aim update.
struct MouseInput {
    std::mutex mutex;
    std::array<double, 2> counts{};
    bool captured{};

    void Capture(bool on) {
        std::scoped_lock lock(mutex);
        captured = on;
        counts = {};
    }

    void Move(double x, double y) {
        std::scoped_lock lock(mutex);
        if (captured) {
            counts[0] += y;
            counts[1] -= x;
        }
    }

    std::array<double, 2> Take() {
        std::scoped_lock lock(mutex);
        return std::exchange(counts, {});
    }
};

inline MouseInput mouse;
constexpr U32 FirstSVC = 0xfffa40;

// Below stock, shorten the three-sample Circle Pad average as the axis moves
// toward or away from neutral. A held position always has the original gain.
inline std::int16_t CirclePadSample(std::int16_t latest, std::int16_t average,
                                    float acceleration_setting, float deceleration_setting) {
    const bool accelerating = latest * average < 0 || std::abs(latest) > std::abs(average);
    const float weight = std::min(
        (accelerating ? acceleration_setting : deceleration_setting) / StockSmoothing, 1.f);
    return static_cast<std::int16_t>(std::lround(std::lerp(float(latest), float(average), weight)));
}

enum AxisStep : unsigned {
    PitchGain,
    YawGain,
    ZoomPitch,
    ZoomYaw,
    StickPitch,
    StickYaw,
    IdleBranch,
    LookInputY,
    LookInputX,
    ZoomInputY,
    ZoomInputX,
    LookStickIdle,
    ZoomStickIdle
};

struct Site {
    U32 retail, restoration, word, before, after;
};

constexpr std::array Sites{
    // VLDR s1: the two signed stick gains in Restoration's aiming-speed patch.
    Site{0x21c4e0, 0x21c6f0, 0xeddf0ac7, 0xeddf9ac7, 0xe35b0000},
    Site{0x21c598, 0x21c7a8, 0xeddf0a9c, 0xee390ac0, 0xe3570000},
    // Zoom-dependent aiming has already limited each stick step. Scale it at
    // the addition to the current angle, before the native end stops.
    Site{0x221b18, 0x221d28, 0xee710a20, 0xdef80ae0, 0xeefd0ae0},
    Site{0x221bd0, 0x221de0, 0xee300a20, 0xeef80ae0, 0xeebd0ac0},
    // MUL r0, r0, r1 produces the signed angular step before the view's limits.
    Site{0x21c504, 0x21c714, 0xe0000190, 0xee100a10, 0xe2691000},
    Site{0x21c5b8, 0x21c7c8, 0xe0000190, 0xee100a10, 0xe2651000},
    // After testing Circle Pad magnitude, a BNE skips the gyro reference update.
    Site{0x21c62c, 0x21c83c, 0x1a000003, 0xe320f000, 0xe3a02000},
    // The ordinary and zoom handlers each load the two filtered Circle Pad axes into s0.
    Site{0x21c494, 0x21c6a4, 0xed900a11, 0xe59609cc, 0xeebd0ac0},
    Site{0x21c4a0, 0x21c6b0, 0xed900a10, 0xee101a10, 0xe5da0524},
    Site{0x221a80, 0x221c90, 0xed910a11, 0xed9f1abc, 0xe5d23524},
    Site{0x221a98, 0x221ca8, 0xed910a10, 0xee100a10, 0xe2600000},
    // Calls to the native Circle Pad direction check in these aim routines only.
    Site{0x21c60c, 0x21c81c, 0xeb0014a8, 0xe320f000, 0xe3500000},
    Site{0x221a3c, 0x221c4c, 0xebffff9c, 0xe59609cc, 0xe3500000},
};

template <class Read>
std::optional<U32> Hook(const Read& read, U32 pc, U32 word) {
    if (pc < Sites[LookInputY].retail || pc > Sites[ZoomYaw].restoration)
        return {};
    for (unsigned i = 0; i < Sites.size(); ++i) {
        const auto& site = Sites[i];
        if ((pc != site.retail && pc != site.restoration) || word != site.word)
            continue;
        if (read(pc - 4) != site.before || read(pc + 4) != site.after)
            return {};
        if (i == PitchGain || i == YawGain) {
            const auto literal = pc + 8 + 4 * (word & 0xff);
            if (read(literal) != std::bit_cast<U32>(i == PitchGain ? 725.f : -715.f))
                return {};
        }
        return FirstSVC + i;
    }
    return {};
}

inline float AimSample(float sample, float previous, float acceleration_setting,
                       float deceleration_setting) {
    // Both aim routines truncate before use. A centered raw axis can be +0.5,
    // including on release from a negative turn.
    const float demand = std::trunc(sample), speed = std::trunc(previous);
    const bool accelerating = demand * speed < 0 || std::abs(demand) > std::abs(speed);
    const float smoothing = accelerating ? acceleration_setting : deceleration_setting;
    if (smoothing >= StockSmoothing)
        return previous;
    if (smoothing == 0)
        return sample;
    return std::lerp(sample, previous, smoothing / StockSmoothing);
}

template <class Registers, class Read>
U32 ReadAimAxis(unsigned step, const Registers& regs, Read read, bool right_only = false) {
    const U32 pad = regs[step == ZoomInputX || step == ZoomInputY ? 1 : 0];
    const U32 axis = pad + (step == LookInputX || step == ZoomInputX ? 0x38 : 0x3c);
    const float rise = acceleration.load(), fall = deceleration.load();
    const auto sample = [&](U32 address) {
        const float filtered = std::bit_cast<float>(read(address + 8));
        if (rise >= StockSmoothing && fall >= StockSmoothing)
            return filtered;
        return AimSample(std::bit_cast<float>(read(address)), filtered, rise, fall);
    };

    // Each analog record has the same raw and filtered coordinates, 0x18 bytes apart.
    // Taking the stronger input per axis keeps the native maximum turning speed.
    const float right = sample(axis + 0x18);
    if (right_only)
        return std::bit_cast<U32>(right);
    const float left = sample(axis);
    return std::bit_cast<U32>(std::abs(right) > std::abs(left) ? right : left);
}

// Shared by the native aim routines and third-person movement. Keep one
// fractional remainder per axis even when the camera changes during a shot.
struct MouseTurn {
    std::array<double, 2> fraction{};
    U32 player{};
    std::int64_t last_us{-1};
    float gain{};

    std::array<int, 2> Sample(U32 actor, std::int64_t now, bool allow_mouse, float zoom_gain = 1.f) {
        const bool same_session = actor == player && last_us >= 0 && now >= last_us &&
                                  now - last_us <= SessionGapUs;
        if (!same_session || !allow_mouse || gain != zoom_gain)
            fraction = {};
        player = actor;
        gain = zoom_gain;
        last_us = now;
        last_aim_us.store(now);
        if (!allow_mouse)
            return {};
        const auto counts = mouse.Take();
        // The game can switch aim routines when the stick is released. Counts
        // collected during that handoff still belong to this aim session.
        if (!same_session)
            return {};
        std::array<int, 2> step{};
        constexpr double units_per_count = 65536.0 / 360.0 * .075; // 0.075 degrees at 1x
        for (unsigned i = 0; i < 2; ++i) {
            if (counts[i] == 0)
                continue;
            const double turn = counts[i] * units_per_count * mouse_sensitivity.load() * zoom_gain +
                                fraction[i];
            const double whole = std::round(turn);
            fraction[i] = turn - whole;
            // Keep extreme single-tick motion from wrapping the game's signed angle before clipping.
            step[i] = static_cast<int>(std::clamp(whole, -16383., 16383.));
        }
        return step;
    }
};

struct State {
    std::int64_t last_us{-1};
    U32 player{};
    bool zoomed{};
    std::array<float, 2> velocity{};
    MouseTurn mouse_turn;
    std::array<int, 2> mouse_step{};
    bool adjusted_turn{};

    void Begin(U32 actor, bool zoom, std::int64_t now, bool allow_mouse, float zoom_gain) {
        const bool same_session =
            player == actor && last_us >= 0 && now >= last_us && now - last_us <= SessionGapUs;
        const bool continuous = same_session && zoomed == zoom;
        player = actor;
        zoomed = zoom;
        last_us = now;
        if (!continuous)
            velocity = {};
        adjusted_turn = false;
        mouse_step = mouse_turn.Sample(actor, now, allow_mouse, zoom_gain);
    }

    float Stick(unsigned axis, float target) {
        auto& speed = velocity[axis];
        const float smoothing = (speed * target < 0 || std::abs(target) > std::abs(speed))
                                    ? acceleration.load()
                                    : deceleration.load();
        if (smoothing <= StockSmoothing)
            return speed = target;
        const float time = (smoothing - StockSmoothing) / StockSmoothing;
        // Match the free-camera sliders' six half-lives over the selected time at 30 Hz.
        speed += (target - speed) * -std::expm1(-std::log(64.f) / (30.f * time));
        if (std::abs(target - speed) < .01f)
            speed = target;
        return std::round(speed);
    }

    template <class Registers, class FloatRegisters>
    void Apply(unsigned step, Registers& regs, FloatRegisters& fp, std::int64_t now,
               bool allow_mouse, bool right_only = false) {
        if (step == IdleBranch) {
            // r0 holds the native stick-idle result. A manual turn must update the gyro reference
            // before the motion-control path reconstructs the visible angles.
            const bool manual =
                adjusted_turn && player == regs[4] && now >= last_us && now - last_us < 2000;
            // The magnitude check at 0x21c830 only measures the left stick.
            // In right-stick-only mode, ignore that check and use the actual aim turn.
            if ((right_only || regs[0]) && !manual)
                regs[15] += 16; // branch target = next PC + 16
            adjusted_turn = false;
            return;
        }
        const float scale = sensitivity.load();
        if (step == PitchGain || step == YawGain) {
            fp[1] = std::bit_cast<U32>((step == PitchGain ? 725.f : -715.f) * scale);
            return;
        }
        const bool zoom = step == ZoomPitch || step == ZoomYaw;
        const unsigned axis = step == StickPitch || step == ZoomPitch ? 0 : 1;
        if (axis == 0) {
            // The zoom routine uses s17 as its angular gain, 300 at ordinary magnification.
            const float zoom_gain = zoom ? std::bit_cast<float>(fp[17]) / 300.f : 1.f;
            Begin(regs[4], zoom, now, allow_mouse, zoom_gain);
        }
        if (zoom) {
            const unsigned delta = axis == 0 ? 1 : 0, angle = axis == 0 ? 2 : 1;
            const float stick = Stick(axis, std::bit_cast<float>(fp[delta]) * scale);
            fp[delta] =
                std::bit_cast<U32>(std::bit_cast<float>(fp[angle]) + stick + mouse_step[axis]);
        } else {
            const int native = std::bit_cast<std::int32_t>(U32(regs[0] * regs[1]));
            const int stick = static_cast<int>(Stick(axis, native));
            adjusted_turn |= mouse_step[axis] != 0 || stick != 0;
            regs[0] = static_cast<U32>(stick + mouse_step[axis]);
        }
    }
};
} // namespace MM3D::FirstPersonAim
