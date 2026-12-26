// SPDX-License-Identifier: GPL-2.0-or-later
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include "mm3d/classic_goron_elder.h"
#include "mm3d/simple_cheats.h"

namespace {
using namespace MM3D::ResourceBytes;
using MM3D::ClassicGoronElder::Prepare;

void Check(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}

struct Memory {
    std::map<U32, U32> words;
    std::optional<U32> Read(U32 at) const {
        if (words.contains(at))
            return words.at(at);
        return {};
    }
    void Write(U32 at, U32 word) { words.at(at) = word; }
};

void CheckReset() {
    using namespace MM3D::SimpleCheats;
    Memory m;
    m.words.insert(Guards.begin(), Guards.end());
    m.words.insert(LullabyGuards.begin(), LullabyGuards.end());
    m.words[0x72f5c0] = 0x900000;
    m.words[0x90016c] = 0xa00000;
    m.words[0xa0013c] = 0x402;
    m.words[0x7751fc] = 0;
    for (U32 at = 0x775300; at <= QuestFlags; at += 4)
        m.words[at] = ~0u;
    m.words[0x775310] = 320u << 16;
    m.words[0x77643c] = m.words[0x776440] = m.words[0x776474] = ~0u;
    const auto before = m.words;
    auto reset = [&] {
        Queue(ForgetLullaby);
        Tick(m, true);
    };
    for (auto [address, word] : LullabyGuards) {
        ++m.words[address];
        reset();
        m.words[address] = word;
        Check(result == -1 && m.words == before, "wrote to unsupported build");
    }
    m.words.erase(0x776474);
    reset();
    m.words[0x776474] = ~0u;
    Check(result == -1 && m.words == before, "partial reset with missing flags");
    auto expected = before;
    expected[QuestFlags] &= ~0x01000080u;
    expected[0x77643c] &= ~0x00040000u;
    expected[0x776440] &= ~0xf0u;
    expected[0x776474] &= ~0x8000u;
    reset();
    Check(result == 1 && m.words == expected, "incorrect song or dialogue reset");
    reset();
    Check(m.words == expected, "reset changed other progress");
}

// Optionally pass an extracted scenes directory to check real room data.
void CheckRooms(const std::filesystem::path& root) {
    const auto load = [&](const char* name) {
        std::ifstream stream(root / name, std::ios::binary);
        Check(stream.good(), "missing winter resource");
        return Bytes(std::istreambuf_iterator<char>(stream), {});
    };
    auto islands = load("z2_17setugen_0_info.zsi");
    auto village = load("z2_10yukiyamanomura_0_info.zsi");
    auto a = load("z2_17setugen_info.zsi");
    auto b = load("z2_10yukiyamanomura_info.zsi");
    Check(MM3D::SceneResources::Unpack(islands, 652328) &&
          MM3D::SceneResources::Unpack(village, 904992), "bad winter rooms");
    const auto old_islands = islands, old_village = village;
    b.back() ^= 1;
    Check(!Prepare(islands, village, a, b) && islands == old_islands && village == old_village,
          "applied only part of the restoration");
    b = load("z2_10yukiyamanomura_info.zsi");
    Check(Prepare(islands, village, a, b), "unrecognized winter scenes");
    const auto verify = [](const Bytes& room, U32 day, int x, int y, int z, U32 path, U32 cs) {
        const auto list = 16 + Read(room, 0x44);
        Check(list + room[0x41] * 16 == room.size(), "invalid actor count");
        int count = 0;
        for (size_t at = list; at < room.size(); at += 16) {
            const auto field = [&](size_t i) { return Read(room, at + i * 2, 2); };
            Check(field(0) != 0x1a2, "exposed Elder remains");
            if (field(0) != 0x816d || field(5) >> 7 != 1)
                continue;
            const auto times = ((field(4) & 7) << 7) | (field(6) & 127);
            if (!(times & day))
                continue;
            ++count;
            Check(times == day && field(5) % 128 == cs && field(7) == (path << 10) + 14,
                  "wrong time, reveal or path");
            Check(int16_t(field(1)) == x && int16_t(field(2)) == y && int16_t(field(3)) == z,
                  "wrong snowball location");
        }
        Check(count == (path ? 1 : 0), "missing or duplicate Elder");
    };
    verify(islands, 0xc0, 1001, 0, -426, 1, 13);
    verify(islands, 0x30, -395, 0, 677, 2, 14);
    verify(islands, 0x0c, 0, 0, 0, 0, 0);
    verify(village, 0xf0, 0, 0, 0, 0, 0);
    verify(village, 0x0c, -197, 8, -172, 3, 14);
}
} // namespace

int main(int argc, char** argv) {
    Bytes a, b, c, d;
    Check(!Prepare(a, b, c, d), "accepted empty rooms");
    CheckReset();
    for (int i = 1; i < argc; ++i)
        CheckRooms(argv[i]);
}
