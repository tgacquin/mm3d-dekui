// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include "mm3d/third_person_aim.h"

namespace MM3D::AimReticle {
using ThirdPersonAim::U32;
using ThirdPersonAim::AimState;
using Frame = std::uint64_t;
constexpr U32 ReleasePC = 0x1ef118, ReleaseSVC = 0xfffb7b;
template<class Read>
bool Matches(Read read) {
    return read(ReleasePC) == 0xe59418e4u && read(ReleasePC + 4) == 0xe5810128u &&
           read(ReleasePC + 8) == 0xe58408e4u && read(ReleasePC + 12) == 0xe584012cu &&
           read(0x258520) == 0xed9f0a0fu && read(0x258528) == 0xeb0a7fabu &&
           read(0x258564) == 0x43160000u && read(0x57f88c) == 0xbecccccdU;
}

inline bool Pointer(U32 a) { return a >= 0x08000000 && a < 0x3fe00000 && !(a & 3); }
template<class M> float Float(M& m, U32 a) {
    return std::bit_cast<float>(m.Read(a).value_or(0x7fc00000u));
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
    if (phase < .25f) return peak * (4.f * phase);
    if (phase < .75f) return peak * (2.f - 4.f * phase);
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
    if (timer <= 15 || timer > 21) return 0.f;
    return DrawOffset(float(timer - 15) / 6.f);
}

// The native strokes peak near 212, while the translucent fill is near 132.
// Make the strokes opaque over bright scenery without filling in the ring.
constexpr unsigned char StrokeAlpha(unsigned char a) {
    if (a <= 140) return a;
    return static_cast<unsigned char>(std::min(255, 140 + ((a - 140) * 115 + 36) / 72));
}

template<class M> void LoadArt(M& m, U32 game) {
    if (ready.load()) return;
    const U32 gar = m.Read(game + 0x9598).value_or(0);
    if (!Pointer(gar) || m.Read(gar) != 0x02524147u) return;
    const U32 table = m.Read(gar + 0x14).value_or(~0u);
    if (table > 0x10000) return;
    const U32 offset = m.Read(gar + table + 4).value_or(~0u);
    if (offset > 0x100000) return;
    const U32 model = gar + offset;
    if (m.Read(model) != 0x20626d63 || m.Read(model + 4) != 0x1180 ||
        m.Read(model + 0x44) != 0x980 || m.Read(model + 0x504) != 0x14016758 ||
        m.Read(model + 0x50c) != 0x6e696f70 || m.Read(model + 0x514) != 0x6b72616d) return;
    for (unsigned y = 0; y < 32; ++y) {
        for (unsigned x = 0; x < 32; ++x) {
            unsigned i = ((y / 8) * 4 + x / 8) * 64;
            for (unsigned b = 0; b < 3; ++b)
                i += (((x >> b) & 1) + 2 * ((y >> b) & 1)) << (2 * b);
            const auto pair = m.Read(model + 0x980 + 2 * (i & ~1u));
            if (!pair) return;
            const auto a = static_cast<unsigned char>(*pair >> (16 * (i & 1)));
            for (unsigned row : {31 - y, 32 + y})
                alpha[row * Size + x] = alpha[row * Size + 63 - x] = StrokeAlpha(a);
        }
    }
    ready.store(true);
}

struct Vec {
    float x, y, z;
    Vec operator+(Vec v) const { return {x+v.x, y+v.y, z+v.z}; }
    Vec operator-(Vec v) const { return {x-v.x, y-v.y, z-v.z}; }
    Vec operator*(float k) const { return {x*k, y*k, z*k}; }
    float Dot(Vec v) const { return x*v.x + y*v.y + z*v.z; }
    Vec Cross(Vec v) const { return {y*v.z-z*v.y, z*v.x-x*v.z, x*v.y-y*v.x}; }
    float Length() const { return std::sqrt(Dot(*this)); }
};
template<class M> Vec Position(M& m, U32 a) {
    return {Float(m,a), Float(m,a+4), Float(m,a+8)};
}

// All intersections are on the exact center ray. Never select a nearby actor
// by its center or steer toward an enemy outside the sight.
struct Ray {
    Vec eye, dir;
    float start, end;
    void Hit(float d) {
        if (d > start && d < end) end = d;
    }
    void Triangle(Vec a, Vec b, Vec c, bool one_sided = false) {
        const Vec ab = b-a, ac = c-a, p = dir.Cross(ac);
        const float det = ab.Dot(p);
        if (std::abs(det) < 1e-5f || (one_sided && det < 0)) return;
        const Vec t = eye-a;
        const float u = t.Dot(p)/det;
        if (u < 0 || u > 1) return;
        const Vec q = t.Cross(ab);
        const float v = dir.Dot(q)/det;
        if (v >= 0 && u+v <= 1) Hit(ac.Dot(q)/det);
    }
    void Sphere(Vec center, float radius) {
        if (!(radius > 0 && radius < 4096)) return;
        const Vec v = center-eye;
        const float d = v.Dot(dir);
        const float h = radius*radius - (v.Dot(v)-d*d);
        if (h >= 0) Hit(d-std::sqrt(h));
    }
    void Cylinder(Vec base, float radius, float height) {
        if (!(radius > 0 && radius < 4096 && height > 0 && height < 8192)) return;
        const Vec v = eye-base;
        const float a = dir.x*dir.x + dir.z*dir.z;
        const float b = v.x*dir.x + v.z*dir.z;
        const float h = b*b-a*(v.x*v.x + v.z*v.z - radius*radius);
        if (a > 0 && h >= 0) {
            const float d = (-b-std::sqrt(h))/a, y = v.y+d*dir.y;
            if (y >= 0 && y <= height) Hit(d);
        }
        if (dir.y != 0) {
            const float d = ((dir.y < 0 ? height : 0)-v.y)/dir.y;
            const Vec p = v+dir*d;
            if (p.x*p.x+p.z*p.z <= radius*radius) Hit(d);
        }
    }
    // MM3D's registered attack receivers, sampled before the next update
    // clears the lists. Include only active elements accepting player attacks.
    template<class M> void Receivers(M& m, U32 game, U32 player, U32 damage) {
        const U32 count = m.Read(game+0xc604).value_or(0);
        if (count > 60) return;
        for (U32 i = 0; i < count; ++i) {
            const U32 col = m.Read(game+0xc608+4*i).value_or(0);
            if (!Pointer(col)) continue;
            const U32 owner = m.Read(col).value_or(0);
            if (!Pointer(owner) || owner == player ||
                (m.Read(col+16).value_or(0) & 0x900) != 0x900) continue;
            const U32 kind = (m.Read(col+20).value_or(~0u) >> 8) & 255;
            const auto accepts = [&](U32 elem) {
                return (m.Read(elem+0x14).value_or(0) & 0x10000) &&
                       (m.Read(elem+8).value_or(0) & damage);
            };
            if (kind == 1 && accepts(col+24)) {
                Vec base = Position(m,col+0x4c);
                base.y += Float(m,col+0x48);
                Cylinder(base,Float(m,col+0x40),Float(m,col+0x44));
            } else if (kind == 0 || kind == 2) {
                const U32 n = m.Read(col+24).value_or(0), list = m.Read(col+28).value_or(0);
                if (!Pointer(list) || n > 128) continue;
                for (U32 j = 0; j < n; ++j) {
                    const U32 e = list + j*(kind == 0 ? 0x50 : 0x5c);
                    if (!accepts(e)) continue;
                    if (kind == 0) Sphere(Position(m,e+0x38),Float(m,e+0x44));
                    else Triangle(Position(m,e+0x28),Position(m,e+0x34),Position(m,e+0x40));
                }
            }
        }
    }
    // Read the static collision mesh only on release. Dynamic obstacles still
    // participate in the game's normal projectile collision checks in flight.
    template<class M> void Scene(M& m, U32 game) {
        const U32 mesh = m.Read(game+0xab0).value_or(0);
        if (!Pointer(mesh)) return;
        const U32 count = m.Read(mesh+16).value_or(0) & 65535;
        const U32 nv = m.Read(mesh+12).value_or(0) >> 16;
        const U32 verts = m.Read(mesh+24).value_or(0), polys = m.Read(mesh+28).value_or(0);
        if (!Pointer(verts) || !Pointer(polys) || nv > 8192) return;
        const auto vertex = [&](U32 i) -> Vec {
            const U32 addr = verts+6*i;
            const auto a = m.Read(addr & ~3u), b = m.Read((addr & ~3u)+4);
            if (!a || !b) return {NAN,NAN,NAN};
            const auto xyz = (std::uint64_t(*b) << 32 | *a) >> ((addr & 2)*8);
            return {float(std::int16_t(xyz)),float(std::int16_t(xyz>>16)),float(std::int16_t(xyz>>32))};
        };
        for (U32 i = 0; i < count; ++i) {
            const U32 at = polys+20*i;
            const U32 first = m.Read(at).value_or(~0u);
            if (first & 0x80000000u) continue; // ignore projectiles
            const U32 pair = m.Read(at+4).value_or(~0u);
            const U32 a = (first>>16)&8191, b = pair&8191, c = (pair>>16)&8191;
            if (a<nv && b<nv && c<nv) Triangle(vertex(a),vertex(b),vertex(c),true);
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

    template<class M> bool MatchesProjectile(M& m, U32 player, U32 held) const {
        if (!Pointer(held) || m.Read(held+0x128) != player ||
            (m.Read(held).value_or(0)&0xffffff) != 0x07000f || m.Read(held+0x524) != 0x25818c)
            return false;
        const U32 type = m.Read(held+28).value_or(~0u) & 65535;
        return (aim == AimState::Bow && type <= 5) || (aim == AimState::Bubble && type == 7);
    }

    template<class M> void Observe(M& m, U32 game, Frame now, std::int64_t time_us = -1) {
        projectile = 0;
        frame = now;
        const bool visible = Sample(m,game,time_us);
        if (!visible) drawn_since_us = -1;
        visible_frame.store(visible ? now : Hidden);
    }
    template<class M> bool Sample(M& m, U32 game, std::int64_t time_us) {
        if (!ThirdPersonAim::enabled.load() || !Pointer(game)) return false;
        const U32 player = m.Read(game+0x20dc).value_or(0);
        if (!Pointer(player)) return false;
        // Cache the human pointer for use across forms.
        if (!ready.load() && (m.Read(player+0x1fc).value_or(0) >> 24) == 4)
            LoadArt(m,game);
        const auto current = ThirdPersonAim::Current(m,game,player);
        if (aim != current) drawn_since_us = -1;
        aim = current;
        if (aim == AimState::None || aim == AimState::Hookshot ||
            aim == AimState::ThrowingFins) return false;
        const U32 cam = m.Read(0x656b5c).value_or(0);
        if (cam != game+0x1f8 || m.Read(cam+8) != 400 || m.Read(cam+16) != 240) return false;
        const Vec eye = Position(m,cam+0x28), forward = Position(m,cam+0x34)-eye;
        const float len = forward.Length();
        if (!(len > .01f && len < 2000)) return false;

        if (aim == AimState::RaisingFins || aim == AimState::HoldingFins) {
            // The native throw spawns two returning fins using the player's pose.
            Animate(aim == AimState::HoldingFins, RelaxedOffset, time_us);
            return true;
        }
        const U32 held = m.Read(player+ThirdPersonAim::HeldActor).value_or(~0u);
        if (!held) {
            Animate(false, RelaxedOffset, time_us);
            return true;
        }
        if (m.Read(player+0x12c) != held || !MatchesProjectile(m,player,held)) return false;
        const Vec dir = forward*(1.f/len);
        const float start = (Position(m,player+0x24)-eye).Dot(dir);
        if (!(start > -100 && start < 2000)) return false;
        // Bubbles live for 52 ticks and launch at up to 80 units/tick.
        // Use the range only to bound the ray. Charge and spread stay native.
        const bool bubble = aim == AimState::Bubble;
        // Only scene 0x36 doubles the normal arrow lifetime.
        const bool extended = (m.Read(game+0x148).value_or(0)&65535) == 0x36;
        lifetime = bubble ? 52 : (extended ? 48 : 24);
        ray = {eye,dir,std::max(0.f,start),start+(bubble ? 80.f : 150.f)*(lifetime-1)};
        ray.Receivers(m,game,player,m.Read(held+0x458).value_or(0));
        if (bubble) {
            // The native release check at 0x258288 discards bubbles below 14.
            constexpr float ready_charge = 14.f;
            const float charge = Float(m, held+0x2ec);
            const float progress = std::isfinite(charge) ? std::clamp(charge / ready_charge, 0.f, 1.f) : 0.f;
            Animate(progress >= 1.f, DrawOffset(1.f - progress), time_us);
        } else {
            const U32 timer = m.Read(player+0x11e2c).value_or(0) & 0xffff;
            Animate(timer == 15, BracketOffset(timer), time_us);
        }
        projectile = held;
        return true;
    }

    void Animate(bool drawn, float offset, std::int64_t time_us) {
        if (drawn) {
            if (drawn_since_us < 0 || time_us < drawn_since_us) drawn_since_us = time_us;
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
        const float straight = float(lifetime)-11.f;
        float y = height;
        for (int i = 0; i < 3; ++i) {
            const float fall = std::clamp(std::hypot(horizontal,y)/150.f-straight,0.f,10.f);
            const float n = std::floor(fall);
            y = height + (.4f*2/3)*(n+1)*(fall-.5f*n);
        }
        return y;
    }

    template<class M> void Release(M& m, U32 game, U32 player, U32 held, Frame now) {
        if (!projectile || held != projectile) return;
        projectile = 0;
        drawn_since_us = -1;
        if (!ThirdPersonAim::enabled.load() || now-frame > 2 || !Pointer(game) || !Pointer(player) ||
            ThirdPersonAim::Current(m,game,player) != aim || !MatchesProjectile(m,player,held)) {
            visible_frame.store(Hidden);
            return;
        }
        brackets.store(Brackets{});
        const Vec origin = Position(m,held+0x24);
        const Vec from_eye = origin-ray.eye;
        if (!(from_eye.Length() < 2100)) return;
        ray.Scene(m,game);
        const Vec shot = ray.eye+ray.dir*ray.end-origin;
        const float along = shot.Dot(ray.dir);
        if (!(along > 0 && along > .5f*shot.Length())) return;
        const float horizontal = std::hypot(shot.x,shot.z);
        const float y = aim == AimState::Bow ? ArrowHeight(horizontal,shot.y) : shot.y;
        constexpr float units = 65536.f / 6.28318530718f;
        const auto angle = [](float v) { return std::uint16_t(std::lround(v*units)); };
        const U32 rot = U32(angle(std::atan2(shot.x,shot.z)))<<16 | angle(-std::atan2(y,horizontal));
        // Only the held projectile's launch rotation. Leave the spawn point,
        // player pose, projectile physics and hit detection to the game.
        m.Write(held+0x30,rot);
    }
};
} // namespace MM3D::AimReticle
