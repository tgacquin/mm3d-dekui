// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <span>

namespace MM3D::DawnCards {
struct Options {
    bool enabled = true;
    int heading_face = 0, hours_face = 0;
    int heading_weight = 750, hours_weight = 500;
    float heading_width = 111.f;
    float heading_spacing = 1.25f; // Native texture pixels per character gap.
    bool archivo_headings = true;
    bool operator==(const Options&) const = default;
};
inline std::mutex settings_mutex;
inline Options settings;
inline std::atomic<unsigned> revision{1};
inline void Configure(const Options& value) {
    std::scoped_lock lock(settings_mutex);
    if (value != settings) {
        settings = value;
        ++revision;
    }
}
inline Options Current() {
    std::scoped_lock lock(settings_mutex);
    return settings;
}
constexpr int Scale = 8, Width = 256;
int Identify(std::uint64_t hash, unsigned height);
bool Render(int card, const Options& options, std::span<std::uint8_t> bottom_up_rgba, int scale = Scale);
}
