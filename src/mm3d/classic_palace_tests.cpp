// SPDX-License-Identifier: GPL-2.0-or-later
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include "mm3d/classic_deku_palace.h"

namespace {
using namespace MM3D::ResourceBytes;
using MM3D::ClassicDekuPalace::Prepare;

void Check(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}

void CheckBeanSeller() {
    using MM3D::ClassicDekuPalace::RemoveShortcutHint;
    constexpr U32 row = 16, start = row + 20;
    Bytes data(start);
    Put(data, 0, 0x47534d47);
    Put(data, 8, 1);
    Put(data, 12, 2);
    Put(data, row, 0x936, 2);
    Put(data, row + 12, start);
    data.insert(data.end(), {'p', 'a', 'd', 0x7f, 0x31, 0, 1, 0, 0x7f, 0, 2, 0});
    const Bytes advice{0x7f, 0, 0x3a, 0, 11, 0, 'w', 'a', 't', 'e', 'r', 0x7f,
                       0x31, 0, 0, 0, 0x7f, 0, 0, 0};
    data.insert(data.end(), advice.begin(), advice.end());
    Put(data, row + 16, data.size() - start);
    data.push_back(0xab);
    auto expected = data;
    Check(!RemoveShortcutHint(data, 4) && data == expected, "wrong language changed");
    std::copy(advice.begin(), advice.end(), expected.begin() + start);
    std::fill(expected.begin() + start + advice.size(), expected.end() - 1, 0);
    Put(expected, row + 16, advice.size());
    Check(RemoveShortcutHint(data, 2) && data == expected, "keep only the watering advice");
    Check(!RemoveShortcutHint(data, 2) && data == expected, "single page changed");
}

void CheckGrass(const Bytes& cave, Bytes& expected) {
    // Derive the floor streams from shape 3, independently of the patch offsets.
    const auto shape = 0x343c + 3 * 348;
    const auto attributes = 96 + Read(cave, 96 + 0x3c);
    const auto positions = attributes + Read(cave, attributes + 16) + Read(cave, shape + 36);
    const auto colors = attributes + Read(cave, attributes + 40) + Read(cave, shape + 120);
    const auto uv = attributes + Read(cave, attributes + 48) + Read(cave, shape + 148);
    const auto indices = 96 + Read(cave, 96 + 0x40) + 2 * Read(cave, shape + 346, 2);
    using Point = std::pair<float, float>;
    const auto point = [&](size_t i) {
        const auto p = positions + 12 * i;
        return Point{std::bit_cast<float>(Read(cave, p)), std::bit_cast<float>(Read(cave, p + 8))};
    };
    const Point center{383.5f, -324.25f};
    for (auto i : {118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 130, 131, 315, 316, 317}) {
        Check(point(i) == center, "open grass rim");
        Put(expected, positions + 12 * i, std::bit_cast<U32>(center.first));
        Put(expected, positions + 12 * i + 8, std::bit_cast<U32>(center.second));
        Put(expected, colors + 4 * i, Read(expected, colors + 4 * 97));
    }
    for (auto [floor, path] : {std::pair{305, 303}, {306, 302}, {310, 314}}) {
        Check(point(floor) == point(path) &&
                  Read(cave, uv + 4 * floor) == Read(cave, uv + 4 * path),
              "grass does not meet the path");
        Put(expected, uv + 4 * path, Read(cave, uv + 4 * floor));
    }
    const auto uv_scale = std::bit_cast<float>(Read(cave, shape + 152));
    // Shared edges use separate vertices at UV seams. Match by position.
    std::map<Point, U32> texture;
    std::map<Point, int> edges;
    unsigned triangles = 0;
    for (unsigned i = 0; i < Read(cave, shape + 344, 2); i += 3) {
        const auto vertex = [&](unsigned j) { return Read(cave, indices + 2 * (i + j % 3), 2); };
        for (unsigned j = 0; j < 3; ++j) {
            if (i >= 756 && i < 897) {
                const auto at = uv + 4 * vertex(j);
                const auto value = Read(cave, at);
                for (unsigned axis : {0, 2}) {
                    const auto coord = static_cast<std::int16_t>(Read(cave, at + axis, 2)) * uv_scale;
                    Check(coord >= -124.f / 128 && coord <= -4.f / 128, "grass samples tile border");
                }
                const auto entry = texture.emplace(point(vertex(j)), value);
                Check(entry.first->second == value, "grass texture seam");
                Put(expected, at, value);
            }
            if (point(vertex(j)) != center)
                continue;
            const auto a = point(vertex(j + 1)), b = point(vertex(j + 2));
            if (a == center || b == center)
                continue;
            Check((a.second - center.second) * (b.first - center.first) >
                      (a.first - center.first) * (b.second - center.second), "inverted grass");
            ++edges[a];
            --edges[b];
            ++triangles;
        }
    }
    Check(triangles == 12 && edges.size() == 12, "missing grass triangles");
    for (const auto& edge : edges)
        Check(edge.second == 0, "gap between grass triangles");
}

void CheckScenes(const std::filesystem::path& root) {
    const auto load = [&](const char* name) {
        std::ifstream stream(root / name, std::ios::binary);
        Check(stream.good(), "missing room");
        return Bytes(std::istreambuf_iterator<char>(stream), {});
    };
    auto scene = load("kakusiana_info.zsi");
    auto cave = load("kakusiana_12_info.zsi");
    auto palace = load("z2_22dekucity_0_info.zsi");
    const auto garden = load("z2_22dekucity_1_info.zsi");
    auto original = scene;
    Check(MM3D::SceneResources::Unpack(original, 175920), "grotto scene");
    auto expected_cave = cave;
    auto expected_palace = palace;
    palace.back() ^= 1;
    Check(!Prepare(scene, cave, palace) && cave == expected_cave && scene == original,
          "partial shortcut change on incompatible room");
    palace.back() ^= 1;
    Check(Prepare(scene, cave, palace), "unrecognized scenes");

    const auto faces = 16 + Read(original, 0x2395c + 28);
    unsigned shortcut = 0, regular = 0;
    for (size_t i = 0; i < Read(original, 0x2395c + 16, 2); ++i) {
        const auto at = faces + 20 * i;
        if (Read(original, at, 2) == 35)
            ++regular;
        if (Read(original, at, 2) == 44) {
            ++shortcut;
            Put(original, at, 14, 2);
            Put(original, at + 16, std::bit_cast<U32>(-103.f));
            for (size_t offset : {2, 4, 6}) {
                const auto vertex = Read(original, at + offset, 2) & 0x1fff;
                Put(original, 16 + Read(original, 0x2395c + 24) + vertex * 6 + 2, 103, 2);
            }
        }
    }
    Check(regular == 4 && shortcut == 4 && scene == original, "unexpected collision edits");

    // Read index ranges from the four actual primitive records.
    for (unsigned shape = 26; shape < 30; ++shape) {
        const auto at = 0x343c + shape * 348;
        Check(Read(cave, at + 320, 2) == shape - 16, "wrong warp bone");
        const auto start = 96 + Read(cave, 96 + 0x40) + 2 * Read(cave, at + 346, 2);
        std::fill_n(expected_cave.begin() + start, Read(cave, at + 344, 2), 0);
    }
    CheckGrass(cave, expected_cave);
    const auto chest = 16 + Read(cave, 0x44) + 16 * expected_cave[0x41];
    Check(chest == expected_cave.size() && cave.size() == chest + 16 &&
              cave[0x41] == expected_cave[0x41] + 1, "missing chest actor");
    Check(Read(cave, chest, 2) == 0x6006 && Read(cave, chest + 14, 2) == 0x5527,
          "expected small five-nut chest with flag 7");
    Check(Read(cave, chest + 2, 2) == 4145 && Read(cave, chest + 4, 2) == 103 &&
              Read(cave, chest + 6, 2) == 1341 && Read(cave, chest + 10, 2) >> 7 == 324,
          "chest should face the path from the former pad");
    ++expected_cave[0x41];
    Check(std::equal(expected_cave.begin(), expected_cave.end(), cave.begin()),
          "regular pad, sign, butterflies or existing chest changed");
    const auto hole = [](const Bytes& room, unsigned index, unsigned params) {
        const auto at = 16 + Read(room, 0x44) + index * 16;
        return Read(room, at, 2) == 0x43 && Read(room, at + 14, 2) == params;
    };
    Check(hole(garden, 27, 0x306) && hole(palace, 43, 0x305), "unexpected hole locations");
    expected_palace[0x41] = 43;
    Check(palace == expected_palace, "extra actors changed");
}
} // namespace

int main(int argc, char** argv) {
    CheckBeanSeller();
    Bytes a, b, c;
    Check(!Prepare(a, b, c), "empty rooms accepted");
    for (int i = 1; i < argc; ++i)
        CheckScenes(argv[i]);
}
