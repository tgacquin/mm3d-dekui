// SPDX-License-Identifier: GPL-2.0-or-later
#include <bit>
#include <tuple>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include "mm3d/classic_odolwa.h"
#include "mm3d/project_restoration_patch.h"
#include "mm3d/odolwa_arena.h"
#include "mm3d/scene_resources.h"

namespace {
using namespace MM3D::ClassicOdolwa;
using MM3D::ResourceBytes::Bytes;
namespace PR = MM3D::ProjectRestoration;
constexpr U32 Boss = 0x1000, Play = 0x4000, Player = 0x7000, Stack = 0x8000;

void Check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << what << '\n';
        std::exit(1);
    }
}

struct Fixture {
    Bytes data = Bytes(0x14010);
    std::array<U32, 16> r{};
    std::array<U32, 64> fp{};
    U32 Read32(U32 at) const { return MM3D::ResourceBytes::Read(data, at); }
    U32 Read16(U32 at) const { return MM3D::ResourceBytes::Read(data, at, 2); }
    U32 Read8(U32 at) const { return data.at(at); }
    void Write32(U32 at, U32 v) { MM3D::ResourceBytes::Put(data, at, v); }
    void Write16(U32 at, U32 v) { MM3D::ResourceBytes::Put(data, at, v, 2); }
    void Write8(U32 at, U32 v) { data.at(at) = v; }
    void Float(U32 offset, float value) { Write32(Boss + offset, std::bit_cast<U32>(value)); }
    U32 Step(U32 pc, float roll = 0) {
        fp[0] = std::bit_cast<U32>(roll);
        r[15] = pc + 4;
        Check(Handle(*this, r, fp), "unhandled Odolwa site");
        return r[15];
    }
    Fixture() {
        r[4] = Boss;
        r[5] = Boss + 0x1000;
        r[6] = Boss + 0x157c;
        r[8] = Play;
        r[9] = 2;
        r[10] = Play + 0x2000;
        r[13] = Stack;
        Write32(Stack + 0x1c, Play);
        Write32(Play + 0x20dc, Player);
        Write32(r[6] + 0x24, Player + 0x100);
        Float(0x9c, 250.f);
    }
    void Wait(U32 request, float roll, float proximity) {
        r[2] = request;
        Check(Step(0x30c5cc) == Random && r[14] == 0x30c5dc, "wait roll");
        Check(Step(0x30c5dc, roll) == 0x30c5fc, "start wait animation");
        Write32(Boss + Animation, r[8]);
        Write32(Boss + Action, Waiting);
        Check(Step(0x30c654) == Random && r[14] == 0x30c658, "proximity roll");
        Check(Step(0x30c658, proximity) == 0x30c668, "wait epilogue");
    }
};

void Decisions() {
    using enum Move;
    Check(Select(451, 201, 20, false, .49f) == JumpSlash &&
          Select(451, 0, 1, false, .5f) == Run, "long-range split precedes height check");
    Check(Select(450, 201, 1, false, .1f) == Wait &&
          Select(450, 200, 1, false, .1f) == Dance, "height boundary");
    Check(Select(150, 0, 20, false, .2f) == Kick && Select(150, 0, 20, false, .6f) == Bash &&
          Select(151, 0, 20, false, .6f) == Horizontal &&
          Select(250, 0, 1, false, .6f) == Horizontal, "melee boundaries");
    Check(Select(251, 0, 7, false, .79f) == Spin && Select(251, 0, 8, false, .79f) == Vertical &&
          Select(451, 0, 7, true, .75f) == Vertical, "low health spin boundary");
    for (bool forced : {false, true}) {
        std::array<unsigned, 9> near{}, far{};
        for (unsigned i = 0; i < 10000; ++i) {
            const float roll = (i + .5f) / 10000;
            ++near[unsigned(Select(149, 0, 20, forced, roll))];
            ++far[unsigned(Select(350, 0, 7, forced, roll))];
        }
        Check(near[unsigned(Dance)] == (forced ? 0 : 2000) &&
              near[unsigned(Kick)] == near[unsigned(Bash)] &&
              far[unsigned(Spin)] == (forced ? 7500 : 6000) &&
              far[unsigned(Vertical)] * 3 == far[unsigned(Spin)], "conditional attack weights");
    }
    for (const auto& [distance, roll, pc] : std::array<std::tuple<float, float, U32>, 5>{{
             {150, .1f, SetupWait}, {251, .35f, 0x51689c}, {451, .3f, SetupJump},
             {451, .7f, 0x572dc4}, {250, .9f, 0x5729f0}}}) {
        Fixture f;
        f.Float(0x9c, distance);
        Check(f.Step(0x572a70, roll) == pc, "action setup");
        if (pc == SetupWait || pc == SetupJump)
            Check(f.r[0] == Boss && f.r[1] == Play && f.r[14] == WaitEnd &&
                  f.r[2] == (pc == SetupWait ? DanceRequest : 4), "setup arguments");
    }
    // These are the values used by the native animation and duration calls.
    for (const auto& [distance, roll, animation] :
         std::array<std::tuple<float, float, U32>, 4>{{{150, .3f, 18}, {150, .8f, 20},
                                                       {250, .9f, 7}, {251, .9f, 6}}}) {
        Fixture f;
        f.Float(0x9c, distance);
        const bool close = distance <= 150;
        Check(f.Step(0x572a70, roll) == (close ? 0x572874 : 0x5729f0) &&
              f.r[1] == animation && f.r[7] == Boss + 512, "attack registers");
        f.r[1] = 0;
        f.Step(close ? 0x57287c : 0x5729f8);
        Check(f.r[1] == animation, "matching duration query");
    }
}

void Timing() {
    Fixture f;
    f.Write8(Boss + 0xbb, 1);
    f.Write32(Boss + 0x1fc, 1500);
    f.Wait(RandomWait, .15f, .9f);
    Check(f.Read16(Boss + Timer) == 120 && f.Read32(Boss + Animation) == 23, "no HP shortcut");
    f.Float(0x9c, 151);
    Check(f.Step(0x57268c) == WaitEnd, "wait outside jump radius");
    f.Float(0x9c, 150);
    Check(f.Step(0x57268c) == 0x57290c, "proximity jump");
    f.Write32(Boss + 0x1fc, 1501);
    f.r[2] = RandomWait;
    Check(f.Step(0x30c5cc) == 0x30c670, "phase cutscene after 50 seconds");
    f.Write8(Boss + 0x363, 1);
    f.Wait(DanceRequest, .2f, .95f);
    Check(f.Read16(Boss + Timer) == 60 && f.Step(0x57268c) == WaitEnd, "dance without jumping");
    f.Write16(Boss + Timer, 0);
    Check(f.Step(0x57268c) == 0x572a6c && f.Step(0x572a70, .01f) == 0x572874,
          "forced attack after dance");
    f.Wait(RandomWait, .299f, .2f);
    Check(f.Read32(Boss + Action) == 0x521e44 && f.Read32(Boss + Animation) == 37, "moths");
    f.Wait(10, .1f, .2f);
    Check(f.Read32(Boss + Animation) == 4 && f.Read8(Boss + 0x216) == Rocks, "after moths");
    constexpr U32 ids[]{23, 34, 36, 33, 35, 0, 1, 2, 3, 38, 4, 36};
    constexpr Hazard hazards[]{None, Bugs, Bugs, Fire, Fire, Bugs, Bugs, Fire, Fire, Rocks, Rocks, Rocks};
    for (unsigned i = 0; i < 12; ++i) {
        f.Wait(RandomWait, .3f + .7f * (i + .5f) / 12.f, .2f);
        Check(f.Read32(Boss + Animation) == ids[i] &&
              f.Read32(Boss + Action) == (i ? Summoning : Waiting), "dance animation");
        if (!i)
            continue;
        Check(f.Read8(Boss + 0x216) == hazards[i], "dance hazard");
        f.Float(0x348, 25);
        f.Float(Frame, 5);
        f.Write8(Boss + CanGuard, 0);
        Check(f.Step(0x53f26c) == 0x53f270 && f.Read8(Boss + CanGuard) == (i <= 3), "dance guard");
        f.Float(Frame, 24.5f);
        const bool single = i == 6 || i == 7;
        Check(f.Step(0x53f26c) == (single ? 0x53f3ec : 0x53f270), "single-cycle dance");
        if (!single) {
            f.Write16(Boss + Timer, 0);
            Check(f.Step(0x53f26c) == 0x53f3ec, "dance timeout");
        }
        Check(!f.Read16(Boss + Timer) && f.Read32(Boss + Action) == Waiting &&
              f.Step(0x57268c) == 0x572a6c, "attack after hazard");
    }
    for (U32 kind : {6u, 7u}) {
        f.Wait(kind, .6f, .1f);
        f.Float(0x348, 24);
        f.Float(Frame, 0);
        f.Write32(Boss + Counter, 36);
        Check(f.Step(0x53f26c) == 0x53f3ec && f.Read32(Boss + Action) == Waiting,
              "single-cycle dance exits if animation wraps");
    }
    f.Wait(5, .3f, .95f);
    Check(f.Step(0x53f26c) == SetupJump && f.r[2] == 2 && f.r[14] == 0x53f3ec, "interrupt dance");
    f.Float(0x9c, 450);
    Check(f.Step(0x2a708c) == 0x2a70c0 && f.Read32(Boss + Action) == Waiting &&
          !f.Read16(Boss + Timer), "attack after near landing");
    f.Float(0x9c, 451);
    Check(f.Step(0x2a708c) == 0x2a709c && f.r[2] == RandomWait, "wait after far landing");
    f.Float(0x9c, 350);
    f.Write32(Boss + Action, Waiting);
    f.Write8(Boss + CanGuard, 1);
    Check(f.Step(0x572a70, .55f) == 0x51689c && f.r[1] == 22 && f.r[14] == WaitEnd &&
          f.Read32(Boss + Action) == 0x56438c && f.Read32(Boss + Action + 4) == Waiting &&
          f.Read16(Boss + Timer) == 180 && !f.Read8(Boss + CanGuard), "direct spin setup");
    Check(f.Step(0x564414) == SetupWait && f.r[2] == RandomWait, "spin recovery");
}

void Collision() {
    constexpr Reaction expected[]{
        Reaction::Stun, Reaction::Daze, Reaction::Ignore, Reaction::Timed,
        Reaction::Daze, Reaction::Daze, Reaction::Ignore, Reaction::Ignore,
        Reaction::Timed, Reaction::Timed, Reaction::Daze, Reaction::Elemental,
        Reaction::Elemental, Reaction::Elemental, Reaction::Daze, Reaction::Daze,
        Reaction::Stun, Reaction::Timed, Reaction::Stun, Reaction::Elemental,
        Reaction::Ignore, Reaction::Ignore, Reaction::Daze, Reaction::Timed,
        Reaction::Damage, Reaction::Elemental, Reaction::Ignore, Reaction::Ignore,
        Reaction::Ignore, Reaction::Ignore, Reaction::Ignore, Reaction::Timed,
    };
    for (unsigned type = 0; type < 32; ++type) {
        Fixture f;
        f.Write32(Player + 0x100, 1u << type);
        Check(Hit(type) == expected[type], "damage table");
        f.Write32(Play + 0xf004, 0xa000);
        f.Write16(0xa1fe, 140);
        const U32 branch = f.Step(0x7cf414);
        switch (expected[type]) {
        case Reaction::Ignore: Check(branch == 0x7cf5d8, "immunity"); break;
        case Reaction::Stun: Check(branch == 0x7cf770, "blue stun"); break;
        case Reaction::Elemental: Check(branch == 0x7cf418, "native element effects"); break;
        case Reaction::Daze:
            Check(!f.Read16(0xa1fe), "daze dispels moths");
            Check(branch == 0x7cf54c && f.Read16(Boss + Timer) == 105, "daze without HP loss");
            f.Write32(Boss + Action, Weakened);
            f.Write16(Boss + Timer, 18);
            Check(f.Step(0x7cf414) == 0x7cf5d8 && f.Read16(Boss + Timer) == 18, "repeat daze");
            Check(f.Step(0x27e1d4) == 0x27e1d8 && f.r[2] == RandomWait, "daze recovery");
            f.Write32(Player + 0x100, 1u << 9);
            Check(f.Step(0x7cf528) == 0x7cf860 && f.Read16(Boss + Timer) == 30, "damage during daze");
            break;
        case Reaction::Timed:
        case Reaction::Damage:
            Check(branch == 0x7cf460, "native HP subtraction");
            f.r[1] = f.r[2] = 4;
            f.Write8(Boss + 0xbb, 3);
            f.Step(0x7cf4c4);
            Check(f.r[3] == 3 && f.r[1] == ((type == 3 || type == 17 || type == 31) ? 1 : 4),
                  "explosives, launch and weapon damage");
            Check(f.Step(0x7cf528) == 0x7cf860 && f.Read16(Boss + Timer) == 30, "damage entry");
            f.Write32(Boss + Action, Weakened);
            f.r[0] = Boss;
            f.r[3] = 1;
            f.r[14] = 0x1234;
            Check(f.Step(0x7cf300) == 0x1234 && f.r[0] == 1, "no damage during cooldown");
            for (unsigned t = 1; t <= 30; ++t) {
                f.Write16(Boss + Timer, t);
                f.Write16(Boss + NoCollision, 0);
                const bool timed = type != 24;
                Check(f.Step(0x7cf528) == 0x7cf8c8 && f.Read16(Boss + Timer) == (timed && t <= 8 ? 30 : t)
                      && f.Read16(Boss + NoCollision) == (timed && t > 8 ? 30 : 0), "follow-up timing");
            }
            Check(f.Step(0x27e1d4) == SetupJump && f.r[2] == 2, "jump after damage");
            f.Step(0x2fe0ec);
            f.Step(0x2c4990);
            Check(f.Read16(Boss + NoCollision) == (type == 24 ? 8 : 30), "jump preserves longer lockout");
            break;
        }
    }
    Fixture f;
    f.Write32(Boss + Animation, 10);
    f.Float(Frame, 7.5f);
    Check(f.Step(0x27e1b0) == 0x226210, "complete damage recoil before switching");
    f.Float(Frame, 8);
    Check(f.Step(0x27e1b0) == 0x51689c && f.r[1] == 13, "damage recoil into loop");
    for (U32 anim : {18u, 20u}) {
        f.Write32(Boss + Animation, anim);
        Check(f.Step(0x55b4d4) == 0x55b4d8 &&
              std::bit_cast<float>(f.fp[0]) == (anim == 18 ? 3.f : 10.f), "close attack sound");
    }
    for (U32 axis : {0u, 4u, 8u})
        f.Write32(Boss + 0x1544 + axis, 100 + axis);
    for (unsigned i = 0; i < 30; ++i) {
        f.Float(Frame, float(i));
        f.Write8(Boss + 0x359, 0);
        Check(f.Step(0x55b530) == 0x55b548 && f.Read8(Boss + 0x359) == (i >= 11 && i <= 16),
              "shield bash contact");
    }
    for (U32 axis : {0u, 4u, 8u})
        Check(f.Read32(Boss + 0x1944 + axis) == 100 + axis, "bash uses shield position");
    for (U32 id : {6u, 7u}) {
        f.Write32(Boss + Animation, id);
        for (U32 t = 0; t <= 30; ++t) {
            f.Write16(Boss + Timer, t);
            f.Float(Frame, float(t));
            f.Write8(Boss + Sword, 0);
            f.Write32(Boss + 0x2334, 0);
            Check(f.Step(0x2f7b44) == (id == 6 && t >= 11 && t < 20 ? 0x537f1c : 0x2f7bb0), "dash");
            Check(f.Read8(Boss + Sword) == (id == 6 ? 1 : t >= 5 && t <= 10 ? 2 : 0), "sword state");
            const bool trail = id == 6 ? t >= 12 && t <= 15 : t >= 4 && t <= 8;
            Check(f.Step(0x2f7bb0) == 0x2f7bd8 && f.Read32(Boss + 0x2334) == trail &&
                  std::bit_cast<float>(f.fp[0]) == (id == 6 ? 10.f : 3.f), "slash trail and sound");
        }
    }
}

// Optional local check against a pair of unmodified and BPS-patched code
// images. These inputs stay out of the source tree and normal CI.
Bytes Read(const char* path) {
    std::ifstream in(path, std::ios::binary);
    Check(in.good(), path);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Optional local check against the original z2_miturin_bs_0_info.zsi.
void ValidateArena(const char* path) {
    namespace Arena = MM3D::OdolwaArena;
    namespace R = MM3D::ResourceBytes;
    auto original = Read(path);
    auto patched = original;
    Check(Arena::Prepare(patched), "known Odolwa room");
    Check(!Arena::Prepare(patched), "never shorten the list twice");
    constexpr std::size_t size = 621536;
    Check(MM3D::SceneResources::Unpack(original, size) && MM3D::SceneResources::Unpack(patched, size),
          "unpack both Odolwa rooms");
    auto raw = original;
    Check(Arena::Prepare(raw) && raw == patched, "raw and compressed edits agree");
    constexpr std::size_t command = 0x40;
    Check(original[command] == 1 && original[command + 1] == 30, "original actor list");
    const auto actors = 16 + R::Read(original, command + 4);
    Check(actors + 30 * 16 == size, "actor list ends at the room boundary");
    for (unsigned i = 0; i < 30; ++i) {
        const auto entry = actors + i * 16;
        const bool flower = R::Read(original, entry, 2) == 0x11b;
        Check(flower == (i >= 25), "only the last five actors are Deku Flowers");
        if (flower) {
            const auto x = R::Read(original, entry + 2, 2);
            const auto y = R::Read(original, entry + 4, 2);
            const auto z = R::Read(original, entry + 6, 2);
            Check((x == 0 && y == 0 && z == 0) == (i == 25), "first flower alone is at the origin");
        }
    }
    original[command + 1] = 26;
    Check(original == patched, "only the actor count changes after decompression");
}

void ValidateImages(const char* title, const char* source, const char* patched) {
    const auto region = std::strtoull(title, nullptr, 16);
    Check(MM3D::Region::Supported(region), "unsupported title");
    auto code = Read(patched);
    const auto original = Read(source);
    Check(!Matches(original), "reject unpatched base game");
    constexpr U32 odolwa = 1u << PR::Odolwa, all = (1u << PR::Count) - 1;
    constexpr U32 stun = 0x7cf5a4 - PR::Base;
    constexpr U32 spin_hp = 0x572bd4 - PR::Base, spin_roll = 0x572be4 - PR::Base;
    for (U32 disabled : {odolwa, all, all ^ odolwa, 0u}) {
        auto session = code;
        Check(PR::Snapshot(region, original, disabled).Apply(session), "regional patch");
        const bool enabled = !(disabled & odolwa);
        Check(MM3D::ResourceBytes::Read(session, stun) == (enabled ? 0x13a0003cu : 0x13a00069u),
              "only restored Odolwa uses the two-second Deku Nut stun");
        Check(MM3D::ResourceBytes::Read(session, spin_hp) == (enabled ? 0xe3500008u : 0xe3500005u) &&
              MM3D::ResourceBytes::Read(session, spin_hp + 4) == 0x2a00000au,
              "skip spin at or above 8 HP when restored and 5 HP in MM3D");
        Check(MM3D::ResourceBytes::Read(session, spin_roll) == (enabled ? 0xe35005fdu : 0xe350043fu) &&
              MM3D::ResourceBytes::Read(session, spin_roll + 4) == 0xaa000006u &&
              MM3D::ResourceBytes::Read(session, spin_roll + 12) == 0xe3a02002u,
              "roll below the cutoff selects the native sword spin");
        Check(Matches(session) == enabled, "independent boss setting");
    }
    for (U32 offset : {stun, spin_hp, spin_roll}) {
        auto unknown = code;
        unknown[offset] ^= 1;
        const auto before = unknown;
        Check(!PR::Snapshot(region, original, 0).Apply(unknown) && unknown == before,
              "unexpected Odolwa instruction rejects the patch before any edits");
    }
    Check(PR::Snapshot(region, original, 0).Apply(code) && Matches(code), "verified default session");
    unsigned services = 0;
    for (const auto& b : Blocks) {
        code[b.start - PR::Base] ^= 1;
        Check(!Matches(code), "modified code must disable the whole feature");
        code[b.start - PR::Base] ^= 1;
        for (U32 pc = b.start; pc < b.end; pc += 4) {
            const auto word = MM3D::ResourceBytes::Read(code, pc - PR::Base);
            const auto edit = Instruction(pc, word);
            if (edit == word)
                continue;
            Check(Instruction(pc, word ^ 1) == (word ^ 1), "reject unexpected instruction");
            if (edit == Service) {
                Fixture f;
                f.Step(pc);
                ++services;
            }
            if ((edit >> 24) == 0xea) {
                const auto target = pc + 8 + ((edit & 0xffffff) << 2);
                Check(target >= b.start && target < b.end, "branch stays inside verified code");
            }
        }
    }
    Check(services == 23, "missing service site");
}
} // namespace

int main(int argc, char** argv) {
    Check(!Matches({}), "reject empty code");
    unsigned stun_edits = 0, spin_edits = 0;
    for (const auto& edit : PR::Edits) {
        if (edit.address == 0x572be4) {
            ++spin_edits;
            // ARM immediate operands rotate an 8-bit value right by an even number of bits.
            const auto cutoff = [](U32 word) {
                Check((word & 0xfffff000) == 0xe3500000, "spin cutoff is CMP r0, #imm");
                return std::bit_cast<float>(std::rotr(word & 255u, 2 * ((word >> 8) & 15)));
            };
            Check(cutoff(edit.expected) == .5f && cutoff(edit.replacement) == .75f,
                  "restore the N64 spin probability");
            Check(edit.Applies(0) && edit.Applies(1u << PR::Goht) && !edit.Applies(1u << PR::Odolwa),
                  "only the Odolwa option controls the spin probability");
        }
        if (edit.address != 0x7cf5a4)
            continue;
        ++stun_edits;
        Check(edit.expected == 0x13a00069 && edit.replacement == (0x13a00000 | Ticks(40)),
              "preserve the conditional timer load and convert 40 N64 ticks");
        Check(edit.Applies(0) && edit.Applies(1u << PR::Goht) && !edit.Applies(1u << PR::Odolwa),
              "only the Odolwa option controls the stun timer");
    }
    Check(stun_edits == 1 && spin_edits == 1, "one stun edit and one spin edit");
    Decisions();
    Timing();
    Collision();
    for (std::size_t size : {0u, 437874u, 621536u}) {
        Bytes unknown(size, 0xab);
        const auto before = unknown;
        Check(!MM3D::OdolwaArena::Prepare(unknown) && unknown == before, "unknown room unchanged");
    }
    if (argc >= 4)
        ValidateImages(argv[1], argv[2], argv[3]);
    if (argc == 5)
        ValidateArena(argv[4]);
    std::cout << "Classic Odolwa checks passed\n";
    return 0;
}
