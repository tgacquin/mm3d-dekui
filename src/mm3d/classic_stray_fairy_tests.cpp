// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include "mm3d/classic_stray_fairies.h"

namespace {
using namespace MM3D::ResourceBytes;
namespace Fairies = MM3D::ClassicStrayFairies;
using Rooms = std::array<Bytes, 4>;

void Check(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

Bytes Room(unsigned actors) {
    Bytes room(0x50 + actors * 16);
    Put(room, 0x40, 1, 1);
    Put(room, 0x41, actors, 1);
    Put(room, 0x44, 0x40);
    return room;
}

void CheckChanges(const Rooms& before, const Rooms& after) {
    auto expected = before;
    auto& [bridge, key, dragonflies, ramp] = expected;
    // Compare complete records, including the hive turn, time flags, and collectible IDs.
    bridge.insert(bridge.end(), dragonflies.end() - 16, dragonflies.end());
    dragonflies.resize(dragonflies.size() - 16);
    bridge[0x41] = 20;
    dragonflies[0x41] = 17;
    const auto position = [](Bytes& room, size_t from_end, int x, int y, int z) {
        const size_t offset = room.size() - 16 * from_end;
        Put(room, offset + 2, x, 2);
        Put(room, offset + 4, y, 2);
        Put(room, offset + 6, z, 2);
    };
    position(bridge, 1, -1110, -1598, -120);
    position(key, 3, 930, -1364, -680);
    Put(key, key.size() - 48 + 10, 0x007f, 2);
    position(ramp, 3, 1222, -315, -140);
    Check(expected == after, "unexpected room changes");
}

void CheckRooms() {
    Check(!Fairies::requested && !Fairies::enabled, "restoration must be opt-in");
    Rooms rooms{Room(19), Room(25), Room(18), Room(18)};
    auto& [bridge, key, dragonflies, ramp] = rooms;
    Put(key, key.size() - 48, 0x9a, 2);
    Put(key, key.size() - 48 + 10, 0x2d7f, 2);
    Put(key, key.size() - 34, 0x1e11, 2);
    Put(dragonflies, dragonflies.size() - 16, 0x146, 2);
    Put(dragonflies, dragonflies.size() - 2, 0x5e00, 2);
    Put(ramp, ramp.size() - 48, 0x146, 2);
    Put(ramp, ramp.size() - 34, 0x5e00, 2);
    const auto before = rooms;
    for (auto& room : rooms) {
        room[0x41]--;
        const auto invalid = rooms;
        Check(!Fairies::MoveFairies(bridge, key, dragonflies, ramp) && invalid == rooms,
              "reject partial or changed actor lists");
        room[0x41]++;
    }
    ramp[ramp.size() - 34] ^= 1;
    Check(!Fairies::MoveFairies(bridge, key, dragonflies, ramp), "reject changed fairy flags");
    ramp[ramp.size() - 34] ^= 1;
    Check(rooms == before && Fairies::MoveFairies(bridge, key, dragonflies, ramp), "move actors");
    Check(!Fairies::MoveFairies(bridge, key, dragonflies, ramp), "reject duplicate move");
    CheckChanges(before, rooms);
}

void CheckAssets(const std::filesystem::path& root) {
    const auto read = [&](const char* name) {
        std::ifstream in(root / name, std::ios::binary);
        Check(in.good(), name);
        return Bytes(std::istreambuf_iterator<char>(in), {});
    };
    const auto woodfall = read("z2_miturin_info.zsi");
    const auto snowhead = read("z2_hakugin_info.zsi");
    Rooms rooms{read("z2_miturin_3_info.zsi"), read("z2_miturin_5_info.zsi"),
                read("z2_miturin_10_info.zsi"), read("z2_hakugin_2_info.zsi")};
    const auto before = rooms;
    const auto prepare = [&] {
        return Fairies::Prepare(woodfall, snowhead, rooms[0], rooms[1], rooms[2], rooms[3]);
    };
    for (auto& room : rooms) {
        room.at(0) ^= 1;
        const auto invalid = rooms;
        Check(!prepare() && invalid == rooms, "custom temple must remain unchanged");
        room[0] ^= 1;
    }
    Check(prepare(), "unrecognized temple files");
    CheckChanges(before, rooms);
    std::cout << root << " passed\n";
}
} // namespace

int main(int argc, char** argv) {
    CheckRooms();
    for (int i = 1; i < argc; ++i)
        CheckAssets(argv[i]);
}
