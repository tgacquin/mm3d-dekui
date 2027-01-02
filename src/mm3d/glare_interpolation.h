// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <span>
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
        return GlareMaterial(tev);
    }

    static bool GlareMaterial(const Tev& tev) {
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

    // The ranch uses perspective flares. Each emitter submits twelve quads in
    // world space plus a degenerate strip connector after every quad.
    struct WorldSample {
        std::array<std::array<float, 3>, CircleCount * 4> points{};
        float alpha{};
        bool operator==(const WorldSample&) const = default;
    };

    static constexpr std::array<float, 2> FlareUV(unsigned vertex) {
        constexpr unsigned tiles[]{0, 1, 2, 3, 4, 1, 2, 0, 3, 4, 1, 0};
        constexpr float left[]{0, .75f, .75f, .5f, .5f};
        constexpr float bottom[]{0, .25f, 0, 0, .25f};
        const unsigned tile = tiles[vertex / 4];
        const float size = tile == 0 ? .5f : .25f;
        return {left[tile] + ((vertex & 2) ? size : 0),
                bottom[tile] + ((vertex & 1) ? 0 : size)};
    }

    template <class Read>
    static std::optional<WorldSample> DecodeWorld(unsigned count, std::span<const std::uint32_t> order,
                                                   float alpha, Read read) {
        WorldSample sample{};
        if (count != sample.points.size() + 1 || order.size() != CircleCount * 6 ||
            !std::isfinite(alpha) || alpha < 0 || alpha > 1)
            return {};
        constexpr unsigned strip[]{0, 1, 2, 3, 3, 4};
        for (unsigned i = 0; i < order.size(); ++i)
            if (order[i] != (i / 6) * 4 + strip[i % 6])
                return {};
        bool visible = false;
        for (unsigned i = 0; i < sample.points.size(); ++i) {
            for (unsigned c = 0; c < 2; ++c) {
                const float uv = read(i, 1, c);
                // The atlas has a small inset at one tile boundary.
                if (!std::isfinite(uv) || std::abs(uv - FlareUV(i)[c]) > .002f)
                    return {};
            }
            for (unsigned c = 0; c < 3; ++c) {
                const float value = read(i, 0, c);
                if (!std::isfinite(value) || std::abs(value) > 100000)
                    return {};
                sample.points[i][c] = value;
            }
            if (i % 4 == 3 && sample.points[i] != sample.points[i - 3])
                visible = true;
        }
        if (!visible)
            return {};
        sample.alpha = alpha;
        return sample;
    }

    class WorldHistory {
        using Key = std::array<std::uint32_t, 3>; // texture, framebuffer, generation
        struct Entry {
            WorldSample sample;
            std::optional<WorldSample> half;
            bool used{};
        };
        Key key{};
        std::uint64_t frame{};
        std::vector<Entry> previous, current;

    public:
        std::optional<WorldSample> Apply(std::uint64_t next, const Key& next_key,
                                         const WorldSample& sample) {
            if (key != next_key || next != frame) {
                previous.clear();
                if (next_key == key && next == frame + 1)
                    previous.swap(current);
                current.clear();
                frame = next;
                key = next_key;
            }
            for (const auto& entry : current)
                if (entry.sample == sample)
                    return entry.half;
            if (current.size() >= 16)
                return {};

            // Several beams and the much faster UFO can overlap. Reject
            // ambiguous matches and never give one emitter's path to two.
            Entry* best = nullptr;
            float first = 1e30f, second = 1e30f;
            for (auto& entry : previous) {
                float distance = 0;
                for (unsigned i = 0; i < sample.points.size(); ++i) {
                    float step = 0;
                    for (unsigned c = 0; c < 3; ++c) {
                        const float delta = sample.points[i][c] - entry.sample.points[i][c];
                        step += delta * delta;
                    }
                    distance = std::max(distance, step);
                    if (distance > 160 * 160)
                        break;
                }
                if (distance < first) {
                    second = first;
                    first = distance;
                    best = &entry;
                } else {
                    second = std::min(second, distance);
                }
            }
            auto& result = current.emplace_back(Entry{sample, {}});
            if (best && !best->used && first <= 160 * 160 && second > first * 1.5f + .01f) {
                best->used = true;
                auto& half = result.half.emplace(WorldSample{});
                half.alpha = (sample.alpha + best->sample.alpha) * .5f;
                for (unsigned i = 0; i < sample.points.size(); ++i)
                    for (unsigned c = 0; c < 3; ++c)
                        half.points[i][c] = (sample.points[i][c] + best->sample.points[i][c]) * .5f;
            }
            return result.half;
        }
    };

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
