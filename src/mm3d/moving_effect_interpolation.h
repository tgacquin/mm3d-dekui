// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <bit>
#include <map>
#include <vector>
#include "mm3d/link_pose_math.h"
#include "mm3d/song_effect_interpolation.h"

namespace MM3D::MovingEffectInterpolation {

using LinkPoseMath::Matrix;
using SongEffectInterpolation::Values;
using Tev = std::array<std::array<std::uint32_t, 5>, 6>;

struct Pattern {
    unsigned vertices, mask;
    std::array<float, 6> basis, step, period;
    Tev material;
};

// Bubble flames, beaver wakes and alien glow: material, UV basis and measured
// scroll velocity identify each independently moving model instance.
inline constexpr Pattern Patterns[]{
    {12,
     7,
     {1.0f, 1.0f, 2.0f, 1.0f, 1.0f, 1.0f},
     {0.0f, 0.0f, 0.0f, -0.03333333333333333f, 0.0f, -0.016666666666666666f},
     {0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 1.0f},
     {{{238027845u, 0u, 65544u, 4278203365u, 0u},
       {250547775u, 0u, 65537u, 4294967295u, 0u},
       {236916463u, 0u, 1u, 4278203365u, 0u},
       {250547743u, 0u, 65536u, 4278190080u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u}}}},
    {24,
     3,
     {2.0f, 2.0f, 1.0f, 1.0f, 0.0f, 0.0f},
     {0.0f, 0.0f, 0.0f, -0.03333333333333333f, 0.0f, 0.0f},
     {0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f},
     {{{249564739u, 0u, 65537u, 4294967295u, 1u},
       {236916463u, 0u, 1u, 4281578188u, 0u},
       {250547743u, 0u, 65536u, 4278190080u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u}}}},
    {180,
     7,
     {1.0f, 1.0f, 1.0f, 2.0f, -2.0f, 5.0f},
     {0.0f, 0.0f, 0.03333333333333333f, -0.06666666666666667f, -0.1f, -0.08333333333333333f},
     {0.f, 0.f, 2.f, 4.f, 6.f, 5.f},
     {{{55837524u, 2236416u, 589833u, 4278190080u, 0u},
       {250547743u, 0u, 65536u, 1426063360u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u}}}},
    {144,
     7,
     {4.0f, 1.0f, 6.0f, 2.0f, 8.0f, -3.0f},
     {-0.06666666666666667f, 0.0f, -0.05f, -0.13333333333333333f, 0.0f, 0.1f},
     {4.f, 0.f, 3.f, 8.f, 0.f, 6.f},
     {{{239272788u, 139264u, 65545u, 4278190080u, 0u},
       {250547743u, 0u, 65536u, 1426063360u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u}}}},
    // Romani Ranch alien beam: scrolling outer layer and inner glow.
    {324,
     7,
     {1.0f, 1.0f, 4.0f, 1.0f, 2.0f, 2.0f},
     {-0.008333333333333333f, 0.0f, -0.016666666666666666f, 0.0f, 0.0f, 0.0f},
     {1.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.0f},
     {{{89130307u, 196608u, 65537u, 2724257279u, 0u},
       {250547807u, 0u, 65545u, 2724257279u, 0u},
       {236916709u, 0u, 8u, 4278205526u, 0u},
       {250547807u, 0u, 65536u, 889192448u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u}}}},
    {180,
     3,
     {2.0f, 2.0f, 2.0f, 2.0f, 0.0f, 0.0f},
     {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
     {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
     {{{239079139u, 393216u, 65537u, 2717941631u, 1u},
       {250547743u, 0u, 65536u, 2717941631u, 0u},
       {250547743u, 0u, 65536u, 889192448u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u}}}},
    // Mirror-shield beam, rotating halo and end glow.
    {60,
     7,
     {},
     {},
     {},
     {{{240127555u, 458752u, 65537u, 3118137343u, 0u},
       {250547807u, 0u, 65545u, 3118137343u, 1u},
       {250547743u, 0u, 65536u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u}}}},
    {90,
     7,
     {},
     {},
     {},
     {{{249564739u, 0u, 65537u, 3959422976u, 1u},
       {250547807u, 0u, 65538u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u}}}},
    {30,
     7,
     {},
     {},
     {},
     {{{249564739u, 0u, 65537u, 2181038080u, 1u},
       {250547807u, 0u, 65537u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u},
       {268374015u, 0u, 0u, 4294967295u, 0u}}}},
    // Syabom fairy bubble. Its UVs are static while the model matrix stretches and shears.
    {6,
     1,
     {1, 1},
     {},
     {},
     {{{238030384u, 0, 65537u, 4278190080u, 0},
       {236916463u, 32, 8, 4278190080u, 0},
       {268374015u, 0, 0, 4294967295u, 0},
       {268374015u, 0, 0, 4294967295u, 0},
       {268374015u, 0, 0, 4294967295u, 0},
       {268374015u, 0, 0, 4294967295u, 0}}}},
    // Goron pound: the wide rim and taller inner ring scroll independently.
    {96,
     7,
     {8, 1, 2, 4, 3, -2},
     {0, 0, -2.f / 15, -4.f / 15, .2f, 4.f / 15},
     {},
     {{{53478213, 131072, 65537, 0xffffffff, 65536},
       {250547775, 0, 65537, 0xff000000, 1},
       {250547951, 0, 1, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0}}}},
    {96,
     7,
     {2, 1, 8, 2, 12, 1},
     {-1.f / 30, 0, 4.f / 30, -1.f / 30, 0, -2.f / 30},
     {},
     {{{55838019, 2236416, 589833, 0xff197fff, 65536},
       {250547951, 0, 65537, 0xff197fff, 1},
       {250547743, 0, 65536, 0xff000000, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0}}}},
    // Scarecrow's Song: a backdrop, an additive scroll, two translucent
    // scrolls and three rotating layers. Each mesh has a fixed normal scale.
    {90,
     0,
     {},
     {},
     {},
     {{{249564896, 0, 65538, 11678258, 0},
       {250547743, 0, 65536, 0xff000000, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0}}}},
    {90,
     3,
     {8, 2, -12, 4},
     {-1.f / 75, -1.f / 75, -1.f / 50, -1.f / 75},
     {},
     {{{54722627, 139264, 65537, 0, 65537},
       {250547727, 0, 65537, 0, 0},
       {250547743, 0, 65536, 0xff000000, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0}}}},
    {90,
     1,
     {6, 1},
     {-1.f / 25, 0},
     {},
     {{{235081443, 0, 65538, 12876, 0},
       {250547743, 0, 65536, 12876, 0},
       {250547743, 0, 65536, 0xff000000, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0}}}},
    {144,
     3,
     {1, 1, -1, -2},
     {0, -1.f / 75, 0, 1.f / 150},
     {},
     {{{4390979, 139264, 589833, 0, 0},
       {250547743, 0, 65536, 0, 0},
       {250547743, 0, 65536, 0xf2000000, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0}}}},
    // Romani Ranch UFO. The same image is sampled twice, once through a rotating UV matrix.
    {6, 3, {}, {}, {},
     {{{249564739, 0, 65537, 0xff000000, 1},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0},
       {268374015, 0, 0, 0xffffffff, 0}}}},
};

inline constexpr unsigned PoundRim = 10, PoundInner = 11, ScarecrowBackdrop = 12,
                          ScarecrowVeil = 14, RanchUfo = 16;

inline bool Scarecrow(unsigned kind) {
    return kind >= ScarecrowBackdrop && kind <= 15;
}

inline bool AlphaBlend(unsigned kind) {
    return kind == ScarecrowBackdrop || kind == ScarecrowVeil;
}

inline std::optional<unsigned> MeshIndex(unsigned kind, float normal_scale) {
    if (!Scarecrow(kind))
        return 0;
    // The normal decoder scale is constant per mesh, even when two layers
    // share their texture, origin and vertex count.
    constexpr std::array<std::pair<unsigned, float>, 7> meshes{{{12, .0078740204f},
                                                                {13, .0074944799f},
                                                                {14, .0076920800f},
                                                                {14, .0074407100f},
                                                                {15, .0073263999f},
                                                                {15, .0072296401f},
                                                                {15, .0071078599f}}};
    for (unsigned i = 0; i < meshes.size(); ++i)
        if (meshes[i].first == kind && std::abs(meshes[i].second - normal_scale) < 1e-7f)
            return i;
    return {};
}

inline bool PoundRing(unsigned kind) {
    return kind == PoundRim || kind == PoundInner;
}

inline bool Mirrored(unsigned kind) {
    return kind == 2 || kind == 3;
}

inline bool MirrorLight(unsigned kind) {
    return kind >= 6 && kind <= 8;
}

inline bool AnimatedColors(unsigned kind) {
    return Mirrored(kind) || (kind >= 4 && kind <= 8) || PoundRing(kind) || Scarecrow(kind);
}

inline unsigned Rows(unsigned kind) {
    return 2 * std::popcount(Patterns[kind].mask);
}

inline bool RotatingLight(unsigned kind) {
    return MirrorLight(kind) || kind == RanchUfo;
}

inline bool MirrorRotation(const Values& uv, unsigned row) {
    const auto& a = uv[row];
    const auto& b = uv[row + 1];
    for (float f : a)
        if (!std::isfinite(f))
            return false;
    for (float f : b)
        if (!std::isfinite(f))
            return false;
    return std::abs(a[0] * a[0] + a[1] * a[1] - 4) < .001f && std::abs(b[0] + a[1]) < 1e-5 &&
           std::abs(b[1] - a[0]) < 1e-5 && std::abs(a[2]) + std::abs(b[2]) < 1e-5 &&
           std::abs(a[3] - (1.f - .5f * (a[0] + a[1]))) < 1e-5 &&
           std::abs(b[3] - (1.f - .5f * (b[0] + b[1]))) < 1e-5;
}

inline bool MirrorUV(unsigned kind, const Values& uv) {
    if (!MirrorLight(kind))
        return false;
    for (const auto& row : uv)
        for (float f : row)
            if (!std::isfinite(f))
                return false;
    if (kind == 6) {
        if (!MirrorRotation(uv, 4))
            return false;
        for (unsigned r = 0; r < 4; ++r)
            for (unsigned c = 0; c < 3; ++c)
                if (std::abs(uv[r][c] - (c == r % 2 ? (r == 0   ? 3.f
                                                       : r == 2 ? 4.f
                                                                : 1.f)
                                                    : 0.f)) > 1e-5)
                    return false;
        return std::abs(uv[1][3]) + std::abs(uv[3][3]) < 1e-5;
    }
    if (!MirrorRotation(uv, 0) || !MirrorRotation(uv, 2))
        return false;
    if (std::abs(uv[0][0] - uv[2][0]) > 1e-5 || std::abs(uv[0][1] + uv[2][1]) > 1e-5)
        return false;
    return uv[4] == std::array<float, 4>{2, 0, 0, 0} && uv[5] == std::array<float, 4>{0, 2, 0, 0};
}

inline bool LightUV(unsigned kind, const Values& uv) {
    if (kind == RanchUfo)
        return MirrorRotation(uv, 0) && uv[2] == std::array<float, 4>{2, 0, 0, 0} &&
               uv[3] == std::array<float, 4>{0, 2, 0, 0};
    return MirrorUV(kind, uv);
}

inline std::optional<Values> LightUVHalf(unsigned kind, const Values& a, const Values& b) {
    if (!LightUV(kind, a) || !LightUV(kind, b))
        return {};
    Values out = b;
    const unsigned row = kind == 6 ? 4 : 0;
    const double old_angle = std::atan2(a[row + 1][0], a[row][0]);
    const double angle = std::atan2(b[row + 1][0], b[row][0]);
    const double delta = std::remainder(angle - old_angle, 2 * 3.141592653589793);
    // The UFO advances 2 degrees per native frame, the mirror shield 0.75.
    const double step_angle = 3.141592653589793 / (kind == RanchUfo ? 90 : 240);
    if (std::abs(delta) > .00001 && std::abs(delta - step_angle) > .0001)
        return {};
    const auto rotation = [&](unsigned r, double theta) {
        const float c = 2 * std::cos(theta), s = 2 * std::sin(theta);
        out[r] = {c, -s, 0, 1.f - .5f * (c - s)};
        out[r + 1] = {s, c, 0, 1.f - .5f * (s + c)};
    };
    rotation(row, angle - delta * .5);
    if (kind == RanchUfo)
        return out;
    if (kind != 6)
        rotation(2, -(angle - delta * .5));
    else
        for (unsigned r : {0u, 2u}) {
            const float period = r == 0 ? 3.f : 4.f, expected = r == 0 ? -.025f : 1.f / 30;
            float step = b[r][3] - a[r][3];
            step -= std::round(step / period) * period;
            if (std::abs(step) > 1e-6 && std::abs(step - expected) > 1e-5)
                return {};
            out[r][3] -= step * .5f;
        }
    return out;
}

inline std::optional<unsigned> Identify(unsigned vertices, unsigned mask, const Values& uv,
                                        const Tev& material) {
    for (unsigned k = 0; k < std::size(Patterns); ++k) {
        const auto& p = Patterns[k];
        if (vertices != p.vertices || mask != p.mask)
            continue;
        auto matched_material = material;
        if (Mirrored(k)) {
            // The beaver wake uses black with alpha 0x55 or 0xff in stage 1.
            if (material[1][3] == 0xff000000u)
                matched_material[1][3] = p.material[1][3];
        } else if (Scarecrow(k)) {
            matched_material[0][3] = p.material[0][3];
            if (mask) {
                if (material[0][3] != material[1][3])
                    continue;
                matched_material[1][3] = p.material[1][3];
            }
        } else if (PoundRing(k)) {
            const unsigned paired = k == PoundRim ? 2 : 1;
            if (material[0][3] != material[paired][3])
                continue;
            // The rim animates RGB, the inner ring animates alpha.
            const std::uint32_t fixed = k == PoundRim ? 0xff0000ffu : 0x00ffffffu;
            for (unsigned stage : {0u, paired})
                matched_material[stage][3] =
                    (material[stage][3] & fixed) | (p.material[stage][3] & ~fixed);
        } else if (AnimatedColors(k))
            for (unsigned stage = 0; stage < (k == 4   ? 4u
                                              : k == 5 ? 3u
                                              : k == 6 ? 2u
                                                       : 1u);
                 ++stage)
                matched_material[stage][3] = p.material[stage][3];
        if (matched_material != p.material)
            continue;
        if (RotatingLight(k)) {
            if (LightUV(k, uv))
                return k;
            continue;
        }
        bool valid = true;
        for (unsigned r = 0; r < Rows(k); ++r)
            for (unsigned c = 0; c < 4; ++c)
                valid &= std::isfinite(uv[r][c]) &&
                         (c == 3 || std::abs(uv[r][c] - (c == r % 2 ? p.basis[r] : 0.f)) < 1e-5);
        if (valid)
            return k;
    }
    return {};
}

using Colors = std::array<std::array<float, 4>, 6>;

struct Sample {
    Matrix model;
    Values uv;
    Colors colors{};
};

inline std::optional<Sample> Midpoint(unsigned kind, const Sample& old, const Sample& now) {
    if (kind >= std::size(Patterns))
        return {};
    const auto& p = Patterns[kind];
    Sample half = now;
    if (AnimatedColors(kind))
        for (unsigned stage = 0; stage < 6; ++stage)
            for (unsigned c = 0; c < 4; ++c) {
                const auto a = old.colors[stage][c], b = now.colors[stage][c];
                if (!std::isfinite(a) || !std::isfinite(b) || a < 0 || a > 1 || b < 0 || b > 1)
                    return {};
                half.colors[stage][c] = (a + b) * .5f;
            }
    if (RotatingLight(kind)) {
        const auto uv = LightUVHalf(kind, old.uv, now.uv);
        if (!uv)
            return {};
        half.uv = *uv;
    }
    bool moving = true, stationary = true;
    for (unsigned r = 0; r < (RotatingLight(kind) ? 0 : Rows(kind)); ++r) {
        for (unsigned c = 0; c < 4; ++c)
            if (!std::isfinite(old.uv[r][c]) || !std::isfinite(now.uv[r][c]) ||
                (c < 3 && (std::abs(old.uv[r][c] - (c == r % 2 ? p.basis[r] : 0.f)) > 1e-5 ||
                           std::abs(now.uv[r][c] - (c == r % 2 ? p.basis[r] : 0.f)) > 1e-5)))
                return {};
        float step = now.uv[r][3] - old.uv[r][3];
        if (p.period[r])
            step -= std::round(step / p.period[r]) * p.period[r];
        // The rim's vertical scroll eases to a stop over its 15-frame sweep.
        if (kind == PoundRim && r == 1)
            moving &= step >= -.11f && step <= 1e-6f;
        else if (kind == ScarecrowVeil && r == 1)
            moving &= std::abs(step) <= .02f;
        else
            moving &= std::abs(step - p.step[r]) < 1e-5;
        stationary &= std::abs(step) < 1e-6;
        half.uv[r][3] = now.uv[r][3] - step * .5f;
    }
    if (!moving && !stationary)
        return {};
    const auto ai = LinkPoseMath::Inverse(old.model), bi = LinkPoseMath::Inverse(now.model);
    if (!ai || !bi)
        return {};
    double distance = 0;
    for (unsigned r = 0; r < 3; ++r)
        distance += std::pow(now.model[r][3] - old.model[r][3], 2);
    // The arrival cutscene sweeps the UFO up to 189 units in one update.
    const double max_step = kind == RanchUfo ? 208 : 32;
    if (distance > max_step * max_step)
        return {};
    // Reject scale resets, flips and unrelated instances, in both directions.
    for (const auto& relative :
         {LinkPoseMath::Multiply(*ai, now.model), LinkPoseMath::Multiply(*bi, old.model)}) {
        double change = 0;
        for (unsigned r = 0; r < 3; ++r)
            for (unsigned c = 0; c < 3; ++c)
                change += std::pow(relative[r][c] - (r == c ? 1. : 0.), 2);
        if (!std::isfinite(change) || change > (Mirrored(kind) ? 7.2 : .5))
            return {};
    }

    auto old_basis = old.model, new_basis = now.model;
    // Both beaver wake meshes are mirrored. Remove that fixed reflection
    // before quaternion interpolation and restore it afterwards.
    if (Mirrored(kind))
        for (unsigned r = 0; r < 3; ++r) {
            old_basis[r][2] *= -1;
            new_basis[r][2] *= -1;
        }
    if (const auto rigid = LinkPoseMath::Half(old_basis, new_basis)) {
        half.model = *rigid;
        if (Mirrored(kind))
            for (unsigned r = 0; r < 3; ++r)
                half.model[r][2] *= -1;
    } else {
        if (Mirrored(kind))
            return {};
        // The view-facing flame may carry nonuniform scale/shear. Only the
        // bounded, verified material above can take this affine fallback.
        for (unsigned r = 0; r < 3; ++r)
            for (unsigned c = 0; c < 4; ++c)
                half.model[r][c] = (old.model[r][c] + now.model[r][c]) * .5;
        if (!LinkPoseMath::Inverse(half.model))
            return {};
    }
    return half;
}

class History {
public:
    using Key = std::array<std::uint32_t, 6>; // active textures, generation, kind, mesh index
private:
    struct Current {
        Sample native;
        std::optional<Sample> half;
    };

    struct Entry {
        std::uint64_t frame{};
        std::vector<Sample> previous;
        std::vector<Current> current;
        std::vector<bool> used;
    };

    std::map<Key, Entry> entries;

public:
    void Reset() {
        entries.clear();
    }

    std::optional<Sample> Apply(std::uint64_t frame, const Key& key, const Sample& value) {
        if (key[4] >= std::size(Patterns) || !LinkPoseMath::Inverse(value.model))
            return {};
        for (auto it = entries.begin(); it != entries.end();)
            if (it->second.frame > frame || frame - it->second.frame > 1)
                it = entries.erase(it);
            else
                ++it;
        auto it = entries.find(key);
        if (it == entries.end()) {
            if (entries.size() >= 32)
                return {};
            it = entries.emplace(key, Entry{}).first;
        }
        auto& e = it->second;
        if (e.frame != frame) {
            e.previous.clear();
            if (e.frame + 1 == frame)
                for (const auto& v : e.current)
                    e.previous.push_back(v.native);
            e.current.clear();
            e.used.assign(e.previous.size(), false);
            e.frame = frame;
        }
        for (const auto& v : e.current)
            if (LinkPoseMath::Near(value.model, v.native.model, 1e-6) && value.uv == v.native.uv &&
                value.colors == v.native.colors)
                return v.half;
        if (e.current.size() >= 32)
            return {};
        std::optional<unsigned> best;
        std::optional<Sample> half;
        double first = 1e30, second = 1e30;
        for (unsigned i = 0; i < e.previous.size(); ++i) {
            const auto candidate = Midpoint(key[4], e.previous[i], value);
            if (!candidate)
                continue;
            double score = 0;
            for (unsigned r = 0; r < 3; ++r)
                score += std::pow(value.model[r][3] - e.previous[i].model[r][3], 2);
            if (score < first) {
                second = first;
                first = score;
                best = i;
                half = candidate;
            } else if (score < second)
                second = score;
        }
        if (!best || e.used[*best] || second <= first * 1.5 + .01)
            half.reset();
        if (half)
            e.used[*best] = true;
        e.current.push_back({value, half});
        return half;
    }
};
}
