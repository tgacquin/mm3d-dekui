// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace MM3D::InterpolationRate {

inline std::atomic<unsigned> target{60};
inline std::atomic<bool> match_display{false};
inline std::atomic<float> display_hz{60};

inline unsigned Target() {
    return match_display ? unsigned(std::clamp(std::lround(display_hz.load()), 30l, 120l))
                         : std::clamp(target.load(), 30u, 120u);
}

struct Plan {
    std::array<float, 4> phases{.5f, 1.f};
    unsigned count = 2, fps = 60;

    unsigned IntermediateCount() const {
        return count - (phases[count - 1] == 1.f);
    }
};

class Clock {
    std::uint64_t last = ~std::uint64_t{};
    unsigned remainder = 0;
    Plan plan;

public:
    const Plan& Next(std::uint64_t frame, unsigned fps) {
        fps = std::clamp(fps, 30u, 120u);
        if (frame == last && fps == plan.fps)
            return plan;
        if (frame != last + 1 || fps != plan.fps)
            remainder = 0;
        plan.count = 0;
        plan.fps = fps;
        last = frame;
        for (unsigned tick = 30 - remainder; tick <= fps; tick += 30)
            plan.phases[plan.count++] = float(tick) / fps;
        remainder = (remainder + fps) % 30;
        return plan;
    }
};

// Existing draw classifiers recover a half-frame pose. Evaluate its displacement
// from the current native endpoint at the requested time.
inline float Sample(float native, float half, float phase) {
    return phase == .5f || native == half ? half : native + (half - native) * (2.f * (1.f - phase));
}
}
