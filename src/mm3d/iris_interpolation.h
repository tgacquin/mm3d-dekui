// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/glare_interpolation.h"
#include "mm3d/lens_interpolation.h"

namespace MM3D::IrisInterpolation {

template <class Model>
bool ScreenMesh(const Model& m, unsigned width, unsigned height) {
    // The mask keeps the same 400x240 screen basis while its vertices animate.
    return width == 128 && height == 128 && m[0][0] == 400 && m[0][1] == 0 && m[0][2] == 0 &&
           m[0][3] == 0 && m[1][0] == 0 && m[1][1] == 240 && m[1][2] == 0 && m[1][3] == 0 &&
           m[2][0] == 0 && m[2][1] == 0 && m[2][2] == 0 && std::abs(m[2][3] + 1200) < 1;
}

inline bool Matches(const LensInterpolation::Values& u, const LensInterpolation::Material& m,
                    unsigned width, unsigned height) {
    if (m.textures != 1 || m.depth_write || m.alpha[0] ||
        m.state != std::array<unsigned, 7>{1, 6, 7, 0, 15, 0, 0})
        return false;
    auto expected = LensInterpolation::Tev{};
    for (auto& stage : expected)
        stage = {268374015, 0, 0, 0xffffffff, 0};
    expected[0] = {238030384, 0, 65537, 0, 0};
    if (m.tev != expected || u[8] != std::array<float, 4>{0, 0, 0, 1})
        return false;
    const std::array<std::array<float, 4>, 4> projection{
        {{0, -1.f / 120, 0, 1}, {-1.f / 200, 0, 0, 1}, {0, 0, 1.f / 1800, 1.f / 3}, {0, 0, 0, 1}}};
    for (unsigned r = 0; r < 4; ++r)
        for (unsigned c = 0; c < 4; ++c)
            if (!LensInterpolation::Near(u[r][c], projection[r][c]))
                return false;
    return ScreenMesh(u.data() + 20, width, height);
}

using Vertices = std::vector<GlareInterpolation::ScreenVertex>;
using Key = std::array<std::uint32_t, 3>; // texture, framebuffer, generation

class History {
    std::uint64_t frame{};
    Key owner{};
    Vertices previous;
    bool duplicate = false;

public:
    std::optional<Vertices> Apply(std::uint64_t next, const Key& key, const Vertices& current) {
        if (current.empty() || current.size() > 96 || current.size() % 3) {
            *this = {};
            return {};
        }
        for (const auto& v : current) {
            if (v.position[3] != 1.f) {
                *this = {};
                return {};
            }
            for (float x : v.position)
                if (!std::isfinite(x)) {
                    *this = {};
                    return {};
                }
            for (float x : v.uv)
                if (!std::isfinite(x)) {
                    *this = {};
                    return {};
                }
            for (float x : v.color)
                if (!std::isfinite(x)) {
                    *this = {};
                    return {};
                }
        }
        if (next == frame && owner == key) {
            duplicate = true;
            return {};
        }
        std::optional<Vertices> half;
        if (!duplicate && next == frame + 1 && owner == key && previous.size() == current.size()) {
            half = current;
            for (unsigned i = 0; i < current.size(); ++i) {
                auto& v = (*half)[i];
                for (unsigned c = 0; c < 2; ++c) {
                    v.position[c] = (previous[i].position[c] + current[i].position[c]) * .5f;
                    v.uv[c] = (previous[i].uv[c] + current[i].uv[c]) * .5f;
                }
                for (unsigned c = 0; c < 4; ++c)
                    v.color[c] = (previous[i].color[c] + current[i].color[c]) * .5f;
            }
        }
        previous = current;
        frame = next;
        owner = key;
        duplicate = false;
        return half;
    }
};
}
