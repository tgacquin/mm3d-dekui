// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cmath>

namespace MM3D {

enum class LayoutUnit { Pixels, Scale, Model, ScreenPercent };
constexpr float LayoutLimit = 1.e6f;

inline double LayoutStep(float origin, LayoutUnit unit) {
    if (unit == LayoutUnit::Scale)
        return (origin > 0 ? double(origin) : 1.) / 100.;
    if (unit == LayoutUnit::ScreenPercent)
        return .01;
    return 1.;
}

inline float LayoutDelta(float value, float origin, LayoutUnit unit) {
    return static_cast<float>((double(value) - origin) / LayoutStep(origin, unit));
}

inline float LayoutAbsolute(float delta, float origin, LayoutUnit unit, float minimum,
                            float maximum) {
    // Zero restores even a fractional origin exactly. Coupled edges still respect their neighbor.
    const double value = double(origin) + double(delta) * LayoutStep(origin, unit);
    return static_cast<float>(std::clamp(value, double(minimum), double(maximum)));
}
}
