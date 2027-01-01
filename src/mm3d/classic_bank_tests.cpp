// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include "mm3d/classic_bank.h"
#include "mm3d/classic_bank_dialogue.h"
#include "mm3d/classic_bomber_locations.h"
#include "mm3d/scene_resources.h"

namespace {
using namespace MM3D::ResourceBytes;
using MM3D::ClassicBank::Prepare;

void Check(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

// Exercise the runtime guard in CI without distributing the player's rooms.
void CheckPackedStreams() {
    constexpr size_t attrs = 16;
    constexpr size_t indices = attrs + 84 + 24 + 8 + 8 + 8;
    Bytes room(indices);
    Put(room, attrs, 0x72746176); // vatr
    Put(room, attrs + 4, indices - attrs);
    Put(room, attrs + 8, 2);
    constexpr std::array<U32, 9> lengths{24, 8, 0, 8, 8, 0, 0, 0, 0};
    U32 cursor = 84;
    for (size_t i = 0; i < lengths.size(); ++i) {
        Put(room, attrs + 12 + 8 * i, lengths[i]);
        Put(room, attrs + 16 + 8 * i, cursor);
        cursor += lengths[i];
    }
    const auto valid = [&] { return MM3D::SceneResources::ValidPackedVertexStreams(room, attrs, indices); };
    Check(valid(), "rejected padded normals");
    Put(room, attrs + 20, 6); // Two three-byte normals, padding missing from the length.
    Check(!valid(), "accepted two-byte color and UV shift");
    Put(room, attrs + 20, 8);
    Put(room, attrs + 40, 120);
    Check(!valid(), "accepted incorrect color offset");
    Put(room, attrs + 40, 116);
    Put(room, attrs + 44, 0xffffffff);
    Check(!valid(), "accepted UV overrun");
    Put(room, attrs + 44, 8);
    Check(valid(), "stream fixture did not reset");
    room.pop_back();
    Check(!valid(), "accepted truncated buffer");
}

// Read back the generated model independently of the patch writer.
void CheckModel(const Bytes& room) {
    const auto descriptor = 16 + Read(room, 0x3c);
    const auto entry = 16 + Read(room, descriptor + 4);
    const auto model = 16 + Read(room, entry + 8);
    Check(Read(room, model) == 0x20626d63 && model + Read(room, model + 4) + 2 == descriptor,
          "invalid CMB extent");
    Check(Read(room, descriptor + 8) == descriptor - 18, "wrong end of room mesh list");
    const auto skel = model + Read(room, model + 52);
    const auto shapes = skel + Read(room, skel + 12);
    const auto attrs = model + Read(room, model + 60);
    const auto indices = model + Read(room, model + 64);
    const auto pixels = model + Read(room, model + 68);
    Check(Read(room, skel + 24) == 52 && Read(room, shapes + 8) == 52, "wrong mesh count");
    Check(attrs + Read(room, attrs + 4) == indices && indices + 2 * Read(room, model + 32) <= pixels,
          "bad vertex or index buffer");
    // Reading by consecutive lengths must agree with the explicit offsets
    // for the entire room, even when three-byte normals require padding.
    size_t cursor = 84;
    for (size_t channel = 0; channel < 9; ++channel) {
        const auto field = attrs + 12 + 8 * channel;
        Check(Read(room, field + 4) == cursor, "inconsistent vertex stream offset");
        cursor += Read(room, field);
        Check(cursor % 4 == 0, "vertex stream length omits alignment padding");
    }
    Check(attrs + cursor == indices, "vertex stream lengths do not cover the buffer");
    const auto textures = model + Read(room, model + 48);
    const auto materials = model + Read(room, model + 44);
    Check(Read(room, textures + 8) == 47 && Read(room, materials + 8) == 47, "bad material count");
    for (unsigned i = 0; i < 47; ++i) {
        const auto tex = textures + 12 + 36 * i;
        Check(pixels + Read(room, tex + 16) + Read(room, tex) <= descriptor - 2, "texture overrun");
    }
    for (unsigned i = 0; i < 52; ++i) {
        const auto mesh = skel + 32 + 12 * i;
        const auto id = Read(room, mesh, 2);
        Check(id < 52 && room[mesh + 2] < 47, "bad shape or material");
        const auto shape = shapes + Read(room, shapes + 16 + 2 * id, 2);
        Check(Read(room, shape) == 0x64706573, "missing sepd");
        if (id < 44)
            continue;
        const auto pos = attrs + Read(room, attrs + 16) + Read(room, shape + 36);
        const auto start = indices + 2 * Read(room, shape + 346, 2);
        const auto count = Read(room, shape + 344, 2);
        Check(count && count % 3 == 0 && start + count * 2 <= pixels, "bad triangle list");
        const auto normals = attrs + Read(room, attrs + 24) + Read(room, shape + 64);
        Check(normals + 3 * count <= attrs + Read(room, attrs + 24) + Read(room, attrs + 20),
              "bank normals overrun their stream");
        const auto colors = attrs + Read(room, attrs + 40) + Read(room, shape + 120);
        float min_depth = 999, max_depth = -999;
        float beam_bottom = 239, beam_top = 0;
        float previous_x = 0, previous_v = 0;
        const auto uv = attrs + Read(room, attrs + 48) + Read(room, shape + 148);
        const auto uv_scale = std::bit_cast<float>(Read(room, shape + 152));
        for (unsigned j = 0; j < count; ++j) {
            const auto index = Read(room, start + 2 * j, 2);
            const auto vertex = pos + 12 * index;
            Check(vertex + 12 <= attrs + Read(room, attrs + 16) + Read(room, attrs + 12),
                  "vertex outside position stream");
            const auto coord = [&](unsigned off) { return std::bit_cast<float>(Read(room, vertex + off)); };
            Check(std::abs(coord(0) + 1958.5f) < 170 && std::abs(coord(8) + 441.5f) < 170 &&
                      coord(4) >= 104 && coord(4) <= 239, "geometry outside storefront");
            const float depth = (coord(0) - coord(8) + 1517.f) * 0.70710678f;
            min_depth = std::min(min_depth, depth);
            max_depth = std::max(max_depth, depth);
            if (id == 49 && j < 36) {
                Check(std::abs(depth - 2.f) < 0.01f, "beam must sit inside the plaster");
                if (coord(4) == 218)
                    Check(Read(room, colors + index * 4) == 0xff6c6c6c,
                          "upper beam lost lottery door lighting");
            }
            if (id == 49 && coord(4) > 105) { // Frame above the landing
                beam_bottom = std::min(beam_bottom, coord(4));
                beam_top = std::max(beam_top, coord(4));
                // Each strip starts with the two ends of its upper edge.
                if (j < 36 && j % 6 < 2) {
                    const float x = (coord(0) + coord(8) + 2400.f) * 0.70710678f;
                    const auto n = normals + index * 3;
                    Check(std::int8_t(room[n]) == -90 && room[n + 1] == 0 && room[n + 2] == 90,
                          "upper beam normals must face the street");
                    const float v = Read(room, uv + index * 4 + 2, 2) * uv_scale * 128;
                    if (j % 6 == 1)
                        Check(std::abs(std::abs(x - previous_x) - std::abs(v - previous_v)) < 0.05f,
                              "stretched beam carving");
                    previous_x = x;
                    previous_v = v;
                }
            }
        }
        if (id == 49)
            Check(beam_bottom == 193 && beam_top - beam_bottom == 25 && std::abs(min_depth - 2.f) < 0.01f,
                  "bank opening moved or beam no longer matches shop doors");
        if (id == 50 || id == 51)
            Check(std::abs(min_depth) < 0.01f && std::abs(max_depth - 2.7f) < 0.01f,
                  "brick and paving must span the full recess");
    }
}

void CheckSchedule(Bytes schedule) {
    const auto original = schedule;
    auto wrong = schedule;
    wrong[0x15dc + 49] = 0xff;
    const auto before = wrong;
    Check(!MM3D::ClassicBank::PrepareSchedule(wrong) && wrong == before,
          "changed one reward when the other was unsupported");
    Check(MM3D::ClassicBank::PrepareSchedule(schedule), "unsupported bank events");
    for (size_t event : {0x1580, 0x15dc}) {
        Check(Read(schedule, event + 12) == 0x508d && schedule[event + 49] == 82,
              "wrong district or map for bank reward");
        Put(schedule, event + 12, 0x5086);
        schedule[event + 49] = 30;
    }
    Check(schedule == original, "changed unrelated notebook data");
}

void CheckNotebookFixtures() {
    Bytes schedule(14896);
    Put(schedule, 0, 0x01646373);
    for (size_t i = 0; i < 2; ++i) {
        const auto event = 0x1580 + i * 92;
        Put(schedule, event, 0x4fdc + i);
        Put(schedule, event + 12, 0x5086);
        Put(schedule, event + 36, 0x516c + i);
        schedule[event + 49] = 30;
    }
    CheckSchedule(schedule);

    namespace Bank = MM3D::ClassicBank;
    namespace Fan = MM3D::FanText;
    const auto check = [](unsigned slot, Fan::Language language) {
        using MM3D::ClassicBombers::Dialogue::Encode;
        const auto advice = Bank::Directions(slot, language);
        Check(!advice.empty(), "missing bank directions");
        const std::string prefix = "Hello!\f", suffix = "\fGoodbye!";
        const auto encode = [&](const std::string& middle) {
            const auto text = prefix + middle + suffix;
            auto bytes = Encode({Bank::BomberAdvice, text, true}, slot == 1);
            // The game uses advance mode 1 on these two pages.
            for (size_t i = 0; i + 8 <= bytes.size(); i += 2)
                if (Read(bytes, i) == 0x31 && Read(bytes, i + 4) == 0x2007f)
                    bytes[i + 2] = 1;
            return bytes;
        };
        const auto message = encode(std::string(300, 'a'));
        Bytes data(36);
        Put(data, 0, 0x47534d47);
        Put(data, 8, 1);
        Put(data, 12, slot);
        Put(data, 16, Bank::BomberAdvice, 2);
        Put(data, 28, 36);
        Put(data, 32, message.size());
        data.insert(data.end(), message.begin(), message.end());
        auto truncated = data;
        truncated.pop_back();
        Check(!Bank::PrepareDirections(truncated, slot, language), "accepted truncated advice");
        const auto expected = encode(std::string(advice));
        Check(Bank::PrepareDirections(data, slot, language) && Read(data, 32) == expected.size() &&
                  std::equal(expected.begin(), expected.end(), data.begin() + 36),
              "bank advice lost page formatting or surrounding dialogue");
    };
    for (const auto& archive : MM3D::ClassicBombers::Archives)
        check(archive.language, Fan::Off);
    for (unsigned lang = 1; lang < Fan::Count; ++lang)
        check(2, static_cast<Fan::Language>(lang));
}

void CheckSouth(const Bytes& room, const Bytes& original, const Bytes& scene) {
    const auto model = 0x134;
    const auto attrs = model + Read(room, model + 60);
    const auto indices = model + Read(room, model + 64);
    const auto pixels = model + Read(room, model + 68);
    const auto actors = 16 + Read(room, 0x4c);
    Check(room.size() == original.size() && MM3D::SceneResources::ValidPackedVertexStreams(room, attrs, indices),
          "South vertex streams changed size");
    Check(std::equal(room.begin() + model, room.begin() + attrs + 84, original.begin() + model) &&
              std::equal(room.begin() + pixels, room.begin() + actors + 50 * 16, original.begin() + pixels) &&
              std::equal(room.begin() + actors + 55 * 16, room.end(), original.begin() + actors + 55 * 16),
          "modified South tables, textures, nearby actors or alternate setups");
    Check(room[0x49] == 52 && Read(room, actors + 50 * 16, 2) == 0x5b &&
              Read(room, actors + 51 * 16, 2) == 0x20e, "lost the original crate or hider");
    const auto header = 16 + Read(scene, 0x3c);
    const auto points = 16 + Read(scene, header + 24);
    const auto faces = 16 + Read(scene, header + 28);
    const auto count = Read(scene, header + 16, 2);
    Check(count == 685, "unexpected collision face count");
    int area = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto face = faces + 20 * i;
        std::array<int, 3> x{}, y{}, z{};
        for (size_t j = 0; j < 3; ++j) {
            const auto vertex = points + 6 * (Read(scene, face + 2 + j * 2, 2) & 0x1fff);
            x[j] = std::int16_t(Read(scene, vertex, 2));
            y[j] = std::int16_t(Read(scene, vertex + 2, 2));
            z[j] = std::int16_t(Read(scene, vertex + 4, 2));
            Check(!(x[j] > -374 && x[j] < -186 && z[j] < -1253 && z[j] >= -1303 &&
                    y[j] >= 100 && y[j] <= 256), "invisible bank obstruction");
        }
        if (Read(scene, face, 2) == 15 && z[0] == -1253 && z[1] == -1253 && z[2] == -1253) {
            Check(std::int16_t(Read(scene, face + 12, 2)) == -32767 &&
                      std::bit_cast<float>(Read(scene, face + 16)) == -1253.f, "bad wall plane");
            area += (y[1] - y[0]) * (x[2] - x[0]) - (x[1] - x[0]) * (y[2] - y[0]);
        }
    }
    Check(area == 2 * 466 * 100, "incomplete tower collision");
}

void CheckArchive(const std::filesystem::path& path, MM3D::FanText::Language fan) {
    std::ifstream input(path, std::ios::binary);
    Check(input.good(), "missing message archive");
    Bytes data(std::istreambuf_iterator<char>(input), {});
    const auto original = data;
    const auto slot = Read(data, 12);
    Check(MM3D::ClassicBank::PrepareDirections(data, slot, fan), "bank directions did not fit");
    Check(data.size() == original.size(), "archive grew");
    for (size_t i = 0; i < Read(data, 8); ++i) {
        const auto row = 16 + 20 * i;
        if (Read(data, row, 2) != MM3D::ClassicBank::BomberAdvice)
            continue;
        const auto start = Read(data, row + 12), size = Read(data, row + 16);
        const auto old_size = Read(original, row + 16);
        Check(size <= old_size && Read(data, start + size - 4) == Read(original, start + old_size - 4),
              "bad hint size or ending");
        std::copy_n(original.begin() + start, old_size, data.begin() + start);
        Put(data, row + 16, old_size);
        Check(data == original, "bank directions affected other messages");
        return;
    }
    Check(false, "no bank hint");
}

// Check the distant storefront independently of the writer's room hashes.
void CheckHiddenFaces(const Bytes& room, size_t model, size_t mesh, size_t first, size_t end) {
    const auto skeleton = model + Read(room, model + 52);
    const auto shapes = skeleton + Read(room, skeleton + 12);
    const auto id = Read(room, skeleton + 32 + mesh * 12, 2);
    const auto shape = shapes + Read(room, shapes + 16 + id * 2, 2);
    const auto indices = model + Read(room, model + 64) + Read(room, shape + 346, 2) * 2;
    const size_t stride = Read(room, shape + 340) == 0x1401 ? 3 : 6;
    Check(end * 3 <= Read(room, shape + 344, 2) && indices + end * stride <= room.size() &&
              std::all_of(room.begin() + indices + first * stride, room.begin() + indices + end * stride,
                          [](auto byte) { return byte == 0; }),
          "old bank visible from an adjacent district");
}

void CheckView(const Bytes& before, const Bytes& after, size_t model) {
    const auto attrs = model + Read(before, model + 60);
    const auto pixels = model + Read(before, model + 68);
    Check(before.size() == after.size() &&
              std::equal(before.begin(), before.begin() + attrs + 84, after.begin()) &&
              std::equal(before.begin() + pixels, before.end(), after.begin() + pixels),
          "distant view changed material tables, textures or actors");
}

// Optionally pass a local extracted scenes directory. No game data ships with the tests.
void CheckRooms(const std::filesystem::path& scenes) {
    const auto load = [&](const char* name) {
        std::ifstream file(scenes / name, std::ios::binary);
        Check(file.good(), "missing room");
        return Bytes(std::istreambuf_iterator<char>(file), {});
    };
    auto west = load("z2_ichiba_0_info.zsi");
    auto south = load("z2_clocktower_0_info.zsi");
    auto scene = load("z2_clocktower_info.zsi");
    auto north = load("z2_backtown_0_info.zsi"), east = load("z2_town_0_info.zsi");
    auto old_north = north, old_east = east;
    auto old_south = south;
    const auto old_scene = scene;
    auto original = west;
    auto bad = south;
    bad.back() ^= 1;
    Check(!Prepare(west, bad, scene, north, east) && west == original && scene == old_scene,
          "modified West with unsupported source");
    bad = scene;
    bad.pop_back();
    Check(!Prepare(west, south, bad, north, east) && west == original && south == old_south,
          "partial relocation with unsupported collision");
    bad = north;
    bad.pop_back();
    Check(!Prepare(west, south, scene, bad, east) && west == original && south == old_south &&
              scene == old_scene && east == old_east, "partial relocation with truncated North");
    bad = east;
    bad.back() ^= 1;
    const auto invalid_east = bad;
    Check(!Prepare(west, south, scene, north, bad) && west == original && south == old_south &&
              scene == old_scene && north == old_north && bad == invalid_east,
          "partial relocation with modified East");
    auto unpacked = scene;
    Check(MM3D::SceneResources::Unpack(unpacked, 60784), "unpack Clock Tower scene");
    for (const size_t offset : {0x11ba, 0xde72}) {
        bad = unpacked;
        bad[offset] ^= 1;
        const auto invalid = bad;
        Check(!Prepare(west, south, bad, north, east) && bad == invalid && west == original &&
                  south == old_south && north == old_north && east == old_east,
              "accepted an unknown regional scene or partially moved the bank");
    }
    Check(Prepare(west, south, scene, north, east), "unrecognized Clock Town rooms");
    for (const size_t offset : {0x11ba, 0xde72})
        Check(Read(scene, offset, 2) == Read(unpacked, offset, 2), "regional scene bytes changed");
    Check(MM3D::SceneResources::Unpack(old_south, 987980), "unpack South");
    CheckSouth(south, old_south, scene);
    CheckSchedule(load("../layout/schedule/schedule.scd"));
    Check(MM3D::SceneResources::Unpack(old_north, 1107340) &&
              MM3D::SceneResources::Unpack(old_east, 970480), "unpack North and East");
    constexpr size_t North = 0xac, East = 0xf0, West = 0xac;
    CheckView(old_north, north, North);
    CheckView(old_east, east, East);
    CheckHiddenFaces(north, North, 1, 0, 406);
    CheckHiddenFaces(south, 0x134, 1, 0, 406);
    CheckHiddenFaces(north, North, 17, 12, 68);
    CheckHiddenFaces(east, East, 40, 0, 38);
    // Eight new meshes precede West's original translucent sign pass.
    CheckHiddenFaces(west, West, 41 + 8, 0, 38);
    CheckHiddenFaces(west, West, 4, 323, 335);
    CheckHiddenFaces(west, West, 10, 12, 28);
    auto pool = load("z2_alley_0_info.zsi");
    auto combined_west = original, combined_scene = old_scene;
    Check(MM3D::ClassicBomberLocations::Prepare(old_north, old_east, old_south, pool),
          "unsupported Bomber layout");
    const auto bomber_north = old_north, bomber_east = old_east;
    Check(Prepare(combined_west, old_south, combined_scene, old_north, old_east) &&
              combined_west == west && combined_scene == scene && old_south[0x49] == 50,
          "bank and Bomber Locations conflict");
    CheckView(bomber_north, old_north, North);
    CheckView(bomber_east, old_east, East);
    CheckHiddenFaces(old_north, North, 1, 0, 406);
    CheckHiddenFaces(old_south, 0x134, 1, 0, 406);
    CheckHiddenFaces(old_east, East, 40, 0, 38);
    Check(MM3D::SceneResources::Unpack(original, 1027624), "unpack West");
    CheckModel(west);
    for (unsigned command : {0x40, 0x48, 0x80, 0x88}) {
        const size_t old_start = 16 + Read(original, command + 4);
        const size_t start = 16 + Read(west, command + 4);
        const size_t length = original[command + 1] * (command % 16 ? 16 : 2);
        Check(start + length <= west.size() &&
                  std::equal(original.begin() + old_start, original.begin() + old_start + length,
                             west.begin() + start), "lost existing objects or actors");
    }
    const auto actors = 16 + Read(west, 0x4c);
    const auto banker = actors + 41 * 16;
    Check(west[0x49] == 43 && actors + 43 * 16 == west.size(), "wrong actor count");
    Check(Read(west, banker - 16, 2) == 0x199 && Read(west, banker, 2) == 0x10f &&
              Read(west, banker + 16, 2) == 0xe1f0, "missing cow, banker or sign");
    const auto sign = banker + 16;
    Check(Read(west, sign + 8, 2) == 0x0387 && Read(west, sign + 14, 2) == 0xfe14,
          "wrong bank sign attention range, day flags or message");
    for (size_t shop : {2, 9, 20}) {
        const auto other = actors + shop * 16;
        Check(Read(west, other, 2) == 0xe1f0 &&
                  (Read(west, other + 8, 2) >> 7) == (Read(west, sign + 8, 2) >> 7),
              "Tatl should notice the bank from the same range as nearby shops");
    }
    Check(std::int16_t(Read(west, banker + 2, 2)) == -1547 && Read(west, banker + 4, 2) == 131 &&
              std::int16_t(Read(west, banker + 6, 2)) == -457 &&
              Read(west, banker + 10, 2) == 0x9dff, "banker off counter or facing away");
    const auto patched = west;
    Check(!Prepare(west, south, scene, north, east) && west == patched, "double patch");
}
} // namespace

int main(int argc, char** argv) {
    CheckPackedStreams();
    CheckNotebookFixtures();
    Bytes unknown{1, 2, 3};
    const auto before = unknown;
    Bytes south, scene, north, east;
    Check(!Prepare(unknown, south, scene, north, east) && unknown == before, "modified unknown room");
    if (argc >= 4 && std::string_view(argv[1]) == "--dialogue") {
        const auto fan = static_cast<MM3D::FanText::Language>(std::stoul(argv[2]));
        for (int i = 3; i < argc; ++i)
            CheckArchive(argv[i], fan);
    } else {
        for (int i = 1; i < argc; ++i)
            CheckRooms(argv[i]);
    }
}
