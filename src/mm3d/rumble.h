// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>

namespace MM3D::Rumble {
using Clock = std::chrono::steady_clock;
struct Cue {
    int intensity, hold, decay;
    bool override_request = false;
};

// zeldaret/mm z_rumble.c and sys_rumble.c use 64 request slots plus one
// override. Drive modern motors with the envelope instead of the Pak's PWM.
class Mixer {
    struct Envelope {
        Cue cue{};
        Clock::time_point start{};
        int Sample(Clock::time_point now) const {
            if (!cue.intensity) return 0;
            const double ticks = std::chrono::duration<double>(now - start).count() * 60;
            return static_cast<int>(std::max(0., cue.intensity -
                std::max(0., ticks - cue.hold) * cue.decay));
        }
    };
    std::array<Envelope, 64> requests{};
    Envelope override{};
public:
    void Request(Cue cue, Clock::time_point now) {
        if (cue.intensity <= 0 || cue.decay <= 0) return;
        if (cue.override_request) {
            override = {cue, now};
            return;
        }
        for (auto& slot : requests) {
            if (!slot.Sample(now)) {
                slot = {cue, now};
                return;
            }
        }
    }
    std::uint16_t Sample(Clock::time_point now, int percent = 100) const {
        int amount = override.Sample(now);
        if (!amount) {
            for (const auto& slot : requests) amount = std::max(amount, slot.Sample(now));
        }
        return static_cast<std::uint16_t>(amount * 257 * std::clamp(percent, 0, 100) / 100);
    }
};

// Each reporting actor supplies its squared distance. Use the closest one
// per native gameplay frame, even when several secrets overlap.
class SecretDetector {
    std::uint32_t context{}, frame{};
    float charge{}, strongest{};
    bool pulsed{};
public:
    bool Update(std::uint32_t play, std::uint32_t tick, float squared) {
        if (context != play || tick < frame) *this = {};
        if (context != play || tick != frame) {
            context = play;
            frame = tick;
            strongest = 0;
            pulsed = false;
        }
        if (pulsed) return false;
        // MM3D updates at 30 Hz. The N64 accumulator ran at 20 Hz.
        const float step = std::max(0.f, 200000.f - squared * 5.f) * (2.f / 3.f);
        if (step > strongest) {
            charge += step - strongest;
            strongest = step;
        }
        if (charge <= 4000000.f) return false;
        charge = 0;
        pulsed = true;
        return true;
    }
};
inline SecretDetector secrets;
inline std::atomic<bool> enabled{true};
inline std::atomic<int> strength{100};
inline std::mutex mutex;
inline Mixer mixer;
inline void Request(Cue cue) {
    std::lock_guard lock{mutex};
    if (enabled.load()) mixer.Request(cue, Clock::now());
}
inline void Clear() {
    std::lock_guard lock{mutex};
    mixer = {};
    secrets = {};
}
inline std::uint16_t Sample() {
    std::lock_guard lock{mutex};
    if (!enabled.load()) mixer = {};
    return mixer.Sample(Clock::now(), strength.load());
}
}
