// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <atomic>
#include <cstdint>

namespace MM3D::ProjectRestoration {
enum Feature : unsigned {
    Deku, Ice, Notebook, Platforms, Zora, Inverted, Goron, Elegy,
    Odolwa, Goht, Gyorg, Twinmold,
    Keeta, Glitches, HeartSound, Soaring, Hints,
    Count,
    // Internal patch categories are never user settings.
    FixedControls = Count, VerifyOnly
};
using Options = std::array<bool, Count>;
// D-pad masks, transformation skips and ocarina shoulders are shared controls.
inline constexpr const char* Keys[] = {
    "deku_hopping", "ice_arrows", "notebook_transitions", "moving_platforms",
    "zora_swimming", "inverted_time",
    "goron_rolling", "fast_elegy", "odolwa", "goht", "gyorg", "twinmold",
    "keeta", "glitches", "heart_piece_sound",
    "fast_soaring", "hints",
};
static_assert(std::size(Keys) == Count && Count <= 32);
inline constexpr Options Defaults = [] {
    Options values{};
    values.fill(true);
    return values;
}();

template <class JsonObject>
Options FromJson(const JsonObject& object) {
    Options values{};
    for (unsigned i = 0; i < Count; ++i)
        values[i] = object.value(Keys[i]).toBool(true);
    return values;
}

constexpr std::uint32_t DisabledMask(const Options& values) {
    std::uint32_t mask = 0;
    for (unsigned i = 0; i < Count; ++i)
        if (!values[i])
            mask |= 1u << i;
    return mask;
}

// Snapshot these once at boot. The menu edits the next launch's settings.
inline std::atomic<std::uint32_t> requested_disabled{0};
inline std::atomic_bool incompatible{false};
} // namespace MM3D::ProjectRestoration
