// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include "mm3d/third_person_aim.h"
#include "mm3d/guest_layout.h"

namespace MM3D::AimReticle {

using ThirdPersonAim::AimState;
using ThirdPersonAim::AimUse;
using ThirdPersonAim::U32;
using Frame = std::uint64_t;
constexpr U32 ReleasePC = 0x1ef118, ReleaseSVC = 0xfffb7b;
template <class Read>
bool Matches(Read read) {
    return read(ReleasePC) == 0xe59418e4u && read(ReleasePC + 4) == 0xe5810128u &&
           read(ReleasePC + 8) == 0xe58408e4u && read(ReleasePC + 12) == 0xe584012cu &&
           read(0x258520) == 0xed9f0a0fu && read(0x258528) == 0xeb0a7fabu &&
           read(0x258564) == 0x43160000u && read(0x57f88c) == 0xbecccccdU;
}

inline bool Pointer(U32 address) {
    return address >= 0x08000000 && address < 0x3fe00000 && !(address & 3);
}
template <class Memory>
float Float(Memory& memory, U32 address) {
    return std::bit_cast<float>(memory.Read(address).value_or(0x7fc00000u));
}

// The bow, bubbles and fins share the native human pointer_marker LA8 mask.
constexpr unsigned Size = 64;
inline std::array<unsigned char, Size * Size> alpha{};
inline std::atomic<bool> ready{false};
constexpr Frame Hidden = ~Frame{};
inline std::atomic<Frame> visible_frame{Hidden};
constexpr float RelaxedOffset = .35f;
struct Brackets {
    float offset = RelaxedOffset;
    float angle = 0.f;
};

inline std::atomic<Brackets> brackets{Brackets{}};

// pointer_modelT.cmab rotates the Hookshot marker through 0, +10, -10, 0
// degrees at keys 0, 15, 45, 60. The game advances two keys per 30 Hz tick.
constexpr float FullDrawAngle(std::int64_t elapsed_us) {
    constexpr float peak = .17453292f;
    const float phase = float(elapsed_us % 1'000'000) / 1'000'000.f;
    if (phase < .25f)
        return peak * (4.f * phase);
    if (phase < .75f)
        return peak * (2.f - 4.f * phase);
    return peak * (4.f * phase - 4.f);
}

// Keep the fade on the presentation side. Reversing aim midway retraces
// the same curve without delaying the shot or restarting at either end.
struct Fade {
    float progress{};

    unsigned char Update(bool visible, float seconds) {
        const float step = visible ? seconds / .080f : -seconds / .100f;
        progress = std::clamp(progress + step, 0.f, 1.f);
        const float opacity = progress * progress * (3.f - 2.f * progress);
        return static_cast<unsigned char>(255.f * opacity + .5f);
    }
};

// The bow draw counts down from 21 to 15 at 0x1e422c, then holds at 15.
// Ease the arcs toward the center in sync with the draw, even when paused.
constexpr float DrawOffset(float remaining) {
    return RelaxedOffset * remaining * remaining * (3.f - 2.f * remaining);
}

constexpr float BracketOffset(U32 timer) {
    if (timer <= 15 || timer > 21)
        return 0.f;
    return DrawOffset(float(timer - 15) / 6.f);
}

// The native strokes peak near 212, while the translucent fill is near 132.
// Make the strokes opaque over bright scenery without filling in the ring.
constexpr unsigned char StrokeAlpha(unsigned char a) {
    if (a <= 140)
        return a;
    return static_cast<unsigned char>(std::min(255, 140 + ((a - 140) * 115 + 36) / 72));
}

template <class Memory>
void LoadArt(Memory& memory, U32 game) {
    if (ready.load())
        return;
    const U32 archive = memory.Read(game + 0x9598).value_or(0);
    if (!Pointer(archive) || memory.Read(archive) != 0x02524147u)
        return;
    const U32 table = memory.Read(archive + 0x14).value_or(~0u);
    if (table > 0x10000)
        return;
    const U32 offset = memory.Read(archive + table + 4).value_or(~0u);
    if (offset > 0x100000)
        return;
    const U32 model = archive + offset;
    if (memory.Read(model) != 0x20626d63 || memory.Read(model + 4) != 0x1180 ||
        memory.Read(model + 0x44) != 0x980 || memory.Read(model + 0x504) != 0x14016758 ||
        memory.Read(model + 0x50c) != 0x6e696f70 || memory.Read(model + 0x514) != 0x6b72616d)
        return;
    for (unsigned y = 0; y < 32; ++y) {
        for (unsigned x = 0; x < 32; ++x) {
            unsigned texel_index = ((y / 8) * 4 + x / 8) * 64;
            for (unsigned bit = 0; bit < 3; ++bit)
                texel_index += (((x >> bit) & 1) + 2 * ((y >> bit) & 1)) << (2 * bit);
            const auto texel_pair = memory.Read(model + 0x980 + 2 * (texel_index & ~1u));
            if (!texel_pair)
                return;
            const auto opacity =
                static_cast<unsigned char>(*texel_pair >> (16 * (texel_index & 1)));
            for (unsigned row : {31 - y, 32 + y})
                alpha[row * Size + x] = alpha[row * Size + 63 - x] = StrokeAlpha(opacity);
        }
    }
    ready.store(true);
}

struct Vec {
    float x, y, z;
    Vec operator+(Vec v) const {
        return {x + v.x, y + v.y, z + v.z};
    }
    Vec operator-(Vec v) const {
        return {x - v.x, y - v.y, z - v.z};
    }
    Vec operator*(float k) const {
        return {x * k, y * k, z * k};
    }
    float Dot(Vec v) const {
        return x * v.x + y * v.y + z * v.z;
    }
    Vec Cross(Vec v) const {
        return {y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x};
    }
    float Length() const {
        return std::sqrt(Dot(*this));
    }
};

template <class Memory>
Vec Position(Memory& memory, U32 address) {
    return {Float(memory, address), Float(memory, address + 4), Float(memory, address + 8)};
}

// All intersections are on the exact center ray. Never select a nearby actor
// by its center or steer toward an enemy outside the sight.
struct Ray {
    Vec eye, dir;
    float start, end;
    void Hit(float d) {
        if (d > start && d < end)
            end = d;
    }

    void Triangle(Vec a, Vec b, Vec c, bool one_sided = false) {
        const Vec ab = b - a, ac = c - a, p = dir.Cross(ac);
        const float det = ab.Dot(p);
        if (std::abs(det) < 1e-5f || (one_sided && det < 0))
            return;
        const Vec t = eye - a;
        const float u = t.Dot(p) / det;
        if (u < 0 || u > 1)
            return;
        const Vec q = t.Cross(ab);
        const float v = dir.Dot(q) / det;
        if (v >= 0 && u + v <= 1)
            Hit(ac.Dot(q) / det);
    }

    void Sphere(Vec center, float radius) {
        if (!(radius > 0 && radius < 4096))
            return;
        const Vec v = center - eye;
        const float d = v.Dot(dir);
        const float h = radius * radius - (v.Dot(v) - d * d);
        if (h >= 0)
            Hit(d - std::sqrt(h));
    }

    void Cylinder(Vec base, float radius, float height) {
        if (!(radius > 0 && radius < 4096 && height > 0 && height < 8192))
            return;
        const Vec v = eye - base;
        const float a = dir.x * dir.x + dir.z * dir.z;
        const float b = v.x * dir.x + v.z * dir.z;
        const float h = b * b - a * (v.x * v.x + v.z * v.z - radius * radius);
        if (a > 0 && h >= 0) {
            const float d = (-b - std::sqrt(h)) / a, y = v.y + d * dir.y;
            if (y >= 0 && y <= height)
                Hit(d);
        }
        if (dir.y != 0) {
            const float d = ((dir.y < 0 ? height : 0) - v.y) / dir.y;
            const Vec p = v + dir * d;
            if (p.x * p.x + p.z * p.z <= radius * radius)
                Hit(d);
        }
    }

    // MM3D's registered attack receivers, sampled before the next update
    // clears the lists. Include only active elements accepting player attacks.
    template <class Memory>
    void Receivers(Memory& memory, U32 game, U32 player, U32 damage_mask) {
        const U32 collider_count = memory.Read(game + 0xc604).value_or(0);
        if (collider_count > 60)
            return;
        for (U32 i = 0; i < collider_count; ++i) {
            const U32 collider = memory.Read(game + 0xc608 + 4 * i).value_or(0);
            if (!Pointer(collider))
                continue;
            const U32 owner = memory.Read(collider).value_or(0);
            if (!Pointer(owner) || owner == player ||
                (memory.Read(collider + 16).value_or(0) & 0x900) != 0x900)
                continue;
            const U32 collider_type = (memory.Read(collider + 20).value_or(~0u) >> 8) & 255;
            const auto accepts = [&](U32 element_address) {
                return (memory.Read(element_address + 0x14).value_or(0) & 0x10000) &&
                       (memory.Read(element_address + 8).value_or(0) & damage_mask);
            };
            if (collider_type == 1 && accepts(collider + 24)) {
                Vec base = Position(memory, collider + 0x4c);
                base.y += Float(memory, collider + 0x48);
                Cylinder(base, Float(memory, collider + 0x40), Float(memory, collider + 0x44));
            } else if (collider_type == 0 || collider_type == 2) {
                const U32 element_count = memory.Read(collider + 24).value_or(0),
                          elements = memory.Read(collider + 28).value_or(0);
                if (!Pointer(elements) || element_count > 128)
                    continue;
                for (U32 j = 0; j < element_count; ++j) {
                    const U32 element = elements + j * (collider_type == 0 ? 0x50 : 0x5c);
                    if (!accepts(element))
                        continue;
                    if (collider_type == 0)
                        Sphere(Position(memory, element + 0x38), Float(memory, element + 0x44));
                    else
                        Triangle(Position(memory, element + 0x28), Position(memory, element + 0x34),
                                 Position(memory, element + 0x40));
                }
            }
        }
    }

    // Read the static collision mesh only on release. Dynamic obstacles still
    // participate in the game's normal projectile collision checks in flight.
    template <class Memory>
    void Scene(Memory& memory, U32 game) {
        const U32 mesh = memory.Read(game + 0xab0).value_or(0);
        if (!Pointer(mesh))
            return;
        const U32 polygon_count = memory.Read(mesh + 16).value_or(0) & 65535;
        const U32 vertex_count = memory.Read(mesh + 12).value_or(0) >> 16;
        const U32 vertices = memory.Read(mesh + 24).value_or(0),
                  polygons = memory.Read(mesh + 28).value_or(0);
        if (!Pointer(vertices) || !Pointer(polygons) || vertex_count > 8192)
            return;
        const auto vertex = [&](U32 i) -> Vec {
            // A vertex packs three 16-bit coordinates across two aligned words.
            const U32 address = vertices + 6 * i;
            const auto a = memory.Read(address & ~3u), b = memory.Read((address & ~3u) + 4);
            if (!a || !b)
                return {NAN, NAN, NAN};
            const auto xyz = (std::uint64_t(*b) << 32 | *a) >> ((address & 2) * 8);
            return {float(std::int16_t(xyz)), float(std::int16_t(xyz >> 16)),
                    float(std::int16_t(xyz >> 32))};
        };
        for (U32 i = 0; i < polygon_count; ++i) {
            const U32 polygon = polygons + 20 * i;
            const U32 first = memory.Read(polygon).value_or(~0u);
            if (first & 0x80000000u)
                continue; // ignore projectiles
            const U32 index_pair = memory.Read(polygon + 4).value_or(~0u);
            const U32 a = (first >> 16) & 8191, b = index_pair & 8191,
                      c = (index_pair >> 16) & 8191;
            if (a < vertex_count && b < vertex_count && c < vertex_count)
                Triangle(vertex(a), vertex(b), vertex(c), true);
        }
    }
};

// Once per draw, use the displayed top camera. FOV, aspect and zoom affect
// the edges of the view but leave its center ray unchanged.
struct Sight {
    U32 projectile{};
    Frame frame{};
    Ray ray{};
    U32 lifetime{};
    AimState aim{};
    std::int64_t drawn_since_us = -1;

    template <class Memory>
    bool MatchesProjectile(Memory& memory, U32 player, U32 held) const {
        if (!Pointer(held) || memory.Read(held + ActorField::Parent) != player ||
            (memory.Read(held).value_or(0) & 0xffffff) != 0x07000f ||
            memory.Read(held + 0x524) != 0x25818c)
            return false;
        const U32 type = memory.Read(held + 28).value_or(~0u) & 65535;
        return (aim == AimState::Bow && type <= 5) || (aim == AimState::Bubble && type == 7);
    }

    template <class Memory>
    void Observe(Memory& memory, U32 game, Frame now, std::int64_t time_us = -1) {
        projectile = 0;
        frame = now;
        const bool visible = Sample(memory, game, time_us);
        if (!visible)
            drawn_since_us = -1;
        visible_frame.store(visible ? now : Hidden);
    }

    template <class Memory>
    bool Sample(Memory& memory, U32 game, std::int64_t time_us) {
        if (!ThirdPersonAim::enabled.load() || !Pointer(game))
            return false;
        const U32 player = memory.Read(game + PlayField::Player).value_or(0);
        if (!Pointer(player))
            return false;
        // Cache the human pointer for use across forms.
        if (!ready.load() && (memory.Read(player + LinkField::ItemAndForm).value_or(0) >>
                              LinkField::FormShift) == LinkForm::Human)
            LoadArt(memory, game);
        const auto current = ThirdPersonAim::Current(memory, game, player, AimUse::Reticle);
        if (aim != current)
            drawn_since_us = -1;
        aim = current;
        if (aim == AimState::None || aim == AimState::Hookshot || aim == AimState::ThrowingFins)
            return false;
        const U32 camera = memory.Read(GuestAddress::ViewPointer).value_or(0);
        if (camera != game + PlayField::View || memory.Read(camera + 8) != 400 ||
            memory.Read(camera + 16) != 240)
            return false;
        const Vec eye = Position(memory, camera + ViewField::Eye),
                  forward = Position(memory, camera + ViewField::At) - eye;
        const float forward_length = forward.Length();
        if (!(forward_length > .01f && forward_length < 2000))
            return false;

        if (aim == AimState::RaisingFins || aim == AimState::HoldingFins) {
            // The native throw spawns two returning fins using the player's pose.
            Animate(aim == AimState::HoldingFins, RelaxedOffset, time_us);
            return true;
        }
        const U32 held = memory.Read(player + LinkField::HeldActor).value_or(~0u);
        if (!held) {
            Animate(false, RelaxedOffset, time_us);
            return true;
        }
        if (memory.Read(player + LinkField::ChildActor) != held ||
            !MatchesProjectile(memory, player, held))
            return false;
        const Vec direction = forward * (1.f / forward_length);
        const float player_depth =
            (Position(memory, player + LinkField::Position) - eye).Dot(direction);
        if (!(player_depth > -100 && player_depth < 2000))
            return false;
        // Bubbles live for 52 ticks and launch at up to 80 units/tick.
        // Use the range only to bound the ray. Charge and spread stay native.
        const bool bubble = aim == AimState::Bubble;
        // Only scene 0x36 doubles the normal arrow lifetime.
        const bool extended_range =
            (memory.Read(game + PlayField::SceneWord).value_or(0) & 65535) == 0x36;
        lifetime = bubble ? 52 : (extended_range ? 48 : 24);
        ray = {eye, direction, std::max(0.f, player_depth),
               player_depth + (bubble ? 80.f : 150.f) * (lifetime - 1)};
        ray.Receivers(memory, game, player, memory.Read(held + 0x458).value_or(0));
        if (bubble) {
            // The native release check at 0x258288 discards bubbles below 14.
            constexpr float ready_charge = 14.f;
            const float charge = Float(memory, held + 0x2ec);
            const float progress =
                std::isfinite(charge) ? std::clamp(charge / ready_charge, 0.f, 1.f) : 0.f;
            Animate(progress >= 1.f, DrawOffset(1.f - progress), time_us);
        } else {
            const U32 draw_timer = memory.Read(player + LinkField::DrawTimerWord).value_or(0) & 0xffff;
            Animate(draw_timer == 15, BracketOffset(draw_timer), time_us);
        }
        projectile = held;
        return true;
    }

    void Animate(bool drawn, float offset, std::int64_t time_us) {
        if (drawn) {
            if (drawn_since_us < 0 || time_us < drawn_since_us)
                drawn_since_us = time_us;
            const auto elapsed = time_us - drawn_since_us;
            // Fins have no draw timer. Ease in on each ready pose without
            // delaying the throw, then start rocking from a level angle.
            constexpr std::int64_t fin_slide_us = 120'000;
            const auto slide = aim == AimState::HoldingFins ? fin_slide_us : 0;
            if (elapsed < slide)
                brackets.store({DrawOffset(1.f - float(elapsed) / float(slide))});
            else
                brackets.store({0.f, FullDrawAngle(elapsed - slide)});
        } else {
            drawn_since_us = -1;
            brackets.store({offset});
        }
    }

    float ArrowHeight(float horizontal, float height) const {
        // En_Arrow launches at 150 units/tick. Gravity starts once the
        // decremented lifetime drops below 11. Correct for the discrete steps,
        // including a fractional final segment to the surface under the dot.
        const float straight_ticks = float(lifetime) - 11.f;
        float corrected_height = height;
        for (int i = 0; i < 3; ++i) {
            const float fall_ticks = std::clamp(
                std::hypot(horizontal, corrected_height) / 150.f - straight_ticks, 0.f, 10.f);
            const float whole_ticks = std::floor(fall_ticks);
            corrected_height =
                height + (.4f * 2 / 3) * (whole_ticks + 1) * (fall_ticks - .5f * whole_ticks);
        }
        return corrected_height;
    }

    template <class Memory>
    void Release(Memory& memory, U32 game, U32 player, U32 held, Frame now) {
        if (!projectile || held != projectile)
            return;
        projectile = 0;
        drawn_since_us = -1;
        if (!ThirdPersonAim::enabled.load() || now - frame > 2 || !Pointer(game) ||
            !Pointer(player) || ThirdPersonAim::Current(memory, game, player, AimUse::Reticle) != aim ||
            !MatchesProjectile(memory, player, held)) {
            visible_frame.store(Hidden);
            return;
        }
        brackets.store(Brackets{});
        const Vec origin = Position(memory, held + 0x24);
        const Vec from_eye = origin - ray.eye;
        if (!(from_eye.Length() < 2100))
            return;
        ray.Scene(memory, game);
        const Vec shot = ray.eye + ray.dir * ray.end - origin;
        const float forward_distance = shot.Dot(ray.dir);
        if (!(forward_distance > 0 && forward_distance > .5f * shot.Length()))
            return;
        const float horizontal = std::hypot(shot.x, shot.z);
        const float target_height = aim == AimState::Bow ? ArrowHeight(horizontal, shot.y) : shot.y;
        constexpr float units_per_radian = 65536.f / 6.28318530718f;
        const auto angle = [](float radians) {
            return std::uint16_t(std::lround(radians * units_per_radian));
        };
        const U32 launch_rotation = U32(angle(std::atan2(shot.x, shot.z))) << 16 |
                                    angle(-std::atan2(target_height, horizontal));
        // Only the held projectile's launch rotation. Leave the spawn point,
        // player pose, projectile physics and hit detection to the game.
        memory.Write(held + 0x30, launch_rotation);
    }
};
} // namespace MM3D::AimReticle
