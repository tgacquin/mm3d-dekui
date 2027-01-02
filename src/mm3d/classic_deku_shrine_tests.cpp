// SPDX-License-Identifier: GPL-2.0-or-later
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include "mm3d/classic_deku_shrine.h"
#include "mm3d/native_minimap.h"
#include "mm3d/simple_cheats.h"

namespace {
using namespace MM3D::ClassicDekuShrine;
using namespace MM3D::ResourceBytes;
namespace Butler = MM3D::SimpleCheats::DekuButler;

void Check(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}

struct Memory {
    std::map<U32, U32> words;
    U32 Read8(U32 at) const { return Read32(at) & 0xff; }
    std::optional<U32> Read32OrNullopt(U32 at) const {
        if (auto it = words.find(at); it != words.end())
            return it->second;
        return {};
    }
    std::optional<U32> Read(U32 at) const { return Read32OrNullopt(at); }
    void Write(U32 at, U32 value) { Write32(at, value); }
    U32 Read16(U32 at) const { return Read32(at) & 0xffff; }
    U32 Read32(U32 at) const { return words.at(at); }
    void Write32(U32 at, U32 value) { words[at] = value; }
};

void CheckMinimap() {
    namespace Map = MM3D::NativeMinimap;
    constexpr U32 play = 0x01000000, screen = 0x02000000, scene = play + MM3D::PlayField::SceneWord;
    constexpr U32 map = 0x03000000, radar = 0x04000000, other = 0x05000000;
    Memory m;
    enabled = true;
    Check(!HideGameplayMap(m, play) && !HideGameplayMap(m, 0), "missing scene hides map");
    m.words[scene] = 0xffff0052;
    enabled = false;
    Check(!HideGameplayMap(m, play), "disabled restoration hides map");
    enabled = true;
    Check(HideGameplayMap(m, play), "shrine still shows map");

    for (unsigned q = 0; q < 8; ++q)
        m.words[Map::Count(q)] = 0;
    m.words[Map::Count(6)] = 1;
    m.words[Map::Pointer(6, 0)] = other;
    m.words[Map::Priority(6, 0)] = 10;
    m.words[0x6890ec] = map;
    m.words[0x6890f0] = map + 0x1000;
    m.words[MM3D::GuestAddress::MinimapRadar] = radar;
    Map::Hook hook;
    hook.Begin(m, screen, true, play, HideGameplayMap(m, play));
    for (U32 drawable : {map, radar}) {
        const auto i = m.words[Map::Count(6)]++;
        m.words[Map::Pointer(6, i)] = drawable;
        m.words[Map::Priority(6, i)] = 10 + i;
        m.words[drawable + 0x2c4] = 10;
        m.words[drawable + 0x2c8] = 2;
    }
    hook.End(m, screen, true, .36f, .85f, 400.f);
    Check(m.Read(Map::Count(6)) == 1 && m.Read(Map::Pointer(6, 0)) == other &&
          m.Read(Map::Count(4)) == 0, "wrong gameplay draw removed");
    Check(m.Read(map + 0x2c8) == 0 && m.Read(radar + 0x2c8) == 0 &&
          !hook.placement && !hook.radar_identity, "map artwork or markers carried over");
    m.words[scene] = 0x51;
    hook.Begin(m, screen, true, play, HideGameplayMap(m, play));
    Check(!hook.suppress_draw, "map still hidden after leaving the shrine");
}

void CheckButler() {
    constexpr U32 actor = 0x1000, play = 0x2000;
    constexpr U32 flags = MM3D::GuestAddress::WeekEventFlags;
    Memory m;
    Check(!Butler::Matches(m), "missing Butler code accepted");
    auto checkEntry = [&](bool active, U32 scene, U32 id, U32 params, bool bypass) {
        MM3D::SimpleCheats::always_deku_butler = active;
        for (U32 princess : {0u, 0x20u}) {
            for (U32 finished : {0u, 2u}) {
                m.words = {{actor, id}, {actor + 0x1c, params}, {play + MM3D::PlayField::SceneWord, scene},
                           {flags + 23, princess}, {flags + 93, finished}};
                const auto original = m.words;
                std::array<U32, 16> regs{};
                regs[4] = actor;
                regs[7] = play;
                regs[9] = Butler::SavePage;
                regs[15] = Butler::PC + 4;
                auto expected = regs;
                expected[0] = princess;
                if (bypass)
                    expected[15] = Butler::RaceSetup;
                Butler::Handle(m, regs);
                Check(regs == expected, "incorrect Butler race entry");
                Check(m.words == original, "Butler cheat edited guest memory");
            }
        }
    };
    checkEntry(false, 0x52, 0x117, 1, false);
    checkEntry(true, 0x52, 0x117, 1, true);
    checkEntry(true, 0x53, 0x117, 1, false);
    checkEntry(true, 0x52, 0x117, 0x7fff, false);
    checkEntry(true, 0x52, 0x118, 1, false);
    MM3D::SimpleCheats::Reset();
    Check(!MM3D::SimpleCheats::always_deku_butler, "Butler cheat persisted across sessions");
}

void CheckActor(bool active, U32 scene, U32 actor, U32 mode, bool restored) {
    constexpr U32 wall = 0x1000, play = 0x2000, stack = 0x3000;
    Memory m;
    m.words = {{wall, actor}, {wall + 0x200, mode}, {wall + 0x214, Bits(300.f)},
               {wall + 0x1f8, Idle}, {play + MM3D::PlayField::SceneWord, scene}};
    auto original = m.words;
    std::array<U32, 16> r{};
    std::array<U32, 32> fp{};
    r[4] = wall;
    r[5] = play;
    r[13] = stack;
    enabled = active;
    Handle(m, r, fp, Init);
    Check(r[1] == 7, "lost random texture argument");
    if (restored) {
        Check(m.Read32(wall + 0x58) == Bits(.0375f) && m.Read32(wall + 0x214) == Bits(100.f),
              "fire reaches another lane");
        Check(m.Read32(wall + 0x258) == Bits(30.f) && m.Read32(wall + 0x25c) == Bits(83.f),
              "wrong collider dimensions");
    }
    fp[2] = Bits(10.f);
    fp[3] = Bits(5.f);
    Handle(m, r, fp, Knockback);
    Check(r[1] == wall && fp[2] == Bits(restored ? 5.f : 10.f) &&
          fp[3] == Bits(restored ? 1.f : 5.f), "wrong hit response");
    for (float x : {-225.f, -35.f, 0.f, 32.f, 225.f}) {
        fp[0] = Bits(x);
        Handle(m, r, fp, Contact);
        Check(m.Read32(stack) == Bits(restored ? std::clamp(x, -74.25f, 74.25f) : x),
              "collider follows Link past the edge");
    }
    r[5] = 0;
    fp[0] = Bits(.005f);
    fp[1] = Bits(.1f);
    Handle(m, r, fp, Retract);
    Check(r[0] == wall + 0x5c && fp[0] == Bits(restored ? .01f : .005f) &&
          fp[1] == Bits(restored ? .01f * 20 / 30 : .1f), "wrong retraction");
    r[5] = play;
    Handle(m, r, fp, AfterAction);
    Check(r[6] == wall + 0x200, "lost mode pointer");
    if (restored) {
        Check(m.Read32(wall + 0x144) == 0 && m.Read32(wall + 0x204) == 0, "wall did not reset");
        m.words[wall + 0x1f8] = 0x558880;
        m.words[wall + 0x144] = 0x4952a0;
        Handle(m, r, fp, AfterAction);
        Check(m.Read32(wall + 0x144) == 0x4952a0, "active wall hidden");
    } else {
        m.words.erase(stack);
        Check(m.words == original, "modified an unrelated wall");
    }
}

// Minimal stand-in for a PICA float uniform. Keep these tests independent of video_core.
struct Scalar {
    float value{};
    float ToFloat32() const { return value; }
    static Scalar FromFloat32(float value) { return {value}; }
    bool operator==(const Scalar&) const = default;
};
struct Row {
    Scalar x, y, z, w;
    bool operator==(const Row&) const = default;
};

void CheckFlames() {
    FlameCrop crop;
    std::array<Row, 23> f{};
    f[10].x = {24.f};
    f[14].x = {10.f};
    f[17].x = {-5.f};
    f[15].x = {.25f};
    for (unsigned i : FlameCrop::Rows) {
        f[i].y = {1.f};
        f[i].w = {i / 32.f};
    }
    f[20].x = {.36f};
    const auto graveyard = f;
    Check(!crop.Begin(f) && f == graveyard, "changed full-width graveyard wall");
    for (float angle : {0.f, .6f, 1.5708f}) {
        f[20].x = {.1125f * std::cos(angle)};
        f[22].x = {.1125f * std::sin(angle)};
        const auto before = f;
        Check(crop.Begin(f), "missed rotated shrine wall");
        for (unsigned i : FlameCrop::Rows) {
            const auto& a = before[i];
            const auto& b = f[i];
            Check(b.x.value * 576.f == a.x.value * 180.f, "changed flame width");
            Check(b.w.value + b.x.value / 2 == a.w.value + a.x.value / 2,
                  "changed animation phase at wall center");
            Check(a.y == b.y && a.z == b.z, "changed vertical mapping");
        }
        crop.End(f);
        Check(f == before, "flame crop leaked into next draw");
    }
    f[10].x = {1.f};
    const auto unrelated = f;
    Check(!crop.Begin(f) && f == unrelated, "changed unrelated material");
}

Bytes Load(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    Check(in.good(), "missing local fixture");
    return {std::istreambuf_iterator<char>(in), {}};
}

// Optional local files, never distributed with the tests.
void CheckRegion(const std::filesystem::path& dir) {
    auto code = Load(dir / "code.bin");
    Check(Matches(code), "unrecognized code");
    Memory m;
    for (const auto& guard : Butler::Guards)
        m.words[guard.first] = Read(code, guard.first - 0x100000);
    Check(Butler::Matches(m), "unrecognized Butler initialization");
    m.words[Butler::RaceSetup] ^= 1;
    Check(!Butler::Matches(m), "modified Butler setup accepted");

    constexpr U32 sites[]{0x44d228, 0x4952e4, 0x495364, 0x49542c, 0x5588f4};
    for (U32 i = 0; i < Count; ++i) {
        const auto pc = sites[i], offset = pc - 0x100000, word = Read(code, offset);
        Check(Instruction(pc, word) == (0xef000000u | (FirstSVC + i)), "missing hook");
        Check(Instruction(pc, word ^ 1) == (word ^ 1), "unknown instruction hooked");
        code[offset] ^= 1;
        Check(!Matches(code), "modified code accepted");
        code[offset] ^= 1;
    }

    auto room = Load(dir / "z2_danpei_5_info.zsi");
    auto archive = Load(dir / "zelda2_fwall.gar.lzs");
    Check(Read(archive, 0x137c, 2) == 96 && Read(archive, 0x11a4, 2) == 32 &&
          Read(archive, 0x11a6, 2) == 64, "unexpected wall draw dimensions");
    Check(Read(archive, 0xf40) == Bits(RootScaleX) && Read(archive, 0x1008) == Bits(24.f) &&
          Read(archive, 0x1020) == Bits(10.f) && Read(archive, 0x1038) == Bits(-5.f),
          "unexpected wall model or UV scale");
    auto expected = room;
    archive.back() ^= 1;
    Check(!Prepare(room, archive) && room == expected, "incompatible wall model accepted");
    archive.back() ^= 1;
    room.back() ^= 1;
    Check(!Prepare(room, archive), "modified room accepted");
    room.back() ^= 1;
    Check(room == expected && Prepare(room, archive), "incompatible maze");
    unsigned replaced = 0;
    for (size_t at = 16 + Read(expected, 0x44); at < expected.size(); at += 16) {
        if (Read(expected, at, 2) == 0x10b) {
            Put(expected, at, 0xb5, 2);
            ++replaced;
        }
    }
    Check(replaced == 14 && room == expected, "unexpected edits outside grate IDs");
    Check(!Prepare(room, archive) && room == expected, "applied twice");
}
} // namespace

int main(int argc, char** argv) {
    CheckMinimap();
    CheckButler();
    CheckFlames();
    Bytes empty;
    Check(!Matches(empty) && !Prepare(empty, empty), "missing data accepted");
    CheckActor(true, 0x52, 0xb5, 0, true);
    CheckActor(false, 0x52, 0xb5, 0, false);
    CheckActor(true, 0x52, 0x10b, 0, false);
    CheckActor(true, 0x52, 0xb5, 1, false);
    CheckActor(true, 0x53, 0xb5, 0, false);
    for (int i = 1; i < argc; ++i)
        CheckRegion(argv[i]);
}
