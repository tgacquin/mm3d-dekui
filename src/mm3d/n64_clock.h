// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include "mm3d/diagnostics.h"

namespace MM3D::N64Clock {

inline constexpr char TextureFolder[] = "n64-clock-hd";

// The guest draw hook never suppresses a clock until the host
// has loaded all sprites and has a supported top-screen viewport.
struct View {
    unsigned day{}, ticks{};
    bool inverted{};
    float x{}, bottom{}, scale{}, opacity{};
    std::uint64_t frame{};
    bool expired{};

    bool FinalHours() const {
        return expired || (day == 3 && ticks < 0x4000);
    }
};

inline std::atomic_bool enabled{false};
inline std::atomic_bool open_texture_folder{false};
inline std::mutex mutex;
inline View current;

inline void Publish(View view) {
    std::scoped_lock lock(mutex);
    current = view;
}

inline View Snapshot() {
    std::scoped_lock lock(mutex);
    return guest_frames.load() - current.frame <= 1 ? current : View{};
}
} // namespace MM3D::N64Clock
