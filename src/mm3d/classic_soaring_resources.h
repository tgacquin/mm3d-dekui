// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <numbers>
#include "mm3d/classic_soaring.h"
#include "mm3d/scene_resources.h"

namespace MM3D::ClassicSoaring {
namespace Detail {
using namespace ResourceBytes;

struct Point {
    float x, y, z;
};

// Pivot on the engraving tag. An extra 8 degrees left clears the raised
// wall at the waterfall end of the slab without moving its base.
constexpr Point Stone{-359, 345, 2802};
constexpr int TurnLeft = 8;
inline Point Turn(Point p) {
    constexpr float angle = TurnLeft * std::numbers::pi_v<float> / 180.f;
    const float c = std::cos(angle), s = std::sin(angle);
    return {c * p.x - s * p.z, p.y, s * p.x + c * p.z};
}
inline Point Place(Point p) {
    constexpr float scale = .86f;
    const auto offset = Turn({-p.z - 1116, p.y - 59, p.x + 500});
    return {Stone.x + offset.x * scale, Stone.y + offset.y * scale, Stone.z + offset.z * scale};
}

inline Point ShortPoint(const Bytes& data, size_t at) {
    const auto get = [&](size_t p) { return float(std::int16_t(Read(data, p, 2))); };
    return {get(at), get(at + 2), get(at + 4)};
}
inline void PutPoint(Bytes& data, size_t at, Point p, unsigned width = 2) {
    for (float v : {p.x, p.y, p.z}) {
        Put(data, at, width == 2 ? U32(std::lround(v)) : std::bit_cast<U32>(v), width);
        at += width;
    }
}
inline void MoveVertex(Bytes& data, size_t at) {
    const auto get = [&](size_t p) { return std::bit_cast<float>(Read(data, p)); };
    PutPoint(data, at, Place({get(at), get(at + 4), get(at + 8)}), 4);
}

inline void MoveCollision(Bytes& scene, bool clear) {
    const size_t vertices = 16 + 0x1c0;
    const size_t faces = clear ? 0x4208 : 0x4a18;
    for (unsigned i = 0; i < 8; ++i) {
        const auto at = vertices + 6 * ((clear ? 2722 : 3022) + i);
        PutPoint(scene, at, Place(ShortPoint(scene, at)));
    }
    // Rebuild the planes from the rounded collision vertices.
    for (unsigned i = 0; i < 8; ++i) {
        const auto at = faces + 20 * ((clear ? 3888 : 4326) + i);
        const auto vertex = [&](size_t offset) {
            return ShortPoint(scene, vertices + 6 * (Read(scene, at + offset, 2) & 0x1fff));
        };
        const auto a = vertex(2), b = vertex(4), c = vertex(6);
        const Point u{b.x - a.x, b.y - a.y, b.z - a.z};
        const Point v{c.x - a.x, c.y - a.y, c.z - a.z};
        const Point n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
        const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
        const float scale = 32767.f / length;
        PutPoint(scene, at + 8, {n.x * scale, n.y * scale, n.z * scale});
        const float distance = -(a.x * n.x + a.y * n.y + a.z * n.z) / length;
        Put(scene, at + 16, std::bit_cast<U32>(distance));
    }
}

// The N64 performance shot arcs up and away from Link. Both games use nine
// quadratic spline points, but MM3D runs the lesson at 30 fps. Replace only
// the positions and field of view, leaving its point durations and cues intact.
inline void RestorePerformanceShot(Bytes& scene, size_t shot, Point player) {
    // Focus and eye offsets from Link's N64 cue position (-397, 347, 2894).
    struct Key {
        Point focus, eye;
    };
    constexpr Key start{{-4, 5, -1}, {86, 101, 91}};
    constexpr Key finish{{-4, 5, -1}, {-421, 328, -121}};
    constexpr Key path[]{
        start, start,
        {{-2, 5, -2}, {29, 138, 175}},
        {{0, 5, 0}, {-104, 181, 214}},
        {{-3, 5, 1}, {-301, 235, 84}},
        finish, finish, finish, finish,
    };
    const auto world = [player](Point p) {
        return Point{player.x + p.x, player.y + p.y, player.z + p.z};
    };
    constexpr size_t track = 12 * std::size(path);
    for (size_t i = 0; i < std::size(path); ++i) {
        const size_t pos = shot + 8 + i * 12 + 4;
        PutPoint(scene, pos, world(path[i].focus));
        PutPoint(scene, pos + track, world(path[i].eye));
        Put(scene, pos + 2 * track, 45, 2);
    }
}

inline void MoveLesson(Bytes& scene, bool clear) {
    const size_t script = clear ? 0x17dc0 : 0x1aa90;
    // Keep Link on solid ground. Rotate each world-space shot with him.
    // Camera points in mode 3 are already relative to Link.
    const auto stance = Turn({-34, 0, 73});
    const Point player{Stone.x + std::round(stance.x), Stone.y, Stone.z + std::round(stance.z)};
    const auto relocate = [player](Point p) {
        const auto offset = Turn({-p.z - 1079, p.y - 54, p.x + 420});
        return Point{player.x + offset.x, player.y + offset.y, player.z + offset.z};
    };
    RestorePerformanceShot(scene, script + 0x3e4, player);
    for (size_t shot : {0x40, 0x144, 0x224, 0x304, 0x530, 0x634}) {
        const unsigned count = Read(scene, script + shot, 2);
        for (unsigned i = 0; i < 2 * count; ++i) {
            const size_t at = script + shot + 8 + i * 12;
            const auto mode = Read(scene, at + 10, 2);
            if (mode == 0) {
                PutPoint(scene, at + 4, relocate(ShortPoint(scene, at + 4)));
            } else if (mode == 3 && shot == 0x530 && i >= count) {
                // Pull the close-up eye toward Link so it clears the stone.
                Put(scene, at + 8, 46, 2);
            }
        }
    }
    for (unsigned i = 0; i < 5; ++i) {
        const size_t cue = script + 0x720 + i * 48;
        Put(scene, cue + 8, -20936 - 0x4000 - (TurnLeft * 0x10000 + 180) / 360, 2);
        for (size_t pos : {cue + 12, cue + 24}) {
            Put(scene, pos, U32(std::lround(player.x)));
            Put(scene, pos + 4, U32(std::lround(player.y)));
            Put(scene, pos + 8, U32(std::lround(player.z)));
        }
    }
    // Separate the owl's fixed camera from the Check-triggered lesson in
    // both directions. The clear swamp has a duplicate lesson in its chain.
    const size_t cuts = 16 + Read(scene, 0x7c);
    const size_t owl = cuts + (clear ? 24 : 32) * 16;
    Put(scene, owl + 8, 0xffff, 2);
    Put(scene, owl + 16 + 8, 0xffff, 2);

    const size_t cameras = 16 + Read(scene, 0x84);
    const size_t camera = cameras + Read(scene, owl + 4, 2) * 8;
    const size_t eye = 16 + Read(scene, camera + 4);
    PutPoint(scene, eye, {Stone.x - 123, Stone.y + 43, Stone.z + 128});
    PutPoint(scene, eye + 6, {-4620, 0x6000, 0});
}

// The engraved slab is baked into room 0's CMB. Move just its single
// opaque mesh to room 1. All offsets below are for the verified rooms.
inline void MoveMesh(Bytes& entrance, Bytes& ledge, bool clear) {
    constexpr size_t cmb = 0x60;
    const auto src = [&](size_t field) { return cmb + Read(entrance, cmb + field); };
    const auto dst = [&](size_t field) { return cmb + Read(ledge, cmb + field); };
    const auto copy = [&](size_t at, size_t size) {
        return Bytes(entrance.begin() + at, entrance.begin() + at + size);
    };
    const auto insert = [&](size_t at, const Bytes& data) {
        ledge.insert(ledge.begin() + at, data.begin(), data.end());
    };
    const auto grow = [&](size_t at, unsigned amount, unsigned width = 4) {
        Put(ledge, at, Read(ledge, at, width) + amount, width);
    };
    const auto mats = dst(0x2c), tex = dst(0x30), model = dst(0x34);
    const auto mesh = model + 16, shapes = model + Read(ledge, model + 12);
    const auto attrs = dst(0x3c), indices = dst(0x40), pixels = dst(0x44);
    const auto end = dst(4);
    const auto material_count = Read(ledge, mats + 8), texture_count = Read(ledge, tex + 8);
    const auto shape_count = Read(ledge, shapes + 8);
    constexpr unsigned material_size = 0x16c, shape_size = 0x15c, texture_size = 0x2a00;
    constexpr unsigned vertex_count = 52, index_count = 132;
    auto shape = copy(cmb + (clear ? 0x5478 : 0x5b6c), shape_size);
    MoveVertex(shape, 12);

    // Insert from the end back so earlier sections retain their offsets.
    auto texture = copy(src(0x30) + 12 + (clear ? 24 : 23) * 36, 36);
    insert(end, copy(src(0x44) + Read(texture, 16), texture_size));
    Put(texture, 16, end - pixels);
    const auto first = src(0x40) + 2 * Read(shape, shape_size - 2, 2);
    const auto words = Read(ledge, cmb + 0x20);
    insert(indices + words * 2, copy(first, index_count));
    Put(shape, shape_size - 2, words, 2);
    grow(cmb + 0x20, index_count / 2);
    // Leave the entrance's draw list and other mesh indices stable.
    std::fill_n(entrance.begin() + first, index_count, 0);

    constexpr unsigned streams = vertex_count * (12 + 3 + 4 + 4);
    constexpr unsigned extra = material_size + 36 + 12 + shape_size + streams + index_count;
    constexpr unsigned padding = (128 - extra % 128) % 128;
    ledge.insert(ledge.begin() + pixels + index_count, padding, 0);
    for (unsigned channel : {4, 3, 1, 0}) {
        const unsigned stride = channel == 0 ? 12 : channel == 1 ? 3 : 4;
        const auto field = 36 + channel * 28;
        const auto stream = 12 + channel * 8;
        const auto start = src(0x3c) + Read(entrance, src(0x3c) + stream + 4);
        auto data = copy(start + Read(shape, field), vertex_count * stride);
        for (size_t at = 0; at < data.size(); at += stride) {
            if (channel == 0)
                MoveVertex(data, at);
            if (channel == 1) {
                // Signed unit normals follow the mesh without scale or translation.
                const auto normal = Turn({-float(std::int8_t(data[at + 2])), 0,
                                          float(std::int8_t(data[at]))});
                data[at] = std::uint8_t(std::lround(normal.x));
                data[at + 2] = std::uint8_t(std::lround(normal.z));
            }
        }
        const auto size = Read(ledge, attrs + stream);
        Put(shape, field, size);
        insert(attrs + Read(ledge, attrs + stream + 4) + size, data);
        grow(attrs + stream, data.size());
        for (unsigned j = channel + 1; j < 9; ++j)
            grow(attrs + 16 + 8 * j, data.size());
    }
    grow(attrs + 4, streams);
    grow(attrs + 8, vertex_count);

    // Both shape tables have one spare halfword for the new offset.
    Put(ledge, shapes + 16 + shape_count * 2, Read(ledge, shapes + 4), 2);
    insert(dst(0x38), shape);
    grow(shapes + 4, shape_size);
    grow(shapes + 8, 1);
    const auto opaque = Read(ledge, mesh + 12, 2);
    Bytes entry(ledge.begin() + mesh + 16, ledge.begin() + mesh + 28);
    Put(entry, 0, shape_count, 2);
    entry[2] = material_count;
    insert(mesh + 16 + opaque * 12, entry);
    grow(mesh + 4, 4); // CMB counts four bytes per mesh in this size field.
    grow(mesh + 8, 1);
    grow(mesh + 12, 1, 2);
    grow(model + 12, 12);
    grow(model + 4, 12 + shape_size);
    insert(model, texture);
    grow(tex + 4, 36);
    grow(tex + 8, 1);
    // Reuse the ledge's identical opaque material and combiner stages.
    const auto sample = mats + 12 + 9 * material_size;
    Bytes material(ledge.begin() + sample, ledge.begin() + sample + material_size);
    Put(material, 16, texture_count, 2);
    insert(mats + 12 + material_count * material_size, material);
    grow(mats + 4, 400); // Serialized size counts 400 bytes per material.
    grow(mats + 8, 1);

    constexpr unsigned before_model = material_size + 36;
    constexpr unsigned before_luts = before_model + 12 + shape_size;
    grow(cmb + 0x30, material_size);
    grow(cmb + 0x34, before_model);
    grow(cmb + 0x38, before_luts);
    grow(cmb + 0x3c, before_luts);
    grow(cmb + 0x40, before_luts + streams);
    grow(cmb + 0x44, extra + padding);
    constexpr unsigned growth = extra + padding + texture_size;
    grow(cmb + 4, growth);
    for (size_t pointer : {0x34, 0x3c, 0x44})
        grow(pointer, growth);
    grow(end + growth + 10, growth);
}
} // namespace Detail

inline bool Prepare(ResourceBytes::Bytes& scene, ResourceBytes::Bytes& entrance,
                    ResourceBytes::Bytes& ledge, bool clear) {
    using namespace ResourceBytes;
    if (!SceneResources::Unpack(scene, clear ? 108652 : 121344))
        return false;
    const auto hash = Hash(scene, 0, scene.size());
    if (clear ? hash != 0x62ff46daa36ac600ULL
              : (hash != 0x55bc4d7c48345e18ULL && hash != 0x14b7d97bb048d1e4ULL))
        return false;
    if (entrance.size() != (clear ? 691144 : 713728) || ledge.size() != (clear ? 542936 : 527648) ||
        Hash(entrance, 0, entrance.size()) != (clear ? 0x3d5cbb9a6d0eb1c5ULL : 0x50b45ca68204b449ULL) ||
        Hash(ledge, 0, ledge.size()) != (clear ? 0x0f6c98fadc89876eULL : 0xfb4903000d6ce210ULL))
        return false;

    Detail::MoveCollision(scene, clear);
    Detail::MoveLesson(scene, clear);
    Detail::MoveMesh(entrance, ledge, clear);
    // Both rooms already load the owl object. Keep the native type, switch
    // and cutscene IDs, and leave the entrance-only marker out of the move.
    const auto from = entrance.begin() + 16 + Read(entrance, 0x44) + (clear ? 30 : 35) * 16;
    const size_t owl = ledge.size();
    const size_t tag = owl + 16;
    ledge.insert(ledge.end(), from + 16, from + 48);
    Detail::PutPoint(ledge, owl + 2, Detail::Place(Detail::ShortPoint(ledge, owl + 2)));
    Put(ledge, owl + 10, ((315 - Detail::TurnLeft) << 7) | (Read(ledge, owl + 10, 2) & 0x7f), 2);
    Detail::PutPoint(ledge, tag + 2, Detail::Stone);
    Put(ledge, tag + 10, ((335 - Detail::TurnLeft) << 7) | (Read(ledge, tag + 10, 2) & 0x7f), 2);
    ledge[0x41] += 2;
    entrance.erase(from, from + 48);
    entrance[0x41] -= 3;
    return true;
}
} // namespace MM3D::ClassicSoaring
