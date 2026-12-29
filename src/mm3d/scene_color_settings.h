// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>

namespace MM3D::Bloom {

inline std::atomic<bool> sky_only{false};
inline constexpr int DefaultIntensity = 45;
inline std::atomic<int> effective_intensity{0};
}

namespace MM3D::Fxaa {

inline std::atomic<bool> enabled{false};
}

namespace MM3D::ColorGrading {

// One snapshot per draw so a reset cannot mix values from different frames.
struct Options {
    std::int8_t shadows{}, midtones{}, highlights{}, temperature{};

    constexpr bool Active() const {
        return shadows || midtones || highlights || temperature;
    }

    constexpr bool operator==(const Options&) const = default;
};

inline constexpr int ToneLimit = 50;
inline constexpr int TemperatureLimit = 100;

constexpr std::int8_t Bounded(int value, int limit = ToneLimit) {
    return static_cast<std::int8_t>(std::clamp(value, -limit, limit));
}

inline std::atomic<Options> current{Options{}};
}
