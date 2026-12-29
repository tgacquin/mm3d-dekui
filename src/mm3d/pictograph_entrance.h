// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>

namespace MM3D::ShowPictograph {

constexpr int DefaultDurationMs = 180, MaxDurationMs = 1000;
constexpr int DefaultSpeed = 100, MinSpeed = 25, MaxSpeed = 400, DefaultEaseOut = 50;
constexpr float TravelPixels = 24.f;
inline std::atomic<int> fade_ms{DefaultDurationMs}, move_ms{DefaultDurationMs};
inline std::atomic<int> speed_percent{DefaultSpeed}, ease_out{DefaultEaseOut};

struct Timing {
    static float Fraction(std::int64_t elapsed, int ms) {
        return ms ? std::clamp(float(elapsed) * speed_percent.load() / (100000.f * ms), 0.f, 1.f)
                  : 1.f;
    }

    static float Fade(float t) {
        return t * (2.f - t);
    }

    static float Move(float t) {
        return std::lerp(t, Fade(t), ease_out.load() / 100.f);
    }
};

struct EntrancePose {
    float y, alpha;

    static EntrancePose At(std::int64_t elapsed) {
        return {TravelPixels * (1 - Timing::Move(Timing::Fraction(elapsed, move_ms.load()))),
                Timing::Fade(Timing::Fraction(elapsed, fade_ms.load()))};
    }
};

// The guest renders the current endpoint. Keep the preceding endpoint for the
// renderer's extra presentation samples, including both eyes of the same draw.
struct ShutterSample {
    std::uint64_t frame;
    EntrancePose previous, current;
    bool closing = false;
    std::uint64_t session = 0;
};

inline std::mutex shutter_mutex;
inline std::optional<ShutterSample> samples[2];
inline std::atomic<std::uint64_t> last_frame{~std::uint64_t{}};
inline std::uint64_t shutter_session = 0; // guarded by shutter_mutex

inline void Publish(ShutterSample sample) {
    std::scoped_lock lock(shutter_mutex);
    sample.session = shutter_session;
    samples[sample.frame % 2] = sample;
    last_frame.store(sample.frame);
}

inline void ResetSamples() {
    std::scoped_lock lock(shutter_mutex);
    ++shutter_session;
    samples[0].reset();
    samples[1].reset();
    last_frame = ~std::uint64_t{};
}

inline bool Recent(std::uint64_t frame) {
    const auto last = last_frame.load(std::memory_order_relaxed);
    return last != ~std::uint64_t{} && (last == frame || last + 1 == frame || frame + 1 == last);
}

inline std::optional<ShutterSample> Sample(std::uint64_t frame) {
    if (!Recent(frame))
        return {};
    std::scoped_lock lock(shutter_mutex);
    for (auto stamp : {frame, frame - 1}) {
        const auto& s = samples[stamp % 2];
        if (s && s->frame == stamp)
            return s;
    }
    return {};
}

// Keep the packed draw's actual endpoints. The frame may change register slots
// as the blackboard enters or leaves its batch, so store pane-relative values.
struct PhotoDraw {
    std::array<float, 4> x{}, y{}, opacity{};
    float tint = 1;
    bool operator==(const PhotoDraw&) const = default;
};

struct PhotoDrawHistory {
    struct Entry {
        std::uint32_t buffer, texture;
        PhotoDraw draw;
    };

    struct Frame {
        std::uint64_t number = ~std::uint64_t{}, session = 0;
        std::vector<Entry> draws;
    };

    std::array<Frame, 2> frames;

    std::optional<PhotoDraw> Observe(const ShutterSample& clip, std::uint64_t frame,
                                     std::uint32_t buffer, std::uint32_t texture,
                                     const PhotoDraw& now, bool require_same_geometry = false) {
        auto& cur = frames[frame % 2];
        if (cur.number != frame || cur.session != clip.session) {
            cur.number = frame;
            cur.session = clip.session;
            cur.draws.clear();
        }
        const auto match = [&](const Entry& e) {
            return e.buffer == buffer && e.texture == texture;
        };
        const auto& prior = frames[(frame + 1) % 2];
        const auto prev = std::ranges::find_if(prior.draws, match);
        const bool adjacent =
            prior.number + 1 == frame && prior.session == clip.session && prev != prior.draws.end();
        if (require_same_geometry && (!adjacent || prev->draw.x != now.x || prev->draw.y != now.y))
            return {};
        auto here = std::ranges::find_if(cur.draws, match);
        if (here == cur.draws.end())
            cur.draws.push_back({buffer, texture, now});
        else
            here->draw = now;
        if (!clip.closing || !adjacent || prev->draw == now)
            return {};
        PhotoDraw half;
        for (unsigned i = 0; i < 4; ++i) {
            half.x[i] = std::lerp(prev->draw.x[i], now.x[i], .5f);
            half.y[i] = std::lerp(prev->draw.y[i], now.y[i], .5f);
            half.opacity[i] = std::lerp(prev->draw.opacity[i], now.opacity[i], .5f);
        }
        half.tint = std::lerp(prev->draw.tint, now.tint, .5f);
        return half;
    }
};
}
