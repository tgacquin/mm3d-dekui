// SPDX-License-Identifier: GPL-2.0-or-later
#include <bit>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include "mm3d/classic_soaring_resources.h"
#include "mm3d/classic_tatl_scene.h"

namespace {
using namespace MM3D::ResourceBytes;
namespace Song = MM3D::ClassicSoaring;

void Check(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}

void CheckCode() {
    struct Memory {
        std::map<U32, U32> words;
        U32 Read32OrNullopt(U32 pc) { return words.at(pc); }
    } memory{{{0x2aec84, 0xe59600dc}, {0x2aeb4c, 0x43480000}, {0x2aecb8, 0xea094503},
              {0x289ba8, 0xe25000fd}, {0x289bb4, 0x0a00002a}, {0x289cb0, 0x544f2c},
              {0x287858, 0x7751d8}, {0x626c78, 0x8000}, {0x287848, 0x11a},
              {0x28784c, 0x3c0b88}, {0x287828, 0xe5940004}, {0x343e2c, 0xe3a0106a}}};
    for (const auto& patch : Song::OwlPatches)
        memory.words[patch.pc] = patch.original;
    for (unsigned i = 0; i < Song::Original.size(); ++i)
        memory.words[Song::Offer + i * 4] = Song::Original[i];
    for (unsigned i = 0; i < Song::Original.size(); ++i)
        Check(Song::Instruction(memory, Song::Offer + i * 4, Song::Original[i]) ==
                  Song::ReadStone[i], "unexpected engraving patch");
    for (const auto& patch : Song::OwlPatches)
        Check(Song::Instruction(memory, patch.pc, patch.original) == patch.replacement,
              "unexpected owl patch");
    for (auto& [pc, word] : memory.words) {
        word ^= 1;
        Check(!Song::CodeMatches(memory), "changed code accepted");
        word ^= 1;
    }
}

void CheckPerformanceShot() {
    constexpr size_t offset = 16;
    Bytes scene(offset + 8 + 27 * 12 + 16, 0x55);
    Song::Detail::RestorePerformanceShot(scene, offset, {-393, 345, 2875});
    float previous = 0;
    for (unsigned i = 0; i < 9; ++i) {
        const auto pos = offset + 8 + 12 * i + 4;
        const auto focus = Song::Detail::ShortPoint(scene, pos);
        const auto eye = Song::Detail::ShortPoint(scene, pos + 108);
        const float distance = std::hypot(eye.x + 393, eye.y - 345, eye.z - 2875);
        Check(distance >= previous, "performance camera moved inward");
        previous = distance;
        Check(std::hypot(focus.x + 393, focus.z - 2875) < 5 && focus.y == 350, "lost Link");
        Check(Read(scene, pos + 216, 2) == 45, "performance field of view");
        if (i == 0) Check(eye.x == -307 && eye.y == 446 && eye.z == 2966, "opening angle");
        if (i == 3) Check(eye.x == -497 && eye.y == 526 && eye.z == 3089, "missing arc");
        if (i == 8) Check(eye.x == -814 && eye.y == 673 && eye.z == 2754, "final angle");
        for (size_t track : {0, 108, 216}) {
            Check(Read(scene, pos + track - 4) == 0x55555555, "changed interpolation or timing");
            std::fill_n(scene.begin() + pos + track, track == 216 ? 2 : 6, 0x55);
        }
    }
    Check(scene == Bytes(scene.size(), 0x55), "unexpected camera data change");
}

void CheckPond(Bytes ledge, bool clear) {
    using MM3D::ClassicTatl::SkipPondTutorial;
    auto expected = ledge;
    if (clear) {
        Check(!SkipPondTutorial(ledge) && ledge == expected, "clear swamp has no pond pan");
        return;
    }
    // Only the original final actor goes away, even after moving the owl here.
    const auto trigger = expected.end() - (expected[0x41] == 42 ? 48 : 16);
    expected.erase(trigger, trigger + 16);
    --expected[0x41];
    Check(SkipPondTutorial(ledge) && ledge == expected, "only remove the pond trigger");
    Check(!SkipPondTutorial(ledge) && ledge == expected, "do not remove another actor");
}

void CheckPalaceFlightHint() {
    using MM3D::ClassicTatl::SkipPalaceFlightHint;
    Bytes room(0x60 + 35 * 16, 0);
    Put(room, 0, 0x0949535a);
    Put(room, 0x40, 0x2401);
    Put(room, 0x44, 0x50);
    room.insert(room.end(), {0x60, 0xe0, 0xe7, 0x04, 0xa0, 0x00, 0x84, 0x03,
                             0x87, 0x03, 0x00, 0x00, 0xff, 0x3f, 0x7a, 0x9f});
    for (size_t offset : {size_t(0x44), room.size() - 16, room.size() - 14, room.size() - 2}) {
        auto custom = room;
        custom[offset] ^= 1;
        const auto before = custom;
        Check(!SkipPalaceFlightHint(custom) && custom == before, "preserve custom palace rooms");
    }
    auto expected = room;
    --expected[0x41];
    Check(SkipPalaceFlightHint(room) && room == expected, "skip only the palace flight reminder");
    Check(!SkipPalaceFlightHint(room) && room == expected, "do not hide a second actor");
    room.clear();
    Check(!SkipPalaceFlightHint(room), "missing garden in sparse update");
}

void CheckPondTrigger() {
    Bytes room(0x60 + 39 * 16, 0);
    Put(room, 0, 0x0949535a);
    Put(room, 0x40, 0x2801);
    Put(room, 0x44, 0x50);
    room.insert(room.end(), {0x50, 0x02, 0x1d, 0xfa, 0xd8, 0x00, 0xf9, 0x05,
                             0x00, 0x00, 0x24, 0x00, 0x00, 0x00, 0x08, 0x89});
    CheckPond(room, false);
    room[0x41] += 2;
    room.insert(room.end(), 32, 0x55);
    CheckPond(room, false);
    for (size_t offset : {size_t(0x44), room.size() - 38, room.size() - 33}) {
        auto modified = room;
        modified[offset] ^= 1;
        const auto original = modified;
        Check(!MM3D::ClassicTatl::SkipPondTutorial(modified) && modified == original,
              "custom list, cutscene or flag should be left alone");
    }
}

void CheckSwamp(const std::filesystem::path& root, bool clear) {
    const std::string base = clear ? "z2_20sichitai2" : "z2_20sichitai";
    const auto read = [&](std::string room) {
        std::ifstream file(root / (base + room + "_info.zsi"), std::ios::binary);
        Check(file.good(), "missing swamp fixture");
        return Bytes(std::istreambuf_iterator<char>(file), {});
    };
    auto scene = read(""), entrance = read("_0"), ledge = read("_1");
    CheckPond(ledge, clear);
    const auto original_ledge = ledge;
    ledge.back() ^= 1;
    Check(!Song::Prepare(scene, entrance, ledge, clear), "accepted modified room");
    ledge.back() ^= 1;
    Check(Song::Prepare(scene, entrance, ledge, clear), "unrecognized swamp");
    CheckPond(ledge, clear);
    if (!clear) {
        const size_t tour = 16 + Read(scene, 0x74) + 8;
        Check(Read(scene, tour) == 0x1b328 - 16 && Read(scene, tour + 4) == 0x0800ffff &&
              Hash(scene, 0x1b328, 0x1b5a0) == 0x6575d1d410f5a0faULL,
              "preserve the first-visit swamp introduction");
    }
    const auto actors = [](const Bytes& room) {
        const size_t start = 16 + Read(room, 0x44);
        Check(start + room.at(0x41) * 16 == room.size(), "actor list size");
        return start;
    };
    const auto start = actors(entrance);
    for (auto at = start; at < entrance.size(); at += 16)
        Check(Read(entrance, at, 2) != 0x7b && Read(entrance, at, 2) != 0x140, "entrance lesson");
    Check(std::equal(original_ledge.begin() + actors(original_ledge), original_ledge.end(),
                     ledge.begin() + actors(ledge)), "unrelated ledge actor changed");
    Check(ledge.at(0x41) == original_ledge.at(0x41) + 2, "expected owl and engraving");
    const auto owl = ledge.size() - 32, tag = owl + 16;
    Check(Read(ledge, owl, 2) == 0x7b && Read(ledge, owl + 14, 2) == 0xf18b, "missing owl");
    const auto perch = Song::Detail::ShortPoint(ledge, owl + 2);
    Check(perch.x == -363 && perch.y == 422 && perch.z == 2809, "owl off perch");
    Check(Read(ledge, owl + 10, 2) >> 7 == 307 && Read(ledge, tag + 10, 2) >> 7 == 327,
          "owl and Check direction must follow the engraving");
    const auto intro = 16 + Read(scene, 0x7c) + (ledge.at(owl + 10) & 127) * 16;
    Check(Read(scene, intro, 2) == 1002 && Read(scene, intro + 8, 2) == 0xffff,
          "owl should leave without starting the lesson");
    const auto camera = 16 + Read(scene, 0x84) + Read(scene, intro + 4, 2) * 8;
    const auto eye = Song::Detail::ShortPoint(scene, 16 + Read(scene, camera + 4));
    Check(eye.x == -482 && eye.y == 388 && eye.z == 2930, "owl camera off ledge");
    Check(Read(ledge, tag, 2) == 0x140 && Read(ledge, tag + 14, 2) == 0x200b, "missing engraving");
    Check(Read(ledge, tag + 2, 2) == std::uint16_t(-359) && Read(ledge, tag + 4, 2) == 345 &&
          Read(ledge, tag + 6, 2) == 2802, "engraving location");
    const auto cut = 16 + Read(scene, 0x7c) + (ledge.at(tag + 10) & 127) * 16;
    Check(Read(scene, cut + 6, 2) == 0 && Read(scene, cut + 8, 2) == 0xffff, "lesson chain");
    const auto script = 16 + Read(scene, 16 + Read(scene, 0x74));
    const auto performance = script + 0x3e4;
    Check(Read(scene, performance, 2) == 9 && Read(scene, performance + 6, 2) == 255,
          "performance timing");
    Check(Song::Detail::ShortPoint(scene, performance + 120).y == 446 &&
          Song::Detail::ShortPoint(scene, performance + 216).y == 673, "missing pullback");
    const auto close_up = script + 0x530;
    const auto count = Read(scene, close_up, 2);
    for (U32 i = count; i < 2 * count; ++i)
        Check(Read(scene, close_up + 16 + 12 * i, 2) == 46, "close-up inside stone");
    for (unsigned i = 0; i < 5; ++i) {
        const size_t cue = script + 0x720 + i * 48;
        Check(Read(scene, cue + 8, 2) == 26760, "Link must face the rotated tablet");
        for (size_t pos : {cue + 12, cue + 24}) {
            Check(Read(scene, pos) == U32(-403) && Read(scene, pos + 4) == 345 &&
                  Read(scene, pos + 8) == 2870, "player left ledge");
        }
    }
    const auto section = [&](size_t field) { return 96 + Read(ledge, 96 + field); };
    Check(section(4) + 2 == 16 + Read(ledge, 0x34), "model size");
    const auto model = section(0x34), shapes = model + Read(ledge, model + 12);
    const auto last = shapes + 16 + 2 * (Read(ledge, shapes + 8) - 1);
    const auto shape = shapes + Read(ledge, last, 2);
    Check(Read(ledge, shape) == 0x64706573 && shape + 0x15c == section(0x38), "shape table");
    // The prompt, visible slab and collision must all be on the first landing.
    const auto on_landing = [](float x, float y, float z) {
        return x >= -419 && x <= -305 && y >= 342 && y <= 420 && z >= 2760 && z <= 2856;
    };
    const auto attrs = section(0x3c);
    const auto positions = attrs + Read(ledge, attrs + 16) + Read(ledge, shape + 36);
    const auto coord = [&](size_t at) { return std::bit_cast<float>(Read(ledge, at)); };
    for (size_t i = 0; i < 52; ++i) {
        const auto at = positions + 12 * i;
        Check(on_landing(coord(at), coord(at + 4), coord(at + 8)), "stone mesh off ledge");
    }
    for (size_t i = 0; i < 8; ++i) {
        const auto at = 16 + 0x1c0 + 6 * ((clear ? 2722 : 3022) + i);
        const auto p = Song::Detail::ShortPoint(scene, at);
        Check(on_landing(p.x, p.y, p.z), "stone collision off ledge");
    }
    const auto indices = section(0x40) + 2 * Read(ledge, shape + 346, 2);
    Check(*std::max_element(ledge.begin() + indices, ledge.begin() + indices + 132) == 51,
          "stone indices");
    const auto tex = section(0x30) + 12 + 36 * (Read(ledge, section(0x30) + 8) - 1);
    Check(section(0x44) + Read(ledge, tex + 16) + Read(ledge, tex) == section(4), "texture bounds");
}
} // namespace

int main(int argc, char** argv) {
    Check(!Song::requested && !Song::enabled, "must be opt-in");
    CheckCode();
    CheckPerformanceShot();
    CheckPalaceFlightHint();
    CheckPondTrigger();
    const auto right = Song::Detail::Turn({1, 0, 0});
    Check(std::abs(right.x - .990268f) < .00001f && std::abs(right.z - .139173f) < .00001f,
          "turn the waterfall edge out by eight degrees");
    Bytes empty;
    Check(!Song::Prepare(empty, empty, empty, false), "empty swamp");
    for (int i = 1; i < argc; ++i) {
        CheckSwamp(argv[i], false);
        CheckSwamp(argv[i], true);
        std::cout << argv[i] << " passed\n";
    }
}
