// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>
#include "mm3d/camera_midpoint.h"

namespace MM3D {

struct GlareInterpolation {
    using Tev = std::array<std::array<std::uint32_t, 5>, 6>;

    static constexpr unsigned CircleCount = 12;
    static constexpr float MaxStep = 40.f; // native screen pixels per game update

    static bool ScreenVertexCount(unsigned count) {
        return count == 72 || count == 10;
    }

    static bool ScreenDraw(const CameraMidpoint::Matrix& projection,
                           const CameraMidpoint::Matrix& model, const Tev& tev, unsigned vertices) {
        if (!ScreenVertexCount(vertices))
            return false;
        CameraMidpoint::Matrix p{};
        p[0] = {0, -1. / 120, 0, 1};
        p[1] = {-1. / 200, 0, 0, 1};
        p[2] = {0, 0, 1. / 1800, 1. / 3};
        p[3][3] = 1;
        auto m = CameraMidpoint::Identity();
        m[2][3] = -1200;
        if (vertices == 10) {
            // The rotating glare strip shares the ray texture and material but has its own
            // screen-space rotation, uniform scale and slightly different depth.
            m[0] = {model[0][0], model[0][1], 0, model[0][3]};
            m[1] = {-model[0][1], model[0][0], 0, model[1][3]};
            m[2][3] = -1200.050048828125;
        }
        if (!CameraMidpoint::Near(projection, p, 1e-6) || !CameraMidpoint::Near(model, m, 1e-6))
            return false;
        const Tev expected{{{238030384, 0, 65537, 0, 0},
                            {250547951, 0, 65537, 0xffffffff, 0},
                            {268374015, 0, 0, 0xffffffff, 0},
                            {268374015, 0, 0, 0xffffffff, 0},
                            {268374015, 0, 0, 0xffffffff, 0},
                            {268374015, 0, 0, 0xffffffff, 0}}};
        auto material = tev;
        material[1][3] |= 0xff000000; // animated glare intensity
        return material == expected;
    }

    // CPU vertices are already shaded. For this fixed orthographic effect,
    // interpolating clip XY is equivalent to interpolating input screen XY.
    // UV/depth checks preserve topology; no guest buffer or replay cache changes.
    struct ScreenVertex {
        std::array<float, 4> position{}, color{};
        std::array<float, 2> uv{};
        bool operator==(const ScreenVertex&) const = default;
    };

    struct ScreenSample {
        std::vector<ScreenVertex> vertices;
        float alpha{};
        bool operator==(const ScreenSample&) const = default;
    };

    class ScreenHistory {
        using Key = std::array<std::uint32_t, 3>; // texture, framebuffer, generation
        Key key{};
        std::uint64_t frame{};
        ScreenSample current;
        std::optional<ScreenSample> midpoint;

        bool CanBlend(const ScreenSample& sample, unsigned first, unsigned size) const {
            for (unsigned i = first; i < first + size; ++i) {
                const auto& a = current.vertices[i];
                const auto& b = sample.vertices[i];
                if (a.uv != b.uv || a.position[2] != b.position[2] ||
                    std::abs(a.position[0] - b.position[0]) > MaxStep / 120 ||
                    std::abs(a.position[1] - b.position[1]) > MaxStep / 200)
                    return false;
            }
            return true;
        }

    public:
        void Reset() {
            frame = 0;
            current = {};
            midpoint.reset();
        }

        std::optional<ScreenSample> Apply(std::uint64_t next, const Key& next_key,
                                          const ScreenSample& sample) {
            if (sample.vertices.empty() || sample.vertices.size() > 216 ||
                sample.vertices.size() % 3 || !std::isfinite(sample.alpha) || sample.alpha < 0 ||
                sample.alpha > 1) {
                Reset();
                return {};
            }
            for (const auto& v : sample.vertices) {
                for (float x : v.position)
                    if (!std::isfinite(x)) {
                        Reset();
                        return {};
                    }
                for (float x : v.color)
                    if (!std::isfinite(x)) {
                        Reset();
                        return {};
                    }
                for (float x : v.uv)
                    if (!std::isfinite(x)) {
                        Reset();
                        return {};
                    }
                if (v.position[3] != 1) {
                    Reset();
                    return {};
                }
            }
            if (frame == next && key == next_key)
                return current == sample ? midpoint : std::nullopt;
            midpoint.reset();
            if (frame && next == frame + 1 && key == next_key &&
                current.vertices.size() == sample.vertices.size()) {
                // The 72-index strip expands to 70 triangles. Each circle uses
                // two triangles, then four degenerate connectors (two at the
                // end). Leave connectors native, including the unused last UV.
                // The smaller rotating flare stays a single unit.
                constexpr unsigned stripSize = (72 - 2) * 3;
                const bool circles = sample.vertices.size() == stripSize;
                const unsigned count = circles ? CircleCount : 1;
                const unsigned size = circles ? 6 : sample.vertices.size();
                for (unsigned circle = 0; circle < count; ++circle) {
                    const unsigned first = circle * 18;
                    if (!CanBlend(sample, first, size))
                        continue;
                    if (!midpoint) {
                        midpoint.emplace(sample);
                        midpoint->alpha = (current.alpha + sample.alpha) * .5f;
                    }
                    for (unsigned i = first; i < first + size; ++i) {
                        auto& v = midpoint->vertices[i];
                        const auto& old = current.vertices[i];
                        for (unsigned c = 0; c < 2; ++c)
                            v.position[c] = (v.position[c] + old.position[c]) * .5f;
                        for (unsigned c = 0; c < 4; ++c)
                            v.color[c] = (v.color[c] + old.color[c]) * .5f;
                    }
                }
            }
            current = sample;
            key = next_key;
            frame = next;
            return midpoint;
        }
    };

    using Points = std::array<std::array<float, 3>, 49>;
    Points previous{};
    std::uint64_t frame{};
    std::uint32_t texture{};
    unsigned generation{};

    std::optional<Points> Apply(std::uint64_t now, std::uint32_t tex, unsigned epoch,
                                const Points& current) {
        bool compatible = frame && now == frame + 1 && tex == texture && epoch == generation;
        for (unsigned i = 0; i < 49; ++i)
            for (unsigned j = 0; j < 3; ++j) {
                if (!std::isfinite(current[i][j])) {
                    frame = 0;
                    return {};
                }
                if (j == 2 || i == 48)
                    compatible &= current[i][j] == previous[i][j];
            }
        Points result = current;
        if (compatible) {
            // Indexed draws share four corners per circle. A fast peripheral
            // circle must not veto movement near the centre of the screen.
            bool moved = false;
            for (unsigned first = 0; first < CircleCount * 4; first += 4) {
                bool safe = true;
                for (unsigned i = first; i < first + 4; ++i)
                    for (unsigned j = 0; j < 2; ++j)
                        safe &= std::abs(current[i][j] - previous[i][j]) <= MaxStep;
                if (!safe)
                    continue;
                for (unsigned i = first; i < first + 4; ++i) {
                    moved |= current[i] != previous[i];
                    for (unsigned j = 0; j < 2; ++j)
                        result[i][j] = (current[i][j] + previous[i][j]) * .5f;
                }
            }
            compatible = moved;
        }
        previous = current;
        frame = now;
        texture = tex;
        generation = epoch;
        return compatible ? std::optional(result) : std::nullopt;
    }
};
}
