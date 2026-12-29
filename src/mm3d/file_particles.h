// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>

namespace MM3D::FileParticles {

constexpr unsigned MaxParticles = 64;
constexpr float UVTag = 96.f;
using Color = std::array<float, 3>;
inline constexpr std::array<Color, 3> Palette{
    {{.9f, 1.f, .65f}, {.68f, 1.f, .8f}, {1.f, .92f, .65f}}};

struct Settings {
    bool enabled = true;
    int density = 24;
    float glow = .7f, light_strength = .35f, light_radius = 1, size = 1, speed = 1, spin = 1;
    bool variations = true;
    bool custom_color = false;
    Color color = Palette[0];
    float opacity = 1.f;

    bool Visible() const {
        return enabled && density > 0 && opacity > 0;
    }

    bool operator==(const Settings&) const = default;
};

inline constexpr Settings SecondaryDefaults{.enabled = false,
                                            .density = 18,
                                            .glow = .65f,
                                            .light_strength = .13f,
                                            .light_radius = .9f,
                                            .size = .46f,
                                            .speed = .5f,
                                            .spin = .75f,
                                            .custom_color = true,
                                            .color = {.36f, .12f, .56f}};
using Layers = std::array<Settings, 2>;
inline std::mutex mutex;
inline Layers options{Settings{}, SecondaryDefaults};

inline void Apply(const Layers& layers) {
    std::scoped_lock lock(mutex);
    options = layers;
}

inline Layers Get() {
    std::scoped_lock lock(mutex);
    return options;
}

inline float Random(unsigned seed) {
    std::uint32_t x = seed + 0x9e3779b9u;
    x = (x ^ (x >> 16)) * 0x85ebca6bu;
    x = (x ^ (x >> 13)) * 0xc2b2ae35u;
    x ^= x >> 16;
    return float(x & 0xffffff) / 16777216.f;
}

inline float Smooth(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3 - 2 * x);
}

inline std::array<Color, 3> CustomPalette(const Color& base) {
    std::array<Color, 3> colors{base, base, base};
    for (unsigned i = 0; i < base.size(); ++i) {
        // Mix a little of the neighboring channel in opposite directions for
        // each side of the palette. Gray picks stay neutral through both mixes.
        const float tint = std::lerp(base[i], base[(i + 1) % 3], .18f);
        const float shade = std::lerp(base[i], base[(i + 2) % 3], .18f);
        colors[1][i] = std::lerp(tint, 1.f, .14f);
        colors[2][i] = shade * .84f;
    }
    return colors;
}

struct Animation {
    double drift{}, spin{};
    std::int64_t last = -1;

    void Update(const Settings& s, std::int64_t us) {
        const double dt = last >= 0 ? std::clamp((us - last) * 1e-6, 0., .05) : 0;
        last = us;
        drift += dt * s.speed;
        spin += dt * s.spin;
    }

    // Layout coordinates and independent life cycles from SariaUI file select.
    template <class Regions, class Style>
    void Prepare(Regions& regions, Style& style, const Settings& s, float width,
                 unsigned seed = 0) const {
        const int count = s.Visible() ? std::clamp(s.density, 0, int(MaxParticles)) : 0;
        style.meter = {float(count), width, s.glow, s.light_strength};
        style.softness = {s.light_radius, float(s.variations), float(std::fmod(spin, 65536.)), 0};
        const auto colors = s.custom_color ? CustomPalette(s.color) : Palette;
        for (unsigned i = 0; i < colors.size(); ++i) {
            const auto& rgb = colors[i];
            style.colors[i] = {rgb[0], rgb[1], rgb[2], 1.f};
        }
        for (int slot = 0; slot < count; ++slot) {
            const unsigned i = seed + slot;
            const float phase =
                float(std::fmod(drift / (20 + Random(i * 7 + 2) * 20) + Random(i * 7 + 1), 1.));
            const float x = Random(i * 7 + 3) * width +
                            9 * float(std::sin(drift * .22 + Random(i * 7 + 4) * 6.2831853));
            const float y = 258 - 276 * phase + 3 * float(std::sin(drift * .37 + i));
            const float life =
                float(std::fmod(drift / (5 + Random(i * 13 + 71) * 6) + Random(i * 13 + 72), 1.));
            const float fade = Smooth(phase / .13f) * Smooth((1 - phase) / .17f) *
                               Smooth((life - .08f) / .22f) * Smooth((.92f - life) / .22f);
            regions[slot] = {x, y, 3.2f * s.size * (.7f + Random(i * 7 + 5)),
                             s.opacity * fade * (.45f + .3f * Random(i * 7 + 6))};
        }
    }
};
}
