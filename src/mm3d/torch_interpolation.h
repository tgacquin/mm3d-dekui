// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace MM3D::TorchInterpolation {

using Vertex = std::array<std::array<float, 4>, 3>; // position, UV, normal
using Point = std::array<float, 3>;
using Key = std::array<std::uint32_t, 4>; // three textures and scene generation
inline constexpr std::array<unsigned, 6> Rows{10, 11, 14, 15, 17, 18};
using Values = std::array<std::array<float, 4>, 6>;
using Offsets = std::array<float, 2>; // scrolling layers at rows 15 and 18
using Color = std::array<float, 4>;

struct Midpoint {
    Offsets uv;
    std::optional<Color> color;
    bool operator==(const Midpoint&) const = default;
};

// Both combiner stages use the same animated RGBA on this torch material.
template <class Stages>
std::optional<std::uint32_t> FlickerColor(const Stages& stages) {
    const auto& a = stages[1];
    const auto& b = stages[2];
    if (a.sources_raw != 0x034f033f || a.modifiers_raw != 0x222000 || a.ops_raw != 0x80009 ||
        a.scales_raw != 0 || b.sources_raw != 0x0eef03ef || b.modifiers_raw != 0 ||
        b.ops_raw != 0x10001 || b.scales_raw != 1 || a.const_color != b.const_color)
        return {};
    return a.const_color;
}

inline bool Near(float a, float b) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) < .001f;
}

// The captured upright torch quad has two scrolling UV layers, the last moving
// four times faster. Require its geometry as well as all three UV bases;
// six vertices alone also
// describes many unrelated effects. Indices refer to resolved CPU inputs.
inline bool Recognized(std::span<const Vertex> inputs, std::span<const std::uint32_t> order,
                       const Values& uv) {
    if (inputs.size() != 4 || order.size() != 6)
        return false;
    constexpr unsigned corners[]{0, 1, 2, 0, 3, 1};
    constexpr float positions[4][2]{{-4000, 0}, {4000, 16000}, {-4000, 16000}, {4000, 0}};
    constexpr float texcoords[4][2]{{0, 0}, {1, 1}, {0, 1}, {1, 0}};
    const std::array<std::uint32_t, 4> indices{order[0], order[1], order[2], order[4]};
    for (unsigned i = 0; i < 4; ++i) {
        if (indices[i] >= inputs.size())
            return false;
        for (unsigned j = 0; j < i; ++j)
            if (indices[i] == indices[j])
                return false;
        const auto& v = inputs[indices[i]];
        for (unsigned c = 0; c < 4; ++c) {
            const float position = c < 2 ? positions[i][c] : c == 3 ? 1.f : 0.f;
            const float texcoord = c < 2 ? texcoords[i][c] : c == 3 ? 1.f : 0.f;
            if (!Near(v[0][c], position) || !Near(v[1][c], texcoord) ||
                !Near(v[2][c], c == 2 ? 1.f : 0.f))
                return false;
        }
    }
    for (unsigned i = 0; i < 6; ++i)
        if (order[i] != indices[corners[i]])
            return false;
    constexpr float basis[]{1, 1, 1, 1, -2, 2};
    for (unsigned r = 0; r < Rows.size(); ++r)
        for (unsigned c = 0; c < 4; ++c) {
            if ((r == 3 || r == 5) && c == 3)
                continue;
            if (!Near(uv[r][c], c == r % 2 ? basis[r] : 0.f))
                return false;
        }
    return std::isfinite(uv[3][3]) && uv[3][3] >= -1 && uv[3][3] <= 0 &&
           Near(uv[5][3], 4 * uv[3][3]);
}

class History {
    struct Entry {
        Key key;
        Point origin;
        std::uint64_t frame;
        float phase;
        std::optional<std::uint32_t> color;
        std::optional<Midpoint> half;
        bool ambiguous{};
    };

    std::vector<Entry> entries;

public:
    void Reset() {
        entries.clear();
    }

    std::optional<Midpoint> Apply(std::uint64_t frame, const Key& key, const Point& origin,
                                  float phase, std::optional<std::uint32_t> color = {}) {
        if (!std::isfinite(phase) || phase < -1 || phase > 0)
            return {};
        for (float x : origin)
            if (!std::isfinite(x))
                return {};
        for (auto it = entries.begin(); it != entries.end();)
            if (it->frame > frame || frame - it->frame > 1)
                it = entries.erase(it);
            else
                ++it;
        Entry* match = nullptr;
        for (auto& e : entries) {
            if (e.key != key)
                continue;
            bool same = true;
            for (unsigned c = 0; c < 3; ++c)
                same &= std::abs(e.origin[c] - origin[c]) < .05f;
            if (!same)
                continue;
            if (match)
                return {};
            match = &e;
        }
        if (!match) {
            if (entries.size() < 64)
                entries.push_back({key, origin, frame, phase, color, {}});
            return {};
        }
        auto& e = *match;
        if (e.frame == frame) {
            if (!Near(phase, e.phase)) {
                e.ambiguous = true;
                e.half.reset();
            }
            if (color != e.color) {
                e.color.reset();
                if (e.half)
                    e.half->color.reset();
            }
            return e.half;
        }

        // Measured torch scroll is -1/60 texture repeat per guest frame. Accept
        // stationary phases too, but reject resets and unrelated animations.
        float delta = phase - e.phase;
        delta -= std::round(delta);
        std::optional<Midpoint> half;
        if (!e.ambiguous && e.frame + 1 == frame &&
            (std::abs(delta) < .00001f || std::abs(delta + 1.f / 60) < .00001f)) {
            // Keep the midpoint on the current endpoint's side of the wrap.
            // The renderer samples this interval again for e.g. 120 Hz.
            const float value = phase - delta * .5f;
            half = Midpoint{{value, 4 * value}, {}};
            if (e.color && color) {
                auto& rgba = half->color.emplace();
                for (unsigned c = 0; c < rgba.size(); ++c) {
                    const unsigned shift = 8 * c;
                    rgba[c] = (((*e.color >> shift) & 255) + ((*color >> shift) & 255)) / 510.f;
                }
            }
        }
        e = {key, origin, frame, phase, color, half};
        return half;
    }
};
}
