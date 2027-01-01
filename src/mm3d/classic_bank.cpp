// SPDX-License-Identifier: GPL-2.0-or-later

#include "mm3d/classic_bank.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include "mm3d/scene_resources.h"

namespace MM3D::ClassicBank {
namespace {
using namespace ResourceBytes;

// These offsets and face ranges are specific to the verified Clock Town rooms.
// CMB offsets are relative to the model. Room commands use the ZSI payload.
constexpr size_t WestModel = 0xac;
constexpr size_t SouthModel = 0x134;
constexpr size_t NorthModel = 0xac;
constexpr size_t EastModel = 0xf0;
constexpr size_t RoomBase = 16;
constexpr size_t ActorCommand = 0x48;
constexpr size_t ActorSize = 16;
constexpr size_t Cow = 50, Banker = 51;
constexpr size_t MaterialSize = 364;
constexpr size_t CombinerSize = 40;
constexpr size_t TextureSize = 36;
constexpr size_t Imported = 4; // Bank, counter, ceiling and floor.
constexpr size_t MeshSize = 12;
constexpr size_t ShapeSize = 348;
constexpr size_t MaterialTable = 44, TextureTable = 48, SkeletonMesh = 52, LookupTables = 56;
constexpr size_t Attributes = 60, Indices = 64, Pixels = 68;
constexpr size_t IndexCount = 344, FirstIndex = 346;
constexpr size_t Position = 0, Normal = 1, Color = 3, UV = 4;
constexpr size_t WestPlaster = 21, WestBrick = 24, WestTimber = 27, WestLanding = 38;

void Append(Bytes& out, const Bytes& src, size_t start, size_t length) {
    out.insert(out.end(), src.begin() + start, src.begin() + start + length);
}

void Add(Bytes& out, size_t offset, size_t amount, unsigned width = 4) {
    Put(out, offset, Read(out, offset, width) + amount, width);
}

struct Model {
    const Bytes& room;
    size_t start;

    size_t Chunk(size_t field) const { return start + Read(room, start + field); }
    size_t Mesh(size_t id) const { return Chunk(SkeletonMesh) + 32 + id * MeshSize; }
    size_t Shapes() const {
        const auto skeleton = Chunk(SkeletonMesh);
        return skeleton + Read(room, skeleton + 12);
    }
    size_t Shape(size_t mesh) const {
        const auto table = Shapes();
        return table + Read(room, table + 16 + 2 * Read(room, Mesh(mesh), 2), 2);
    }
    size_t Material(size_t mesh) const {
        return Chunk(MaterialTable) + 12 + room[Mesh(mesh) + 2] * MaterialSize;
    }
    size_t Texture(size_t mesh) const {
        return Chunk(TextureTable) + 12 + Read(room, Material(mesh) + 16, 2) * TextureSize;
    }
    size_t Stream(size_t shape, size_t channel) const {
        const auto base = Chunk(Attributes);
        return base + Read(room, base + 16 + 8 * channel) + Read(room, shape + 36 + 28 * channel);
    }
    float UVScale(size_t mesh) const {
        return std::bit_cast<float>(Read(room, Shape(mesh) + 40 + 28 * UV));
    }
    size_t IndexBase(size_t shape) const {
        return Chunk(Indices) + 2 * Read(room, shape + FirstIndex, 2);
    }
};

struct Point {
    float x, y, z;
};

constexpr float Diagonal = 0.70710678f;
constexpr float CenterX = -1958.5f, CenterZ = -441.5f, Landing = 105;
constexpr float CounterDepth = 1292; // South front edge at -1303 projects 11 units.
constexpr float SafeDepth = CounterDepth - 22;
constexpr float LowerHeader = 20;
constexpr float OpeningHeight = 108 - LowerHeader;
constexpr float ShopBeamHeight = 25;
constexpr float FrameTop = OpeningHeight + ShopBeamHeight;
constexpr float FrameHalfWidth = 72, FrameDepth = 2;
constexpr float RevealDepth = 2.7f; // Plaster overlaps the wood as on the lottery door.
// Door center and wall plane in the original West room, before its X translation.
constexpr float LotteryX = -1844, LotteryZ = -809;
// Scale about the left rim so the gap beside the frame stays the same.
constexpr float SignScale = 0.83f;
constexpr float SignLeft = FrameHalfWidth + 1.5f, SignHeight = 174.19f;
constexpr float SignCenter = SignLeft + 29.916f * SignScale;

// Local X points right from the street and Z points through the opening.
Point Rotate(Point p) {
    return {(p.x + p.z) * Diagonal, p.y, (p.x - p.z) * Diagonal};
}

Point ToRoom(Point local) {
    const auto [x, y, z] = Rotate(local);
    return {CenterX + x, Landing + y, CenterZ + z};
}

Point Furniture(Point p, float depth) {
    return {-280 - p.x, p.y - 100, p.z + depth};
}

Point FurnitureNormal(Point n) {
    return Rotate({-n.x, n.y, n.z});
}

struct Vertex {
    Point position, normal;
    U32 color, uv;
};

struct Part {
    Model source;
    size_t mesh;
    std::vector<Vertex> vertices{};

    // Retain the game's per-corner normals, baked lighting and UV seams.
    template <typename Transform>
    void Faces(size_t first, size_t end, Transform transform) {
        const auto& data = source.room;
        const auto shape = source.Shape(mesh);
        const auto index = source.IndexBase(shape);
        const auto stride = Read(data, shape + 340) == 0x1401 ? 1u : 2u;
        for (size_t i = first * 3; i < end * 3; ++i) {
            const auto id = Read(data, index + stride * i, stride);
            const auto pos = source.Stream(shape, Position) + id * 12;
            const auto normal = source.Stream(shape, Normal) + id * 3;
            const auto component = [&](size_t j) {
                return std::bit_cast<float>(Read(data, pos + 4 * j));
            };
            const auto direction = [&](size_t j) {
                return float(std::bit_cast<std::int8_t>(data[normal + j]));
            };
            Vertex v{{component(0), component(1), component(2)},
                     {direction(0), direction(1), direction(2)},
                     Read(data, source.Stream(shape, Color) + id * 4),
                     Read(data, source.Stream(shape, UV) + id * 4)};
            transform(v);
            vertices.push_back(v);
        }
    }
};

auto Place(float depth) {
    return [depth](Vertex& v) {
        v.position = ToRoom(Furniture(v.position, depth));
        v.normal = FurnitureNormal(v.normal);
    };
}

// The carving runs along V in the 128-pixel timber atlas. Each of the
// extra 20 units per side gets a reflected zigzag between two turns.
// Keep the central oval and the shaded ends at one texel per world unit.
void WidenBeam(Part& frame) {
    const auto donor = std::move(frame.vertices);
    const float texel = 1.f / (128 * frame.source.UVScale(frame.mesh));
    const auto corner = [&](int x, int v, bool top) {
        // Center and outside corners of the shop beam's six front faces.
        const auto& mid = donor[top ? 0 : 5];
        const auto& end = x < 0 ? donor[top ? 1 : 13] : donor[top ? 11 : 16];
        const float t = std::abs(x) / FrameHalfWidth;
        Vertex result = mid;
        result.position = ToRoom({float(x), mid.position.y - Landing, FrameDepth});
        result.uv = (mid.uv & 0xffff) | (U32(std::lround(v * texel)) << 16);
        result.color = 0;
        for (unsigned shift = 0; shift < 32; shift += 8) {
            const float a = (mid.color >> shift) & 255;
            const float b = (end.color >> shift) & 255;
            result.color |= U32(std::lround(std::lerp(a, b, t))) << shift;
        }
        result.normal = {std::lerp(mid.normal.x, end.normal.x, t),
                         std::lerp(mid.normal.y, end.normal.y, t),
                         std::lerp(mid.normal.z, end.normal.z, t)};
        return result;
    };
    frame.vertices.clear();
    auto left_top = corner(-72, 23, true);
    auto left_base = corner(-72, 23, false);
    constexpr std::pair<int, int> turns[] = {
        {-45, 50}, {-35, 40}, {0, 75}, {37, 112}, {47, 102}, {72, 127}};
    for (const auto& [x, v] : turns) {
        const auto right_top = corner(x, v, true);
        const auto right_base = corner(x, v, false);
        frame.vertices.insert(frame.vertices.end(), {right_top, left_top, left_base,
                                                     right_top, left_base, right_base});
        left_top = right_top;
        left_base = right_base;
    }
}

// The original flat wall is only 123 units wide. Move its two seams out
// to the edges of the frame, including the split brick UVs and the two
// landing corners at the wall. The collision mesh is separate and unchanged.
void WidenOpening(Bytes& room) {
    const Model west{room, WestModel};
    const auto move_edge = [&](size_t mesh, std::initializer_list<int> ids, float side) {
        const auto shape = west.Shape(mesh);
        const auto p = ToRoom({side, 0, 0});
        for (int id : ids) {
            const auto pos = west.Stream(shape, Position) + id * 12;
            Put(room, pos, std::bit_cast<U32>(p.x));
            Put(room, pos + 8, std::bit_cast<U32>(p.z));
        }
    };
    move_edge(WestPlaster, {33, 34}, -FrameHalfWidth);
    move_edge(WestPlaster, {166, 168}, FrameHalfWidth);
    move_edge(WestBrick, {78, 79, 218, 219}, -FrameHalfWidth);
    move_edge(WestBrick, {184, 185, 224, 225}, FrameHalfWidth);
    move_edge(WestLanding, {7}, -FrameHalfWidth);
    move_edge(WestLanding, {11}, FrameHalfWidth);
}

// Rotate the lottery doorway a quarter turn. Its plaster matches the
// light on the bank wall. Keep the original baked gradient on the wood.
Point LotteryLocal(Vertex& v) {
    const float x = v.position.x - LotteryX, z = v.position.z - LotteryZ;
    v.normal = {v.normal.z, v.normal.y, -v.normal.x};
    return {(z - x) * Diagonal, v.position.y - 200, (x + z) * Diagonal};
}

float FrameSide(float u) {
    if (std::abs(u) < 2)
        return 0;
    return std::copysign(std::abs(u) < 40 ? 50.f : FrameHalfWidth, u);
}

void LotteryFrame(Vertex& v) {
    const auto [u, y, depth] = LotteryLocal(v);
    const float height = y < 10 ? 0 : (y < 110 ? OpeningHeight : FrameTop);
    v.position = ToRoom({FrameSide(u), height, depth > 10 ? 32.f : FrameDepth});
}

// Wrap the plaster and brick into the opening, meeting the existing
// sloping brick course at the two different heights on the landing.
void LotteryReveal(Vertex& v) {
    const auto [u, y, depth] = LotteryLocal(v);
    const float course = u < 0 ? 146.84f : 142.23f;
    const float height = y < 10 ? 0 : (y < 100 ? course - Landing : FrameTop);
    v.position = ToRoom({FrameSide(u), height, depth < 0 ? 0.f : RevealDepth});
}

auto Storefront(Model west, Model south) {
    // Import only the furniture, ceiling and floor materials. The walls and
    // trim use the local West Clock Town plaster and carved wood.
    Part bank{south, 1}, wood{south, 10}, ceiling{south, 14}, walls{south, 28};
    Part floor{south, 31}, frame{west, WestTimber}, brick{west, WestBrick};
    const auto counter = Place(CounterDepth);
    const auto safes = Place(SafeDepth);
    const auto sign = [](Vertex& v) {
        // Rotate the tower emblem onto the plaster. Anchor its back face
        // at the same depth so resizing doesn't pull it away from the wall.
        const auto [x, y, z] = v.position;
        v.position = ToRoom({SignLeft + (z + 1261.344f) * SignScale,
                             SignHeight - Landing + (y - 312.19f) * SignScale,
                             -0.266f + (x + 198.766f) * SignScale});
        v.normal = Rotate({v.normal.z, v.normal.y, v.normal.x});
    };
    bank.Faces(0, 84, safes);
    bank.Faces(84, 96, sign);
    bank.Faces(96, 140, safes);
    bank.Faces(140, 158, [](Vertex& v) {
        v.position.y -= LowerHeader;
        Place(1273)(v); // Behind the banker, clear of his face.
    });
    bank.Faces(158, 166, counter);     // Cloth.
    bank.Faces(166, 182, safes);
    // Skip the rectangular sign above the South bank.
    bank.Faces(198, 214, sign);
    bank.Faces(214, 262, safes);
    bank.Faces(262, 386, sign);
    bank.Faces(386, 406, counter); // Notices.
    wood.Faces(459, 469, counter);
    wood.Faces(469, 477, safes);
    wood.Faces(937, 949, counter);
    wood.Faces(949, 965, safes);
    wood.Faces(1664, 1704, counter);
    wood.Faces(1733, 1737, counter);

    // The room widens behind the posts. Keep the original interior, with
    // its front edge meeting the reveal and its back wall behind the safes.
    const auto interior = [](Vertex& v) {
        auto p = Furniture(v.position, SafeDepth);
        if (p.z < 35)
            p.z = p.y < 1 ? RevealDepth : 16;
        v.position = ToRoom(p);
        v.normal = FurnitureNormal(v.normal);
    };
    ceiling.Faces(289, 293, interior);
    walls.Faces(8, 16, interior);
    walls.Faces(267, 275, interior);
    floor.Faces(103, 107, interior);
    floor.Faces(111, 115, interior);

    // Keep the strip of plaster above the beam. Copy the two wall panels
    // so trimming their lower edges leaves the neighboring vertices alone.
    // The interior uses the same plaster material but a different UV scale.
    Part plaster{west, WestPlaster};
    const float scale = west.UVScale(WestPlaster) / south.UVScale(walls.mesh);
    const auto trim_plaster = [scale](Vertex& v) {
        constexpr float bottom = Landing + FrameTop;
        constexpr float panel_top = 234.92f;
        const float u = static_cast<std::int16_t>(v.uv);
        float t = static_cast<std::int16_t>(v.uv >> 16);
        if (v.position.y < bottom) {
            const float fraction = (bottom - v.position.y) / (panel_top - v.position.y);
            t = std::lerp(t, -8192.f, fraction); // Original upper row's V coordinate.
            v.position.y = bottom;
        }
        v.uv = std::uint16_t(std::lround(u * scale)) | (U32(std::lround(t * scale)) << 16);
    };
    plaster.Faces(103, 106, trim_plaster);
    plaster.Faces(117, 118, trim_plaster);
    plaster.Faces(500, 506, [scale](Vertex& v) {
        LotteryReveal(v);
        v.uv = std::uint16_t(std::lround((v.uv & 0xffff) * scale)) |
               (U32(std::lround((v.uv >> 16) * scale)) << 16);
    });
    brick.Faces(531, 535, LotteryReveal);
    walls.vertices.insert(walls.vertices.end(), plaster.vertices.begin(), plaster.vertices.end());

    // Extend the two existing landing panels to the bank floor. The
    // original row spans 51 units and ends at V = 882 along the wall.
    Part sill{west, WestLanding};
    Part landing{west, WestLanding};
    const auto keep = [](Vertex&) {};
    landing.Faces(179, 180, keep);
    landing.Faces(182, 183, keep);
    const auto extend = [](Vertex v) {
        v.position.x += RevealDepth * Diagonal;
        v.position.z -= RevealDepth * Diagonal;
        v.uv -= U32(std::lround(RevealDepth * (2177 - 882) / 51)) << 16;
        return v;
    };
    // Extrude the two edges with their original normals and baked shading.
    for (size_t i : {0, 3}) {
        const auto& left = landing.vertices[i];
        const auto& right = landing.vertices[i + 2];
        const auto a = extend(left), b = extend(right);
        sill.vertices.insert(sill.vertices.end(), {left, right, a, a, right, b});
    }

    frame.Faces(304, 310, LotteryFrame);
    WidenBeam(frame);
    frame.Faces(310, 316, LotteryFrame);
    frame.Faces(1693, 1699, LotteryFrame);
    return std::array{std::move(bank), std::move(wood), std::move(ceiling),
                      std::move(floor), std::move(walls), std::move(frame),
                      std::move(brick), std::move(sill)};
}

// Rebuild the affected CMB tables once, retaining the original shape IDs,
// material indices, animation bindings and vertex buffers for the town.
Bytes BuildRoom(Model west, const std::array<Part, 8>& parts) {
    const auto& src = west.room;
    const auto materials = west.Chunk(MaterialTable);
    const auto textures = west.Chunk(TextureTable);
    const auto skeleton = west.Chunk(SkeletonMesh);
    const auto shapes = west.Shapes();
    const auto attrs = west.Chunk(Attributes);
    const auto pixels = west.Chunk(Pixels);
    const auto end = west.start + Read(src, west.start + 4);
    const auto count = Read(src, materials + 8);
    const auto combiners = materials + 12 + count * MaterialSize;
    const auto original_shapes = Read(src, shapes + 8);
    const auto base_index = Read(src, west.start + 32);
    Bytes out;
    out.reserve(src.size() + 128 * 1024);
    Append(out, src, 0, combiners);
    const auto begin_chunk = [&](size_t field) {
        Put(out, west.start + field, out.size() - west.start);
        return out.size();
    };

    // Each imported material has two texture combiner stages.
    // The serialized material size field uses the compact 400-byte stride.
    Add(out, materials + 4, Imported * 400);
    Add(out, materials + 8, Imported);
    for (size_t i = 0; i < Imported; ++i) {
        const auto& part = parts[i];
        const auto dest = out.size();
        Append(out, part.source.room, part.source.Material(part.mesh), MaterialSize);
        Put(out, dest + 16, count + i, 2);
        Put(out, dest + 292, 2 * (count + i), 2);
        Put(out, dest + 294, 2 * (count + i) + 1, 2);
    }
    Append(out, src, combiners, textures - combiners);
    for (size_t i = 0; i < Imported; ++i) {
        const auto& model = parts[i].source;
        const auto mesh = parts[i].mesh;
        const auto table = model.Chunk(MaterialTable);
        const auto stage = Read(model.room, model.Material(mesh) + 292, 2);
        Append(out, model.room, table + 12 + Read(model.room, table + 8) * MaterialSize +
                                    stage * CombinerSize, 2 * CombinerSize);
    }

    const auto new_textures = begin_chunk(TextureTable);
    Append(out, src, textures, skeleton - textures);
    Add(out, new_textures + 4, Imported * TextureSize);
    Add(out, new_textures + 8, Imported);
    size_t payload = end - pixels;
    for (size_t i = 0; i < Imported; ++i) {
        const auto& part = parts[i];
        const auto texture = part.source.Texture(part.mesh);
        const auto dest = out.size();
        Append(out, part.source.room, texture, TextureSize);
        Put(out, dest + 16, payload);
        payload += Read(out, dest);
    }

    const auto new_skeleton = begin_chunk(SkeletonMesh);
    const auto meshes = new_skeleton + 16;
    // Insert before the final translucent passes, using the static root bone.
    const auto insert = west.Mesh(41);
    Append(out, src, skeleton, insert - skeleton);
    Add(out, new_skeleton + 12, parts.size() * MeshSize);
    Add(out, meshes + 4, parts.size() * 4);
    Add(out, meshes + 8, parts.size());
    Add(out, meshes + 12, parts.size(), 2);
    for (size_t i = 0; i < parts.size(); ++i) {
        const auto dest = out.size();
        Append(out, src, west.Mesh(WestTimber), MeshSize);
        Put(out, dest, original_shapes + i, 2);
        const auto local_mesh = i == Imported ? WestPlaster : parts[i].mesh;
        out[dest + 2] = i < Imported ? count + i : src[west.Mesh(local_mesh) + 2];
    }
    Append(out, src, insert, shapes - insert);

    const auto shape_table = out.size();
    const auto old_first = Read(src, shapes + 16, 2);
    Append(out, src, shapes, old_first);
    out.resize(out.size() + parts.size() * 2);
    Add(out, shape_table + 8, parts.size());
    for (size_t i = 0; i < original_shapes; ++i)
        Add(out, shape_table + 16 + 2 * i, 2 * parts.size(), 2);
    Append(out, src, shapes + old_first, west.Chunk(LookupTables) - shapes - old_first);

    size_t added = 0;
    for (size_t i = 0; i < parts.size(); ++i) {
        const auto& [model, mesh, vertices] = parts[i];
        const auto dest = out.size();
        Put(out, shape_table + 16 + 2 * (original_shapes + i), dest - shape_table, 2);
        Append(out, model.room, model.Shape(mesh), ShapeSize);
        Put(out, dest + 12, std::bit_cast<U32>(CenterX));
        Put(out, dest + 16, std::bit_cast<U32>(Landing + 60.f));
        Put(out, dest + 20, std::bit_cast<U32>(CenterZ));
        // Some town shapes use a constant normal. Each stream therefore
        // grows from its own byte length, including any original padding.
        const auto set_stream = [&](size_t channel, size_t stride) {
            const auto bytes = Read(src, attrs + 12 + 8 * channel);
            Put(out, dest + 36 + channel * 28, bytes + added * stride);
        };
        set_stream(Position, 12);
        set_stream(Normal, 3);
        set_stream(Color, 4);
        set_stream(UV, 4);
        Put(out, dest + 340, 0x1403); // unsigned short indices
        Put(out, dest + IndexCount, vertices.size(), 2);
        Put(out, dest + FirstIndex, base_index + added, 2);
        added += vertices.size();
    }
    Put(out, shape_table + 4, out.size() - shape_table);
    Put(out, new_skeleton + 4, out.size() - new_skeleton);
    begin_chunk(LookupTables);
    Append(out, src, west.Chunk(LookupTables), attrs - west.Chunk(LookupTables));

    const auto streams = begin_chunk(Attributes);
    Append(out, src, attrs, 84);
    Add(out, streams + 8, added);
    for (size_t channel = 0; channel < 9; ++channel) {
        const auto field = 12 + 8 * channel;
        const auto start = out.size();
        Put(out, streams + field + 4, start - streams);
        const auto size = Read(src, attrs + field);
        if (!size)
            continue;
        Append(out, src, attrs + Read(src, attrs + field + 4), size);
        for (const auto& part : parts) {
            for (const auto& v : part.vertices) {
                const auto dest = out.size();
                if (channel == Position) {
                    out.resize(dest + 12);
                    Put(out, dest, std::bit_cast<U32>(v.position.x));
                    Put(out, dest + 4, std::bit_cast<U32>(v.position.y));
                    Put(out, dest + 8, std::bit_cast<U32>(v.position.z));
                } else if (channel == Normal) {
                    for (float axis : {v.normal.x, v.normal.y, v.normal.z})
                        out.push_back(static_cast<std::uint8_t>(std::clamp(std::lround(axis), -127L, 127L)));
                } else {
                    out.resize(dest + 4);
                    Put(out, dest, channel == Color ? v.color : v.uv);
                }
            }
        }
        // CMB stream lengths include padding. A short normal stream shifts
        // the color and UV data for every mesh when read consecutively.
        while ((out.size() - streams) % 4)
            out.push_back(0);
        Put(out, streams + field, out.size() - start);
    }
    Put(out, streams + 4, out.size() - streams);

    const auto indices = begin_chunk(Indices);
    Append(out, src, west.Chunk(Indices), 2 * base_index);
    // Open only the render mesh. Leave the full-height wall in the scene
    // collision so the counter and posts never create climbable ledges.
    // Vertices are shared with the adjoining plaster and brick courses.
    const auto cut = [&](size_t mesh, std::initializer_list<int> faces) {
        const auto index = indices + west.IndexBase(west.Shape(mesh)) - west.Chunk(Indices);
        for (int face : faces)
            std::fill_n(out.begin() + index + 6 * face, 6, 0);
    };
    cut(WestPlaster, {103, 104, 105, 112, 113, 117, 119, 120});
    cut(WestBrick, {443, 444, 447, 448});
    for (const auto& part : parts) {
        for (size_t j = 0; j < part.vertices.size(); ++j) {
            out.push_back(j & 255);
            out.push_back(j >> 8);
        }
    }
    Put(out, west.start + 32, base_index + added);
    while ((out.size() - west.start) % 128)
        out.push_back(0);
    begin_chunk(Pixels);
    Append(out, src, pixels, end - pixels);
    for (size_t i = 0; i < Imported; ++i) {
        const auto& part = parts[i];
        const auto tex = part.source.Texture(part.mesh);
        const auto& room = part.source.room;
        Append(out, room, part.source.Chunk(Pixels) + Read(room, tex + 16), Read(room, tex));
    }
    Put(out, west.start + 4, out.size() - west.start);

    // Both setups share the model. The two object/actor lists and the mesh
    // descriptor follow it, with offsets relative to the ZSI payload.
    const size_t growth = out.size() - end;
    Append(out, src, end, src.size() - end);
    for (const auto field : {0x3c, 0x44, 0x4c, 0x7c, 0x84, 0x8c})
        Add(out, field, growth);
    Add(out, end + growth + 10, growth);
    return out;
}

// Verify the serialized data before publishing it. A bad length here can
// shift the colors and texture coordinates of the entire West room.
bool ValidGeneratedModel(Model west, Model result, const std::array<Part, 8>& parts) {
    const auto& room = result.room;
    if (room.size() < result.start + Pixels + 4)
        return false;
    const auto attrs = result.Chunk(Attributes);
    const auto indices = result.Chunk(Indices);
    const auto pixels = result.Chunk(Pixels);
    const auto end = result.start + Read(room, result.start + 4);
    if (!SceneResources::ValidPackedVertexStreams(room, attrs, indices) ||
        end > room.size() || pixels > end || indices > pixels ||
        (pixels - result.start) % 128 || Read(room, result.start + 32) > (pixels - indices) / 2)
        return false;

    // Check each new shape against the actual length of each original
    // stream. Some original shapes have no per-vertex normals.
    const auto skeleton = result.Chunk(SkeletonMesh);
    if (skeleton + 16 > attrs)
        return false;
    const auto shapes = result.Shapes();
    const auto first = Read(west.room, west.Shapes() + 8);
    if (shapes + 16 + 2 * (first + parts.size()) > attrs ||
        Read(room, shapes + 8) != first + parts.size())
        return false;
    constexpr std::array<size_t, 9> Strides{12, 3, 0, 4, 4, 0, 0, 0, 0};
    const auto original = west.Chunk(Attributes);
    size_t added = 0;
    for (size_t i = 0; i < parts.size(); ++i) {
        const auto shape = shapes + Read(room, shapes + 16 + 2 * (first + i), 2);
        if (shape + ShapeSize > attrs || Read(room, shape + IndexCount, 2) != parts[i].vertices.size())
            return false;
        for (size_t channel : {Position, Normal, Color, UV}) {
            const auto bytes = Read(west.room, original + 12 + 8 * channel);
            if (Read(room, shape + 36 + channel * 28) != bytes + added * Strides[channel])
                return false;
        }
        added += parts[i].vertices.size();
    }
    for (size_t channel = 0; channel < Strides.size(); ++channel) {
        const auto field = 12 + 8 * channel;
        const auto size = Read(west.room, original + field);
        const auto growth = (added * Strides[channel] + 3) / 4 * 4;
        if (Read(room, attrs + field) != size + growth)
            return false;
        const auto src = west.room.begin() + original + Read(west.room, original + field + 4);
        const auto dest = room.begin() + attrs + Read(room, attrs + field + 4);
        if (!std::equal(src, src + size, dest))
            return false;
    }

    const auto old_textures = west.Chunk(TextureTable);
    const auto old_count = Read(west.room, old_textures + 8);
    const auto textures = result.Chunk(TextureTable);
    if (textures + 12 + (old_count + Imported) * TextureSize > skeleton ||
        Read(room, textures + 8) != old_count + Imported ||
        !std::equal(west.room.begin() + old_textures + 12,
                    west.room.begin() + old_textures + 12 + old_count * TextureSize,
                    room.begin() + textures + 12))
        return false;
    for (size_t i = 0; i < old_count + Imported; ++i) {
        const auto entry = textures + 12 + i * TextureSize;
        const auto offset = Read(room, entry + 16);
        if (offset > end - pixels || Read(room, entry) > end - pixels - offset)
            return false;
    }
    const auto old_pixels = west.Chunk(Pixels);
    const auto old_end = west.start + Read(west.room, west.start + 4);
    return old_end - old_pixels <= end - pixels &&
           std::equal(west.room.begin() + old_pixels, west.room.begin() + old_end, room.begin() + pixels);
}

void PlaceActors(Bytes& room, const Bytes& south) {
    // West's room descriptor translates the mesh +400 on X. Preserve the
    // South records' actor IDs, day flags and parameters.
    const float offset_x = static_cast<std::int16_t>(Read(room, 0x9c, 2));
    constexpr unsigned StreetYaw = 315;
    const auto add = [&](size_t index, Point p) {
        const auto start = room.size();
        Append(room, south, RoomBase + Read(south, ActorCommand + 4) + index * ActorSize, ActorSize);
        Put(room, start + 2, std::lround(p.x + offset_x), 2);
        Put(room, start + 4, std::lround(p.y), 2);
        Put(room, start + 6, std::lround(p.z), 2);
        Put(room, start + 10, (StreetYaw << 7) | (Read(room, start + 10, 2) & 127), 2);
        ++room[ActorCommand + 1];
    };
    const size_t start = RoomBase + Read(room, ActorCommand + 4);
    const size_t size = room[ActorCommand + 1] * ActorSize;
    const size_t dest = room.size();
    room.resize(dest + size);
    std::copy_n(room.data() + start, size, room.data() + dest);
    Put(room, ActorCommand + 4, dest - RoomBase);
    for (size_t actor : {Cow, Banker}) {
        const auto record = RoomBase + Read(south, ActorCommand + 4) + actor * ActorSize;
        const auto coord = [&](size_t offset) {
            return float(static_cast<std::int16_t>(Read(south, record + offset, 2)));
        };
        add(actor, ToRoom(Furniture({coord(2), coord(4), coord(6)}, CounterDepth)));
    }
    // The sign is last, even when Classic Bomber Locations removes the crate and hider.
    const auto sign = room.size();
    add(south[ActorCommand + 1] - 1, ToRoom({SignCenter, SignHeight - Landing, -5}));
    // En_Talk uses X rotation as a one-based attention range selector.
    // Match the Bomb Shop, Trading Post and Curiosity Shop (100 units).
    constexpr size_t RotationX = 8;
    constexpr U32 ShopAttention = 7, DayFlags = 0x7f;
    Put(room, sign + RotationX, (ShopAttention << 7) | (Read(room, sign + RotationX, 2) & DayFlags), 2);
}

// The other districts bake independent views of the tower into their rooms.
// Collapse only bank triangles in place so no stream or texture offsets move.
void HideFaces(Bytes& room, size_t model, size_t mesh,
               std::initializer_list<std::pair<size_t, size_t>> spans) {
    const Model tower{room, model};
    const auto shape = tower.Shape(mesh);
    const auto start = tower.IndexBase(shape);
    const size_t triangle = Read(room, shape + 340) == 0x1401 ? 3 : 6;
    for (const auto& [first, end] : spans)
        std::fill(room.begin() + start + first * triangle, room.begin() + start + end * triangle, 0);
}

void ClearSideViews(Bytes& west, Bytes& east) {
    // Only the projecting stonework, desk, brackets and rupee sign are
    // visible from these angles. The tower sides are already continuous.
    constexpr size_t WestWood = 4, WestStone = 10, WestSign = 41;
    constexpr size_t EastWood = 19, EastStone = 2, EastSign = 40;
    HideFaces(west, WestModel, WestWood, {{323, 335}});
    HideFaces(west, WestModel, WestStone, {{12, 28}});
    HideFaces(west, WestModel, WestSign, {{0, 38}});
    HideFaces(east, EastModel, EastWood, {{248, 256}});
    HideFaces(east, EastModel, EastStone, {{0, 8}, {108, 112}});
    HideFaces(east, EastModel, EastSign, {{0, 38}});
}

struct TowerView {
    size_t model, wall, slope, markings;
    U32 center_u;
    std::array<size_t, 4> wall_edges; // Bottom pair, then top pair.
    std::array<size_t, 4> slope_edges; // Top and bottom on each side.
    std::array<size_t, 6> arch_edges; // Ground, ledge and upper arch pairs.
};

constexpr TowerView SouthView{SouthModel, 28, 29, 39, 6904, {584, 585, 595, 586},
                              {193, 195, 198, 199}, {436, 434, 435, 384, 325, 385}};
constexpr TowerView NorthView{NorthModel, 18, 19, 52, 7091, {40, 41, 47, 42},
                              {39, 41, 43, 44}, {30, 25, 27, 16, 1, 17}};

void JoinTower(Bytes& room, const TowerView& view, Model south) {
    // Continue the stone courses and mirror the sloped trim. North's wall
    // uses a different UV scale, but the painted arches share South's scale.
    const Model tower{room, view.model};
    constexpr float TowerCenter = -280.f;
    const auto join = [&](size_t mesh, size_t vertex, U32 u, U32 light) {
        const auto shape = tower.Shape(mesh);
        Put(room, tower.Stream(shape, Position) + vertex * 12, std::bit_cast<U32>(TowerCenter));
        Put(room, tower.Stream(shape, UV) + vertex * 4, u, 2);
        Put(room, tower.Stream(shape, Color) + vertex * 4, light * 0x010101, 3);
    };
    for (size_t i = 0; i < view.wall_edges.size(); ++i)
        join(view.wall, view.wall_edges[i], view.center_u, i < 2 ? 50 : 128);
    join(view.slope, view.slope_edges[0], 43, 65);
    join(view.slope, view.slope_edges[1], 43, 128);
    join(view.slope, view.slope_edges[2], 5426, 65);
    join(view.slope, view.slope_edges[3], 5426, 128);

    // Use the intact side of South's tower for the center seam in both views.
    constexpr std::array<size_t, 3> ArchDonors{412, 411, 327};
    const auto shape = tower.Shape(view.markings);
    const auto source = south.Shape(SouthView.markings);
    for (size_t i = 0; i < view.arch_edges.size(); ++i) {
        const auto vertex = view.arch_edges[i];
        Put(room, tower.Stream(shape, Position) + vertex * 12, std::bit_cast<U32>(TowerCenter));
        for (size_t channel : {UV, Color}) {
            const auto donor = south.Stream(source, channel) + ArchDonors[i / 2] * 4;
            Put(room, tower.Stream(shape, channel) + vertex * 4, Read(south.room, donor));
        }
    }
}

void CloseNorthView(Bytes& north, Model south) {
    constexpr size_t Shop = 1, FurnitureMesh = 3, Ceiling = 9, Surround = 17, Floor = 24;
    HideFaces(north, NorthModel, Shop, {{0, 406}});
    HideFaces(north, NorthModel, FurnitureMesh, {{88, 106}, {152, 180}, {277, 329}, {333, 337}});
    HideFaces(north, NorthModel, Ceiling, {{121, 125}});
    HideFaces(north, NorthModel, Surround, {{12, 68}});
    HideFaces(north, NorthModel, NorthView.wall, {{90, 98}});
    HideFaces(north, NorthModel, Floor, {{47, 51}, {55, 59}});
    JoinTower(north, NorthView, south);
}

void CloseStorefront(Bytes& room) {
    constexpr size_t Shop = 1, FurnitureMesh = 10, Ceiling = 14, Surround = 27, Floor = 31;
    HideFaces(room, SouthModel, Shop, {{0, 406}});
    HideFaces(room, SouthModel, FurnitureMesh, {{459, 477}, {937, 965}, {1664, 1716}, {1733, 1737}});
    HideFaces(room, SouthModel, Ceiling, {{289, 293}});
    HideFaces(room, SouthModel, Surround, {{0, 8}, {35, 43}, {155, 163}, {245, 261}, {349, 357}, {477, 485}});
    HideFaces(room, SouthModel, SouthView.wall, {{267, 275}});
    HideFaces(room, SouthModel, Floor, {{103, 107}, {111, 115}});
    JoinTower(room, SouthView, {room, SouthModel});

    // Drop the cow, banker and final sign. Only the optional crate and
    // Bomber lie between them. Keep the alternate setups untouched.
    const auto actors = RoomBase + Read(room, ActorCommand + 4);
    const size_t sign = room[ActorCommand + 1] - 1;
    std::copy(room.begin() + actors + (Banker + 1) * ActorSize,
              room.begin() + actors + sign * ActorSize, room.begin() + actors + Cow * ActorSize);
    room[ActorCommand + 1] -= 3;
}

void CloseCollision(Bytes& scene) {
    constexpr size_t CollisionCommand = 0x38, FaceSize = 20;
    const auto header = RoomBase + Read(scene, CollisionCommand + 4);
    const auto faces = RoomBase + Read(scene, header + 28);
    const auto count = Read(scene, header + 16, 2);
    // The pavement and sloped roof already span the opening. Extend the
    // wall to the opposite jamb using the existing flat plane at Z = -1253.
    constexpr size_t FlatWall = 480, UpperWall = 588, LowerWall = 590;
    const auto wall = [&](size_t face, size_t a, size_t b, size_t c) {
        const auto dest = faces + face * FaceSize;
        std::copy_n(scene.begin() + faces + FlatWall * FaceSize, FaceSize, scene.begin() + dest);
        Put(scene, dest + 2, a, 2);
        Put(scene, dest + 4, b, 2);
        Put(scene, dest + 6, c, 2);
    };
    wall(UpperWall, 408, 511, 510);
    wall(LowerWall, 408, 510, 411);

    // Remove the facade, counter, interior and interaction barriers.
    // Compact only the active records, keeping every later table in place.
    size_t kept = 0;
    for (size_t i = 0; i < count; ++i) {
        if ((i >= 537 && i < 556) || (i >= 591 && i < 604) ||
            (i >= 658 && i < 666) || (i >= 701 && i < 707))
            continue;
        if (kept != i)
            std::copy_n(scene.begin() + faces + i * FaceSize, FaceSize,
                        scene.begin() + faces + kept * FaceSize);
        ++kept;
    }
    Put(scene, header + 16, kept, 2);
}
} // namespace

bool PrepareSchedule(Bytes& schedule) {
    // Both rewards share a baked South map with a pin on the old counter.
    // Map 82 highlights West without pointing at a different shop.
    constexpr size_t Wallet = 0x1580, HeartPiece = 0x15dc;
    constexpr size_t Location = 12, Description = 36, Map = 49;
    constexpr U32 SouthLabel = 0x5086, WestLabel = 0x508d;
    constexpr unsigned SouthBankMap = 30, WestDistrictMap = 82;
    if (schedule.size() != 14896 || Read(schedule, 0) != 0x01646373)
        return false;
    for (const auto event : {Wallet, HeartPiece}) {
        if (Read(schedule, event) != (event == Wallet ? 0x4fdcu : 0x4fddu) ||
            Read(schedule, event + Description) != (event == Wallet ? 0x516cu : 0x516du) ||
            Read(schedule, event + Location) != SouthLabel || schedule[event + Map] != SouthBankMap)
            return false;
    }
    for (const auto event : {Wallet, HeartPiece}) {
        Put(schedule, event + Location, WestLabel);
        schedule[event + Map] = WestDistrictMap;
    }
    return true;
}

bool Prepare(Bytes& west, Bytes& south_room, Bytes& south_scene, Bytes& north_room, Bytes& east_room) {
    constexpr size_t WestSize = 1027624, SouthSize = 987980, SceneSize = 60784;
    constexpr std::uint64_t WestHash = 0x9890a94f890d4af2ULL, ClearedWestHash = 0xf4723c37d18dd782ULL;

    // Japan Rev 1 differs at 0x11ba and 0xde72, outside the edited collision records.
    // Verify both complete scenes and require the output paired with the input.
    struct SceneHashes {
        std::uint64_t original, closed;
    };
    constexpr std::array scenes{
        SceneHashes{0x92909e09a4a6c657ULL, 0xe469394a5d9ab1c9ULL}, // USA and Europe
        SceneHashes{0x376a53700f119b1bULL, 0xad0042c4a68f2b71ULL}, // Japan
    };

    // Classic Bomber Locations appends actor lists in North and East and
    // removes two actors in South. Only accept complete, matching layouts.
    struct Layout {
        size_t north_size, east_size;
        std::uint64_t south, north, east;
        std::uint64_t closed_south, closed_north, closed_east;
    };
    constexpr Layout Original{1107340, 970480,
                              0x713e980bef19108bULL, 0x3a90c41176f40f1eULL, 0x022a276e3ac3086bULL,
                              0x6122572d3f0136d3ULL, 0x4b77182253081366ULL, 0x06aa9fe59dc68453ULL};
    constexpr Layout MovedBombers{1107868, 971504,
                                  0xbd26f1daf15fa02bULL, 0x64840a204909f07fULL, 0x2d6fa919cbd57470ULL,
                                  0xa2d36132a13429ccULL, 0x5336ce580d289667ULL, 0x4be9f4fc49a59208ULL};

    // Work on private copies until every view and the collision pass.
    Bytes room = west, south = south_room, scene = south_scene;
    Bytes north = north_room, east = east_room;
    const auto hash = [](const Bytes& bytes) { return Hash(bytes, 0, bytes.size()); };
    if (!SceneResources::Unpack(room, WestSize) || hash(room) != WestHash ||
        !SceneResources::Unpack(south, SouthSize) || !SceneResources::Unpack(scene, SceneSize))
        return false;
    const auto expected = std::ranges::find(scenes, hash(scene), &SceneHashes::original);
    if (expected == scenes.end())
        return false;
    const auto source = hash(south);
    const auto& layout = source == MovedBombers.south ? MovedBombers : Original;
    if (source != layout.south || !SceneResources::Unpack(north, layout.north_size) ||
        hash(north) != layout.north || !SceneResources::Unpack(east, layout.east_size) ||
        hash(east) != layout.east)
        return false;

    ClearSideViews(room, east);
    CloseNorthView(north, {south, SouthModel});
    if (hash(room) != ClearedWestHash || hash(north) != layout.closed_north ||
        hash(east) != layout.closed_east)
        return false;
    WidenOpening(room);
    const Model original{room, WestModel};
    const auto parts = Storefront(original, {south, SouthModel});
    auto result = BuildRoom(original, parts);
    if (!ValidGeneratedModel(original, {result, WestModel}, parts))
        return false;
    PlaceActors(result, south);
    CloseStorefront(south);
    CloseCollision(scene);
    if (hash(south) != layout.closed_south || hash(scene) != expected->closed)
        return false;
    west = std::move(result);
    south_room = std::move(south);
    south_scene = std::move(scene);
    north_room = std::move(north);
    east_room = std::move(east);
    return true;
}
} // namespace MM3D::ClassicBank
