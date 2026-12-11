// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>

namespace MM3D::Bloom {
inline std::atomic<bool> sky_only{false};
inline constexpr int DefaultIntensity=45;
inline std::atomic<int> effective_intensity{0};
}

namespace MM3D::Fxaa {
inline std::atomic<bool> enabled{false};
}
