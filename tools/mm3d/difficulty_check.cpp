// SPDX-License-Identifier: GPL-2.0-or-later
// clang++ -std=c++20 -Isrc tools/mm3d/difficulty_check.cpp -o /tmp/difficulty-check
#include "mm3d/deku_playground.h"
#include "mm3d/honey_darling.h"
#include "mm3d/town_shooting_gallery.h"
#include "mm3d/swamp_shooting_gallery.h"
#include "mm3d/swordsman_school.h"
#include "mm3d/classic_tatl.h"
#include "mm3d/classic_koume.h"
#include "mm3d/classic_spider_house.h"
#include "mm3d/classic_octoroks.h"
#include "mm3d/difficulty.h"
#include "mm3d/repeat_chests.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <unordered_map>
using namespace MM3D::Difficulty;
struct Memory {
    std::unordered_map<U32,U32> words;
    void Write(U32 at,U32 value){words[at]=value;}
    void Write16(U32 at, std::uint16_t value) {
        assert(!(at & 3));
        words[at] = (words.at(at) & 0xffff0000) | value;
    }
    std::optional<U32> Read(U32 at) const {auto i=words.find(at);return i==words.end()?std::nullopt:std::optional<U32>(i->second);}
};
namespace Chests = MM3D::RepeatChests;

namespace Playground = MM3D::DekuPlayground;
namespace Shop = MM3D::HoneyDarling;
namespace Town = MM3D::TownShootingGallery;
namespace Swamp = MM3D::SwampShootingGallery;
namespace School = MM3D::SwordsmanSchool;

namespace Koume = MM3D::ClassicKoume;
void CheckKoume() {
    struct Guest : Memory {
        U32 Read32(U32 at) { return words[at]; }
        U32 Read16(U32 at) { return Read32(at) & 0xffff; }
        U32 Read8(U32 at) { return Read32(at) & 0xff; }
    } m;
    for (auto s : Koume::Guards) m.Write(s.pc, s.word);
    U32 svc = Koume::FirstSVC;
    for (auto s : Koume::Sites) {
        m.Write(s.pc, s.word);
        assert(Koume::Instruction(s.pc, s.word) == (0xef000000 | svc++));
        assert(Koume::Instruction(s.pc, 0) == 0);
    }
    assert(Koume::CodeMatches(m));
    m.Write(Koume::FirstWin, 0);
    assert(!Koume::CodeMatches(m));
    MM3D::RewardHistory history;
    Koume::Hook hook;
    std::array<U32, 16> r{};
    auto run = [&](U32 site) { hook.Handle(m, r, site, history); };
    constexpr U32 actor = 0x940000, play = 0xa00000, row = 0x980000;
    r[4] = actor;
    r[5] = actor + 400;
    r[6] = Koume::Bottle;
    m.Write(actor, Koume::FirstWin);
    assert(!Koume::enabled);
    run(Koume::CruiseOffer);
    assert(r[2] == Koume::Bottle);
    Koume::enabled = true;
    m.Write(actor, Koume::FirstWin + 1);
    run(Koume::CruiseOffer);
    assert(r[2] == Koume::Bottle);
    m.Write(actor, Koume::FirstWin);
    for (auto flag : {Koume::Week + 0x1a, Koume::Week + 0x71, Koume::Week + 0x79,
                      Koume::Save + 0x13b34, Koume::Grave, Koume::Cruise}) {
        m.Write(flag, ~0u);
        run(Koume::CruiseOffer);
        assert(r[2] == Koume::Bottle && history.Empty());
        m.Write(flag, 0);
    }
    m.Write(Koume::Week + 0x70, 0x80); // cruise attempted
    run(Koume::CruiseOffer);
    assert(r[2] == Koume::Heart && history.Empty());
    Koume::enabled = false;
    run(Koume::CruiseAccepted);
    assert(r[0] == Koume::FirstWin && history.koume_swapped && history.slot == 0);
    history.NextCycle();
    r[6] = play;
    m.Write(actor + 0x1c, 0xb190);
    r[0] = Koume::Heart;
    m.Write(play + 0x148, 12); // second night
    run(Koume::ChestOffer);
    assert(r[2] == 0u - Koume::Heart);
    m.Write(play + 0x148, 48);
    run(Koume::ChestOffer);
    assert(r[2] == 0u - Koume::Bottle);
    m.Write(Koume::Slot, 1);
    run(Koume::ChestOffer);
    assert(r[2] == 0u - Koume::Heart);
    history.SelectSlot(1);
    Koume::enabled = true;
    m.Write(play + 0xc260, 1);
    run(Koume::ChestOffer);
    assert(r[2] == 0u - Koume::Heart);
    m.Write(play + 0xc260, 0);
    run(Koume::ChestOffer);
    assert(r[2] == 0u - Koume::Bottle && history.Empty());
    Koume::enabled = false;
    for (auto site : {Koume::ChestStart, Koume::ChestComplete}) {
        run(site);
        assert(r[2] == Koume::Bottle && history.koume_swapped);
    }
    r[0] = 10;
    run(Koume::ChestOffer);
    assert(r[2] == 0u - 10);
    r[6] = Koume::Bottle;
    run(Koume::CruiseOffer);
    assert(r[2] == Koume::Heart);
    r[6] = 5;
    run(Koume::CruiseOffer);
    assert(r[2] == 5);
    r[0] = r[5] = row;
    for (bool grave : {false, true}) {
        r[7] = grave ? Koume::Grave : Koume::Cruise;
        m.Write(row + 40, grave ? Koume::GraveText : Koume::CruiseText);
        m.Write(row + 0x32, grave ? 0x60 : 0x0f);
        run(Koume::RewardIcon);
        assert(r[1] == (grave ? 0x0f : 0x60));
    }
}

namespace Spider = MM3D::ClassicSpiderHouse;
void CheckSpiderHouse() {
    struct Guest : Memory {
        U32 Read32(U32 at) { return words.at(at); }
        U32 Read16(U32 at) { return Read32(at) & 0xffff; }
        U32 Read8(U32 at) { return Read32(at) & 0xff; }
        void Write32(U32 at, U32 value) { Write(at, value); }
        void Write16(U32 at, U32 value) { assert(value <= 0xffff); Write(at, value); }
        void Write8(U32 at, U32 value) { assert(value <= 0xff); Write(at, value); }
    };
    assert(!Spider::enabled && !Spider::dialogue_ready);
    constexpr U32 actor = 0x940000, row = 0x981634;
    for (U32 day : {2u, 3u}) {
        Guest m;
        MM3D::RewardHistory history;
        std::array<U32, 16> r{};
        r[4] = actor;
        m.Write(0x7887f0, 1);
        m.Write(Spider::Save + 0x14, day);
        m.Write(Spider::Claim, 3);
        m.Write(Spider::Quest, 0x80);
        m.Write(Spider::Event, 0x82);
        Spider::Handle(m, r, Spider::SelectSVC, history);
        assert(r[15] == 0x3bf234 && m.Read16(actor + 24) == (day == 2 ? 5 : 4));
        assert(m.Read8(Spider::Claim) == 0x83 && history.Empty());
        r[5] = actor;
        r[4] = day == 2 ? 0x113c : 0x1141;
        Spider::dialogue_ready = true;
        m.Write(Spider::Save + 0x1f8, 0);
        auto no_book = m;
        auto no_history = history;
        Spider::Handle(no_book, r, Spider::PaidSVC, no_history);
        assert(r[15] == 0x3424ec && no_history.spider_house_day == day);
        m.Write(Spider::Save + 0x1f8, Spider::Notebook);
        r[1] = 104;
        Spider::Handle(m, r, Spider::PaidSVC, history);
        assert(r[4] == (day == 2 ? 0x113c : 0x1141));
        assert(r[15] == 0x2204ec && r[14] == 0x3424ec && r[1] == 104);
        assert(r[2] == (day == 2 ? 0x113b : 0x1140));
        assert(history.slot == 1 && history.spider_house_day == day);
        r[13] = 0x910000;
        m.Write(r[13] + 8, 0x6b7c50);
        for (bool compact : {false, true}) {
            r[0] = 104;
            r[1] = compact ? 0 : Spider::Notebook;
            m.Write(Spider::WeekEvents, 0xab);
            Spider::Handle(m, r, Spider::NoticeSVC, history);
            assert(m.Read8(Spider::WeekEvents) == 0xa9);
            if (compact) {
                assert(r[15] == 0x1d2bb4);
            } else {
                assert(r[15] == 0x1c11b8 && r[14] == 0x1d2bb4 && r[0] == 0x6b7c50);
                assert(!r[1] && !r[2] && r[3] == 45 && m.Read32(r[13]) == 0x217e);
            }
        }
        r[0] = 106;
        r[2] = 0x6894d4;
        Spider::Handle(m, r, Spider::NoticeSVC, history);
        assert(r[0] == 0x6894d4 + 212);
        for (auto site : {Spider::ListIconSVC, Spider::DetailIconSVC}) {
            r[0] = r[9] = Spider::Event;
            Spider::Handle(m, r, site, history);
            assert(r[0] & 0x4c);
            r[0] = r[9] = Spider::Event + 2;
            m.Write(Spider::Event + 2, 3);
            Spider::Handle(m, r, site, history);
            assert(r[0] == 3);
        }
        assert(m.Read16(Spider::Quest) == 1 && m.Read16(Spider::Event) == 3);
        history.NextCycle();
        m.Write(Spider::Save + 0x14, 1);
        m.Write(Spider::Claim, 3);
        m.Write(row + 4, 0x4fde);
        m.Write(row + 40, 0x516e);
        r[5] = row;
        r[7] = Spider::Event;
        Spider::Handle(m, r, Spider::DetailSVC, history);
        assert(r[15] == 0x5ac848);
        Spider::Handle(m, r, Spider::DescriptionSVC, history);
        assert(r[2] == (day == 2 ? 0x51b0 : 0x51b1));
        m.Write(row + 4, 0x4fdf);
        Spider::Handle(m, r, Spider::DescriptionSVC, history);
        assert(r[2] == 0x516e);
        m.Write(row + 4, 0x4fde);
        m.Write(0x7887f0, 2);
        Spider::Handle(m, r, Spider::DescriptionSVC, history);
        assert(r[2] == 0x516e);
        m.Write(0x7887f0, 1);
        r[15] = Spider::Select + 4;
        const auto before = m.words;
        Spider::Handle(m, r, Spider::SelectSVC, history);
        assert(m.words == before && r[1] == Spider::Save + 0x1000 && r[15] == Spider::Select + 4);
        r[15] = Spider::Paid + 4;
        r[5] = actor;
        m.Write(actor + 24, 9);
        m.Write(Spider::Claim, 0xc3);
        Spider::Handle(m, r, Spider::PaidSVC, history);
        assert(r[14] == Spider::Paid + 4 && r[15] == 0x2204ec && history.Empty());
        r[0] = 104;
        r[2] = 0x6894d4;
        Spider::Handle(m, r, Spider::NoticeSVC, history);
        assert(r[0] == 0x6895a4);
        m.Write(Spider::Quest, 0x401);
        m.Write(Spider::Event, 7);
        m.Write(actor + 24, 0xba);
        r[4] = 0x1142;
        Spider::Handle(m, r, Spider::PaidSVC, history);
        assert(r[4] == 0x1142 && r[15] == 0x2204ec); // actual Fishing Hole Pass
        m.Write(actor + 24, day == 2 ? 5 : 4);
        r[4] = day == 2 ? 0x113d : 0x1142;
        Spider::Handle(m, r, Spider::PaidSVC, history);
        assert(r[4] == (day == 2 ? 0x113d : Spider::RepeatRed));
        Spider::dialogue_ready = false;
        Spider::Handle(m, r, Spider::PaidSVC, history);
        assert(r[4] == 0x1137);
        m.Write(Spider::Claim, 3);
        Spider::Handle(m, r, Spider::PaidSVC, history);
        assert(r[4] == (day == 2 ? 0x113b : 0x1140));
        assert(history.Empty() && m.Read16(Spider::Quest) == 0x401 && m.Read16(Spider::Event) == 7);
    }
}

namespace Octoroks = MM3D::ClassicOctoroks;
void CheckOctoroks() {
    struct Actor {
        U32 scene = 0x49, params = 0, emitter = 42;
        U32 Read16(U32 at) const {
            assert(at == 0x900148 || at == 0x98001c);
            return at == 0x900148 ? scene : params;
        }
        void Write32(U32 at, U32 value) {
            assert(at == 0x980998);
            emitter = value;
        }
    };
    assert(!Octoroks::enabled);
    for (bool on : {false, true})
        for (U32 scene : {0x45u, 0x13u, 0x49u})
            for (U32 params : {0u, 1u})
                for (U32 model : {0u, 2u}) {
                    Octoroks::enabled = on;
                    Actor actor{scene, params};
                    std::array<U32, 16> r{};
                    r[3] = model;
                    r[4] = 0x980000;
                    r[5] = 0x900000;
                    r[7] = r[4] + 0x800;
                    Octoroks::Handle(actor, r, Octoroks::ModelSVC);
                    const bool classic = on && !params && model == 2;
                    assert(r[3] == (classic ? 0 : model) && r[15] == 0x4e76e8);
                    assert(r[14] == (classic ? 0x3a1a34 : 0x3a19e8));
                    Octoroks::enabled = !on;
                    r[15] = Octoroks::SparklesPC + 4;
                    r[1] = 5;
                    Octoroks::Handle(actor, r, Octoroks::SparklesSVC);
                    assert(!r[1] && r[15] == (classic ? 0x3a1b3c : Octoroks::SparklesPC + 4));
                    assert(actor.emitter == (classic ? 0 : 42));
                }
    Octoroks::enabled = false;
}

void CheckSwordsmanSchool() {
    struct Timer {
        U32 address{};
        std::uint16_t ticks{};
        void Write16(U32 at, std::uint16_t value) { address = at; ticks = value; }
    } timer;
    std::array<U32, 16> regs{};
    regs[4] = 0x900700;
    assert(!School::enabled);
    for (bool hard : {false, true, false}) {
        School::enabled = hard;
        for (int pair = 0; pair < 5; ++pair) {
            School::Handle(timer, regs);
            assert(timer.address == 0x900774 && regs[9] == 0);
            assert(180 - timer.ticks == (hard ? 120 : 180));
        }
    }
}

void CheckSwampShootingGallery() {
    std::array<U32, 16> r{};
    assert(!Swamp::enabled);
    assert(Swamp::Instruction(Swamp::PC, Swamp::Word) == (0xef000000 | Swamp::SVC));
    assert(Swamp::Instruction(Swamp::PC, Swamp::Word ^ 1) == (Swamp::Word ^ 1));
    assert(Swamp::Instruction(Town::StartPC, Swamp::Word) == Swamp::Word);
    for (bool hard : {false, true, false}) {
        Swamp::enabled = hard;
        Swamp::Handle(r);
        assert(r[1] == (hard ? 72 : 100));
    }
}

using TownLayouts = std::array<U32, Town::Waves>;

TownLayouts CheckTownOrder(Memory& m, Town::Hook& hook, bool hard) {
    const U32 table = m.words.at(Town::LayoutTablePC);
    TownLayouts original{}, played{};
    std::array<U32, 16> r{};
    for (U32 i = 0; i < Town::Waves; ++i) {
        original[i] = m.words.at(table + 4 * i);
        r[1] = original[i];
        hook.Handle(m, r, Town::LayoutSVC);
        assert(r[0] == i + 1);
        played[i] = r[1];
    }
    assert(std::is_permutation(original.begin(), original.end(), played.begin()));
    assert((original != played) == hard);
    return played;
}

void CheckTownOneHit() {
    constexpr U32 host = 0x900000, play = 0x920000;
    for (bool hard : {false, true}) {
        Town::Hook hook;
        hook.hard = hard;
        for (bool cheat : {false, true}) {
            for (U32 hit : {0, 1, 2}) {
                Memory m;
                for (auto [pc, word] : Town::HitGuards) m.Write(pc, word);
                m.Write(host + 0x284, Town::RunGame);
                m.Write(host + 0xab4, hit << 16 | 1);
                m.Write(host + 0xac8, 0xabcd0001);
                m.Write(play + 0x8668, 0x12340001);
                m.Write(Town::Limit, hard ? 5750 : 7250); // Prior blue hit
                m.Write(Town::Current, 5000);
                auto expected = m.words;
                const bool win = cheat && hit == 1;
                if (win) {
                    expected[Town::Current] = 0;
                    expected[host + 0xac8] = 0xabcd0032;
                    expected[play + 0x8668] = 0x12340032;
                }
                std::array<U32, 16> r{};
                r[0] = 5000;
                r[7] = play;
                r[8] = host;
                hook.Handle(m, r, Town::WaveSVC, cheat);
                assert(m.words == expected && (r[0] == 0) == win && r[4] == r[0]);
            }
        }
    }
}

void CheckTownShootingGallery() {
    CheckTownOneHit();
    Memory m;
    Town::Hook hook;
    hook.generator.seed(42);
    std::array<U32, 16> r{};
    assert(!Town::enabled);
    assert(Town::Instruction(Town::LayoutPC, Town::LayoutWord) == (0xef000000 | Town::LayoutSVC));
    assert(Town::Instruction(Town::LayoutPC, 0) == 0);
    constexpr U32 table = 0x900000;
    m.Write(Town::LayoutTablePC, table);
    TownLayouts original{}, previous{};
    for (U32 i = 0; i < Town::Waves; ++i) {
        original[i] = (1u << (2 * (i % 9))) * (1 + i / 9);
        m.Write(table + 4 * i, original[i]);
    }
    for (bool hard : {false, true, true, false}) {
        Town::enabled = hard;
        m.Write(Town::Current, 7500);
        m.Write(Town::Limit, 7500);
        hook.Handle(m, r, Town::StartSVC);
        const U32 duration = hard ? 6000 : 7500;
        assert(r[0] == Town::RunGame && m.Read(Town::Current) == duration && m.Read(Town::Limit) == duration);
        Town::enabled = !hard; // Changing the option mid-round must not shift the waves.
        const auto order = CheckTownOrder(m, hook, hard);
        if (hard) {
            assert(order != previous);
            previous = order;
        }
        for (U32 i = 0; i < Town::Waves; ++i)
            assert(m.Read(table + 4 * i) == original[i]);
        for (U32 loss : {0, 250, 500, 750, 1500, 1750}) {
            const U32 limit = duration - loss;
            m.Write(Town::Limit, limit);
            assert(CheckTownOrder(m, hook, hard) == order);
            r[1] = 0;
            for (U32 elapsed = 0; elapsed <= limit; ++elapsed) {
                m.Write(Town::Current, limit - elapsed);
                r[0] = limit - elapsed;
                hook.Handle(m, r, Town::WaveSVC);
                assert(r[4] == r[0] && m.Read(Town::Current) == limit - elapsed && m.Read(Town::Limit) == limit);
                if (!hard) assert(r[0] == limit - elapsed);
                const U32 phase = elapsed % (hard ? 400 : 500);
                const U32 corrected = (r[0] + loss) % 500;
                assert((corrected < 100) == (phase == 0 || phase > (hard ? 300 : 400)));
                assert((corrected >= 490) == (phase >= 1 && phase <= 10));
            }
        }
    }
    // Incomplete data must leave the game with both normal timing and order.
    Town::enabled = true;
    m.words.erase(table + 8);
    m.Write(Town::Current, 7500);
    m.Write(Town::Limit, 7500);
    hook.Handle(m, r, Town::StartSVC);
    assert(!hook.hard && m.Read(Town::Limit) == 7500 && m.Read(Town::Current) == 7500);
    Town::enabled = false;
}

void CheckHoneyDarling() {
    std::array<U32, 16> r{};
    assert(!Shop::enabled);
    constexpr std::array<U32, 3> limits{30, 25, 17};
    static_assert(Shop::Sites.size() == limits.size());
    assert(Shop::Instruction(0x3b7eb0, Shop::Word) == Shop::Word); // Shared timer routine
    for (U32 i = 0; i < Shop::Sites.size(); ++i) {
        const U32 pc = Shop::Sites[i].pc;
        assert(Shop::Instruction(pc, Shop::Word) == (0xef000000 | (Shop::FirstSVC + i)));
        assert(Shop::Instruction(pc, Shop::Word ^ 1) == (Shop::Word ^ 1));
        for (bool hard : {false, true, false}) {
            Shop::enabled = hard;
            Shop::Handle(r, i);
            assert(r[1] == (hard ? limits[i] : 60));
        }
    }
}

void CheckPlayground() {
    namespace P = Playground;
    Memory m;
    std::array<U32, 16> r{};
    std::array<U32, 64> s{};
    auto handle = [&](P::Hook hook) { P::Handle(m, r, s, hook); };
    assert(!P::enabled);
    for (U32 day = 0; day < 3; ++day) {
        const U32 address = 0x776388 + day * 4;
        const U32 record = 4000 + day * 1000;
        m.Write(address, record);
        for (bool hard : {false, true, false}) {
            P::enabled = hard;
            const U32 target = hard ? 4500 : record;
            r[0] = address - 0x1b0;
            handle(P::Rules);
            assert(r[0] == target);
            const auto checkTime = [&](P::Hook hook, U32 reg, U32 expected) {
                r[reg] = address;
                handle(hook);
                assert(r[reg] == expected);
            };
            checkTime(P::Warning, 1, target);
            checkTime(P::TimerColor, 0, target);
            checkTime(P::Finish, 1, target);
            checkTime(P::Reward, 2, target);
            checkTime(P::ResultText, 0, hard ? 4499 : record);
            assert(m.Read(address) == record);
            r[4] = 0x200000 + 0x220;
            m.Write(0x200000 + 0x70, std::bit_cast<U32>(12.f));
            for (int frame = 0; frame < 3; ++frame) {
                handle(P::Platform);
                assert(std::bit_cast<float>(s[0]) == (hard ? 15.f : 12.f));
            }
            assert(m.Read(0x200000 + 0x70) == std::bit_cast<U32>(12.f));
        }
        P::enabled = true;
        r[0] = address;
        r[3] = 4400;
        r[15] = 0;
        handle(P::SaveRecord);
        assert(m.Read(address) == (day ? 4400 : record));
        assert(r[15] == (day ? 0 : P::RecordReturn));
        P::enabled = false;
        r[3] = 4450; // Option switched off after the finish
        r[15] = 0;
        handle(P::SaveRecord);
        assert(r[15] == P::RecordReturn);
        assert(m.Read(address) == (day ? 4400 : record));
    }
    P::enabled = false;
    m.Write(P::RecordReturn, 0xe49d4004);
    m.Write(P::RecordReturn + 4, 0xe12fff1e);
    for (auto [pc, word, next] : P::Sites) {
        m.Write(pc, word);
        m.Write(pc + 4, next);
    }
    assert(P::CodeMatches(m));
    for (auto [pc, word, next] : P::Sites) {
        assert(P::Instruction(pc, word ^ 1) == (word ^ 1));
        m.Write(pc, word ^ 1);
        assert(!P::CodeMatches(m));
        m.Write(pc, P::Instruction(pc, word));
        assert(P::CodeMatches(m));
        m.Write(pc + 4, next ^ 1);
        assert(!P::CodeMatches(m));
        m.Write(pc + 4, next);
    }
}

void CheckBossDamage() {
    constexpr U32 sp = 0x10000000, attacker = 0x20000000;
    Memory m;
    for (const auto [pc, word] : BossHitCode) m.words[pc] = word;
    m.words[sp+4] = 0x239874;
    m.words[sp+84] = 0x20cb48;
    m.words[sp+72] = attacker;
    m.words[attacker] = 0x120900cb; // Boss category, arbitrary room
    damage_multiplier = 2;
    boss_damage_multiplier = 0;
    const auto hit = [&] { return DamageMultiplier(m, sp, U32(-4)); };
    assert(hit() == 2);
    boss_damage_multiplier = 3;
    assert(ApplyDamage(48, U32(-4), hit()) == 36);
    assert(DamageMultiplier(m, sp, 4) == 2);
    boss_damage_multiplier = 1;
    assert(hit() == 1);
    m.words[attacker] = 0x120500cb;
    assert(hit() == 2); // A regular enemy in the same room
    m.words[attacker] = 0x120900cb;
    for (U32 at : {sp+4, sp+84, sp+72}) {
        m.words[at] ^= 1;
        assert(hit() == 2);
        m.words[at] ^= 1;
    }
    for (auto [pc, word] : BossHitCode) {
        m.words[pc] ^= 1;
        assert(hit() == 2);
        m.words[pc] = word;
    }
    damage_multiplier = 1;
    boss_damage_multiplier = 0;
}

void CheckEnemyRewards() {
    namespace E = MM3D::EnemyRewards;
    Memory m;
    constexpr U32 actor = 0x20000000, play = 0x21000000, slot = 0x7887f0;
    MM3D::RewardHistory history;
    std::array<U32, 16> r{};
    m.Write(slot, 1);
    const auto defeat = [&](E::Spawn spawn, U32 base = 0x20000000) {
        const auto& site = E::Sites[spawn.hook];
        r = {};
        r[4] = base;
        r[spawn.hook == E::Takkuri ? 10 : 6] = play;
        r[15] = site.pc + 4;
        m.Write(play + 0x148, 0x80000000 | site.scene);
        m.Write(base, 0x07050000 | site.actor);
        m.Write(base + 8, std::bit_cast<U32>(float(spawn.x)));
        m.Write(base + 16, std::bit_cast<U32>(float(spawn.z)));
        E::Handle(m, r, spawn.hook, history);
        assert(r[0] == play);
        assert(r[15] == site.pc + 4 || r[15] == site.pc + 8);
        return r[15] == site.pc + 4;
    };
    assert(!E::enabled);
    for (auto spawn : E::Spawns) assert(defeat(spawn));
    assert(history.Empty());
    E::enabled = true;
    m.Write(slot, 3);
    assert(defeat(E::Spawns[0]) && history.Empty());
    m.Write(slot, 1);
    for (auto spawn : E::Spawns) {
        assert(defeat(spawn));
        assert(!defeat(spawn, actor + 0x4000)); // Fresh actor after an area reload
        ++spawn.x;
        assert(defeat(spawn)); // Unknown spawn
    }
    assert(history.enemy_defeats == 0xffff);
    m.Write(play + 0x148, 0x58); // Stone Tower
    r[15] = E::Sites[E::ReDead].pc + 4;
    m.Write(actor + 8, std::bit_cast<U32>(float(E::Spawns.back().x)));
    E::Handle(m, r, E::ReDead, history);
    assert(r[15] == E::Sites[E::ReDead].pc + 4);
    E::enabled = false;
    assert(defeat(E::Spawns[0]));
    E::enabled = true;
    assert(!defeat(E::Spawns[0]));
    history.current[45] = 8;
    history.NextCycle();
    assert(!history.enemy_defeats && history.previous[45] == 8);

    // The first defeat counts even if the pickup filter rejects every roll.
    const auto bird = E::Spawns[0];
    rupee_drop_rate = 0;
    assert(defeat(bird));
    constexpr U32 sp = 0x30000000;
    m.Write(sp + 8, 19);
    r[2] = 14;
    r[13] = sp;
    r[14] = 0x23861c;
    Spawn(m, r);
    assert(r[0] == 0 && r[15] == r[14]);
    rupee_drop_rate = 10;
    assert(!defeat(bird));
    m.Write(slot, 2);
    assert(defeat(bird) && !history.previous[45]);
    history.NextCycle();
    assert(history.Empty());

    // The loot loop returns stolen pickups even when the reward is suppressed.
    m.Write(0x5559ac, 0xebf38a6d);
    m.Write(0x238368, 0xe92d4ff0);
    m.Write(0x23836c, 0xe24dd01c);
    m.Write(0x238618, 0xebffa04b);
    m.Write(sp + 60, 0x5559b0);
    assert(E::ReturningLoot(m, sp, 0x23861c));
    m.Write(sp + 60, 0x55597c);
    assert(!E::ReturningLoot(m, sp, 0x23861c));
    E::enabled = false;
}

void CheckChests() {
    constexpr U32 actor = 0x20000000, play = 0x21000000;
    Memory m;
    m.words[Chests::Offer] = Chests::OfferWord;
    m.words[Chests::Open] = Chests::OpenWord;
    for (auto [pc, word] : Chests::Checks) m.words[pc] = word;
    assert(Chests::CodeMatches(m));
    for (auto& [pc, word] : m.words) {
        word ^= 1;
        assert(!Chests::CodeMatches(m));
        word ^= 1;
        word = Chests::Instruction(pc, word);
        assert(Chests::CodeMatches(m));
    }
    std::array<U32,16> regs{};
    regs[4] = actor;
    regs[6] = play;
    m.words[play+0x148] = 0x1234001f;
    m.words[0x7887f0] = 1;
    for (U32 item = 0; item <= 186; ++item) {
        MM3D::RewardHistory history;
        m.words[actor+0x418] = item;
        m.words[actor+0x1c] = 0x5000 | ((item & 127) << 5) | 31;
        const auto before = m.words;
        auto offer = [&] {
            Chests::Handle(m, regs, Chests::OfferSVC, history);
            return regs[0];
        };
        Chests::enabled = false;
        Chests::Handle(m, regs, Chests::OpenSVC, history);
        assert(history.Empty());
        Chests::enabled = true;
        assert(offer() == item);
        history.NextCycle();
        assert(offer() == item); // Walking away records nothing
        Chests::Handle(m, regs, Chests::OpenSVC, history);
        assert(regs[0] == (m.words[actor+0x1c] & 255));
        assert(offer() == item);
        history.NextCycle();
        const U32 expected = item >= 3 && item <= 7 ? 2 : item;
        assert(offer() == expected);
        history.NextCycle();
        assert(offer() == expected && m.words == before);
        m.words[play+0x148]++;
        assert(offer() == item);
        m.words[play+0x148]--;
        m.words[actor+0x1c] ^= 1;
        assert(offer() == item);
        m.words[actor+0x1c] ^= 1;
        m.words[0x7887f0] = 0;
        assert(offer() == item);
        m.words[0x7887f0] = 1;
        Chests::enabled = false;
        assert(offer() == item);
    }
}
int main(int argc,char** argv) {
    CheckPlayground();
    CheckHoneyDarling();
    CheckTownShootingGallery();
    CheckSwampShootingGallery();
    CheckKoume();
    CheckSpiderHouse();
    CheckOctoroks();
    CheckSwordsmanSchool();
    CheckBossDamage();
    CheckChests();
    CheckEnemyRewards();
    // Native enhanced-defense condition and exact disabled behavior.
    for(U32 flags:{0u,0x80000000u,0x10000000u,0x90000000u})for(int hit=1;hit<=320;++hit) {
        const U32 delta=U32(-hit);const bool lt=((flags>>31)&1)!=((flags>>28)&1);
        assert(DefenseDelta(delta,delta,flags,false)==(lt?U32(-(hit+1)/2):delta));
        const U32 weak=DefenseDelta(delta,delta,flags,true);
        const int expected=hit-(hit+1)/4; // Nearest 75%, with ties rounded up.
        assert(weak==(lt?U32(-expected):delta));
        assert(weak==DefenseDelta(delta,delta,flags,true)); // no per-hit randomness
        for(int multiplier:{1,2,16})if(lt)
            assert(ApplyDamage(320,weak,multiplier)==(multiplier==1?320+weak:U32(std::max(0,320-expected*multiplier))));
    }
    assert(DefenseDelta(U32(-1),U32(-1),0x80000000,true)==U32(-1));
    assert(DefenseDelta(U32(-16),U32(-16),0x80000000,true)==U32(-12)); // One heart becomes 3/4.
    assert(ApplyDamage(48,DefenseDelta(U32(-16),U32(-16),0x80000000,true),2)==24);
    assert(DefenseDelta(0x80000000u,0x80000000u,0x80000000,true)==U32(-1610612736ll));
    assert(DefenseDelta(123,16,0,true)==123); // non-LT instruction leaves r4 alone
    // One heart = 16 health units. Include one-unit hazards, quarter hearts,
    // lethal hits, zero health and amounts large enough to overflow a halfword.
    for(U32 health:{0u,1u,4u,16u,48u,320u})for(int damage:{1,4,8,16,320,32768})for(int factor=1;factor<=16;++factor) {
        const auto delta=std::bit_cast<U32>(-damage);
        auto result=ApplyDamage(health,delta,factor);
        if(factor==1)assert(result==health+delta); // bit-exact replay at default
        else assert(result==U32(std::max<std::int64_t>(0,std::int64_t(health)-std::int64_t(damage)*factor)));
    }
    for(int factor=1;factor<=16;++factor)for(U32 heal:{0u,1u,16u,320u,0x7fffu})
        assert(ApplyDamage(48,heal,factor)==48+heal);
    assert(ApplyDamage(48,U32(-4),2)==40); // quarter-heart hit becomes half a heart
    assert(ApplyDamage(48,U32(-2),2)==44); // native defense reduction happened first
    assert(ApplyDamage(16,0x80000000u,8)==0);
    assert(ApplyDamage(48,U32(-4),0)==44&&ApplyDamage(48,U32(-4),100)==0);
    for(U32 pc:{OriginalPC,RestorationPC}) {
        Memory m;for(unsigned i=0;i<HealthCode.size();++i)m.words[pc-0x38+4*i]=HealthCode[i];
        assert(CodeMatches(m,pc)&&Instruction(pc,Word)==(0xef000000|SVC));
        assert(CodeMatches(m,pc-16)&&Instruction(pc-16,DefenseWord)==(0xef000000|DefenseSVC));
        assert(Instruction(pc-16,DefenseWord^1)==(DefenseWord^1));
        assert(Instruction(pc,Word^1)==(Word^1)&&Instruction(pc+4,Word)==Word);
        for(unsigned i=0;i<HealthCode.size();++i){m.words[pc-0x38+4*i]^=1;assert(!CodeMatches(m,pc)&&!CodeMatches(m,pc-16));m.words[pc-0x38+4*i]^=1;}
    }
    for(U32 pc:{SpawnPC,RestorationSpawnPC}) {
        Memory m;for(unsigned i=0;i<SpawnCode.size();++i)m.words[pc+4*i]=SpawnCode[i];
        assert(SpawnCodeMatches(m,pc)&&SpawnInstruction(pc,SpawnWord)==(0xef000000|SpawnSVC));
        for(unsigned i=0;i<SpawnCode.size();++i){m.words[pc+4*i]^=1;assert(!SpawnCodeMatches(m,pc));m.words[pc+4*i]^=1;}
    }
    for (U32 pc : {LightArrowPC, RestorationLightArrowPC}) {
        Memory m;
        m.words = {{pc - 12, 0xe3a05001}, {pc - 4, 0xe3100020},
                   {pc, 0x13a04014}, {pc + 4, 0x1afffffa}};
        assert(SpawnCodeMatches(m, pc));
        assert(SpawnInstruction(pc, 0x13a04014) == (0x1f000000 | LightArrowSVC));
        assert(SpawnInstruction(pc, 0xe3a04014) == 0xe3a04014);
        assert(SpawnInstruction(pc + 4, 0x13a04014) == 0x13a04014);
        for (auto& [address, word] : m.words) {
            word ^= 1;
            assert(!SpawnCodeMatches(m, pc));
            word ^= 1;
        }
    }
    // Try every possible roll for every slider step. Endpoints and unrelated
    // spawns must not consume random numbers.
    const auto check_rate = [](std::atomic<int>& slider, U32 type) {
        for (int rate = 0; rate <= 10; ++rate) {
            slider = rate;
            int rolls = 0, kept = 0;
            for (int i = 0; i < 10; ++i) {
                auto roll = [&] { ++rolls; return i; };
                kept += !SuppressDrop(0xe, type | 0x8000, roll);
                assert(!SuppressDrop(0xf, type, roll));
                assert(!SuppressDrop(0xe, 6, roll));
                assert(!SuppressDrop(0x10, 2, roll));
            }
            assert(kept == rate);
            assert(rolls == (rate == 0 || rate == 10 ? 0 : 10));
        }
    };
    check_rate(heart_drop_rate, 3);
    assert(LightArrowDrop() == 0x14);
    for (bool reduced : {true, false}) {
        reduce_light_arrow_rewards = reduced;
        assert(LightArrowDrop() == (reduced ? 1u : 0x14u));
        check_rate(rupee_drop_rate, LightArrowDrop());
    }
    check_rate(magic_drop_rate, 0xf);
    check_rate(ammo_drop_rate, 0x17);
    for(bool enabled:{false,true})for(bool rupees:{false,true})for(bool fairies:{false,true})
        for(bool magic:{false,true})for(bool ammo:{false,true}) {
        heart_drop_rate = enabled ? 0 : 10;
        rupee_drop_rate = rupees ? 0 : 10;
        disable_fairy_drops = fairies;
        magic_drop_rate = magic ? 0 : 10;
        ammo_drop_rate = ammo ? 0 : 10;
        for(U32 actor:{0u,0xeu,0xfu,0x10u,0xd2u,0x1b0u})
        for(U32 type=0;type<256;++type)for(U32 flags:{0u,0x8000u,0x3f00u}) {
            Memory m;std::array<U32,16> regs{};
            for(unsigned i=0;i<16;++i)regs[i]=0x123000+i*4;
            regs[2]=actor;regs[13]=0x200000;regs[15]=RestorationSpawnPC+4;
            m.words[regs[13]+8]=type|flags;const auto before=m.words;
            const std::array<U32,9> ammo_types{4,5,8,9,10,11,12,13,23};
            const bool ammo_type=std::find(ammo_types.begin(),ammo_types.end(),type)!=ammo_types.end();
            const auto saved=regs;const bool suppressed=(actor==0xe&&((enabled&&type==3)||
                (rupees&&(type==0||type==1||type==2||type==19||type==20))||
                (magic&&(type==14||type==15))||(ammo&&ammo_type)))||
                (actor==0x10&&fairies&&(type&15)==2);
            Spawn(m,regs);
            if(suppressed) {
                assert(regs[0]==0&&regs[15]==saved[14]&&m.words==before);
                for(unsigned i=1;i<15;++i)assert(regs[i]==saved[i]);
            } else {
                for(unsigned i=0;i<16;++i)assert(regs[i]==(i==13?saved[i]-16:saved[i]));
                for(unsigned i=0;i<3;++i)assert(m.words[regs[13]+4*i]==saved[4+i]);
                assert(m.words[regs[13]+12]==saved[14]);
            }
        }
    }
    // Optionally verify signatures directly against locally supplied game code.
    for(int arg=1;arg<argc;++arg){
        std::ifstream f(argv[arg],std::ios::binary);assert(f);bool matched=false, restoration=false;
        for(U32 pc:{OriginalPC,RestorationPC}) {
            Memory m;f.clear();f.seekg(pc-0x38-0x100000);
            for(unsigned i=0;i<HealthCode.size();++i){U32 w=0;f.read(reinterpret_cast<char*>(&w),4);m.words[pc-0x38+4*i]=w;}
            matched|=CodeMatches(m,pc);
            if(pc==RestorationPC)restoration=CodeMatches(m,pc);
        }
        assert(matched);bool spawn_matched=false;
        {
            Memory code;
            const U32 pc = restoration ? RestorationLightArrowPC : LightArrowPC;
            for (U32 at = pc - 12; at <= pc + 4; at += 4) {
                f.clear();
                f.seekg(at - 0x100000);
                f.read(reinterpret_cast<char*>(&code.words[at]), 4);
                assert(f);
            }
            assert(SpawnCodeMatches(code, pc));
        }
        if (restoration) {
            Memory code;
            const auto read = [&](U32 at) {
                f.clear();
                f.seekg(at - 0x100000);
                U32 value{};
                f.read(reinterpret_cast<char*>(&value), 4);
                assert(f);
                code.words[at] = value;
            };
            for (const auto [pc, word] : BossHitCode) {
                read(pc);
                assert(code.Read(pc) == word);
            }
            for (auto s : Koume::Sites) read(s.pc);
            for (auto s : Koume::Guards) read(s.pc);
            assert(Koume::CodeMatches(code));
            read(Chests::Offer);
            read(Chests::Open);
            for (const auto& entry : Chests::Checks) read(entry[0]);
            assert(Chests::CodeMatches(code));
            namespace E = MM3D::EnemyRewards;
            for (const auto& site : E::Sites) {
                read(site.pc);
                read(site.pc + 4);
                read(site.pc + 8);
            }
            for (U32 at : {0x55596c, 0x554e20, 0x554e40, 0x3651ec, 0x5559ac, 0x238368, 0x23836c, 0x238618})
                read(at);
            assert(E::CodeMatches(code));
            for (const auto& site : E::Sites) {
                code.words[site.pc + 4] ^= 1;
                assert(!E::CodeMatches(code));
                code.words[site.pc + 4] ^= 1;
                code.words[site.pc] = E::Instruction(site.pc, site.mov);
                assert(E::CodeMatches(code));
            }
            E::enabled = true;
            code.Write(0x30000000 + 60, 0x5559b0);
            assert(E::ReturningLoot(code, 0x30000000, 0x23861c));
            E::enabled = false;
            for (auto [pc, word, next] : Playground::Sites) {
                read(pc);
                read(pc + 4);
            }
            read(Playground::RecordReturn);
            read(Playground::RecordReturn + 4);
            assert(Playground::CodeMatches(code));
            for (auto site : Shop::Sites)
                for (U32 offset : {0, 4, 8}) read(site.pc + offset);
            assert(Shop::CodeMatches(code));
            for (const auto& guard : Spider::Guards)
                read(guard[0]);
            assert(Spider::CodeMatches(code));
            code.words[Spider::Paid] ^= 1;
            assert(!Spider::CodeMatches(code));
            code.words[Spider::Paid] ^= 1;
            namespace Tatl = MM3D::ClassicTatl;
            for (const auto& guard : Tatl::Guards)
                read(guard[0]);
            assert(Tatl::CodeMatches(code));
            code.words[Tatl::QueuePC] ^= 1;
            assert(!Tatl::CodeMatches(code));
            code.words[Tatl::QueuePC] ^= 1;
            for (const auto& guard : Octoroks::Guards)
                read(guard[0]);
            assert(Octoroks::CodeMatches(code));
            code.words[Octoroks::SparklesPC] ^= 1;
            assert(!Octoroks::CodeMatches(code));
            code.words[Octoroks::SparklesPC] ^= 1;
            for (U32 pc : {School::PC, School::PC - 8, School::PC + 4, 0x49e74cu, 0x49e640u})
                read(pc);
            assert(School::CodeMatches(code));
            code.words[School::PC] ^= 1;
            assert(!School::CodeMatches(code));
            code.words[School::PC] ^= 1;
            for (U32 offset : {0, 4, 8, 12}) read(Swamp::PC + offset);
            assert(Swamp::CodeMatches(code));
            code.words[Swamp::PC + 12] ^= 1;
            assert(!Swamp::CodeMatches(code));
            code.words[Swamp::PC + 12] ^= 1;
            for (auto [address, expected] : Town::HitGuards) {
                read(address);
                assert(code.Read(address) == expected);
            }
            read(Town::LayoutPC - 8);
            for (U32 pc : {Town::StartPC, Town::WavePC, Town::LayoutPC}) {
                read(pc - 4);
                read(pc);
                read(pc + 4);
                assert(Town::Instruction(pc, code.words[pc]) != code.words[pc]);
            }
            for (U32 pc : {0x46c29c, 0x3ba6a8, 0x3ba6c0, 0x3ba540, 0x3ba594, 0x3ba610}) read(pc);
            assert(Town::CodeMatches(code));
            code.words[Town::LayoutPC + 4] ^= 1;
            assert(!Town::CodeMatches(code));
            code.words[Town::LayoutPC + 4] ^= 1;
            read(Town::LayoutTablePC);
            const U32 layouts = code.words.at(Town::LayoutTablePC);
            for (U32 wave = 0; wave < Town::Waves; ++wave)
                read(layouts + wave * 4);
            Town::Hook hook;
            hook.generator.seed(7);
            Town::enabled = true;
            code.Write(Town::Current, 7500);
            code.Write(Town::Limit, 7500);
            std::array<U32, 16> regs{};
            hook.Handle(code, regs, Town::StartSVC);
            Town::enabled = false;
            U32 red = 0, blue = 0;
            for (U32 layout : CheckTownOrder(code, hook, true)) {
                for (; layout; layout >>= 2) {
                    red += (layout & 3) == 1;
                    blue += (layout & 3) == 2;
                }
            }
            assert(red == 50 && blue == 27);
            code.words[Town::WavePC + 4] ^= 1;
            assert(!Town::CodeMatches(code));
            code.words[Town::WavePC + 4] ^= 1;
            for (auto site : Shop::Sites) {
                code.words[site.pc + 8] ^= 1;
                assert(!Shop::CodeMatches(code));
                code.words[site.pc + 8] ^= 1;
            }
        }
        for(U32 pc:{SpawnPC,RestorationSpawnPC}) {
            Memory m;f.clear();f.seekg(pc-0x100000);
            for(unsigned i=0;i<SpawnCode.size();++i){U32 w=0;f.read(reinterpret_cast<char*>(&w),4);m.words[pc+4*i]=w;}
            spawn_matched|=SpawnCodeMatches(m,pc);
        }
        assert(spawn_matched);
        // Verify the healing-fairy profile, low-nibble role extraction, and
        // both native drop paths' type2/actor0x10 assignments.
        for(auto [at,expected]:std::array<std::pair<U32,U32>,7>{{
            {0x675328,0x00070010},{0x675338,0x31f1e4},{0x31f438,0xe200000f},
            {0x2384d8,0xe3800002},{0x2384fc,0xe3a02010},
            {0x547858,0xe3800002},{0x547878,0xe3a02010}}}) {
            U32 word=0;f.clear();f.seekg(at-0x100000);
            f.read(reinterpret_cast<char*>(&word),4);assert(word==expected);
        }
        // Installed pickup dispatch identifies magic jars, bomb and arrow refill
        // items, plus the get-item IDs for sticks and both nut quantities.
        for(const auto [type,target,word]:std::array<std::array<U32,3>,11>{{
            {4,0x428dc4,0xe3a0108f},{11,0x428dc4,0xe3a0108f},
            {5,0x428ddc,0xe3a01093},{8,0x428df4,0xe3a01094},
            {9,0x428e0c,0xe3a01095},{10,0x428e24,0xe3a01096},
            {12,0x428d40,0xe3a05028},{13,0x428d38,0xe3a05019},
            {23,0x428d48,0xe3a0502a},{14,0x428e54,0xe3a0107a},
            {15,0x428e6c,0xe3a01079}}}) {
            U32 actual=0;f.clear();f.seekg(0x428c24+type*4-0x100000);
            f.read(reinterpret_cast<char*>(&actual),4);assert(actual==target);
            f.seekg(target-0x100000);f.read(reinterpret_cast<char*>(&actual),4);
            assert(actual==word);
        }
        // Native En_Item00 pickup dispatch: these five types grant rupee items.
        // Validate classification against the installed binary, not only the filter.
        for(const auto [type, target, item]:std::array<std::array<U32,3>,5>{{
            {0,0x428c98,0x84},{1,0x428cb8,0x85},{2,0x428cd8,0x87},
            {19,0x428d18,0x8a},{20,0x428cf8,0x88}}}) {
            U32 word=0;f.clear();f.seekg(0x428c24+type*4-0x100000);
            f.read(reinterpret_cast<char*>(&word),4);assert(word==target);
            f.seekg(target+8-0x100000);f.read(reinterpret_cast<char*>(&word),4);
            assert(word==(0xe3a01000|item));
        }
    }
    std::cout<<"Deku Playground, Honey & Darling, Town and Swamp Shooting Galleries, Swordsman's School, boss damage, enemy and repeat chest rewards, damage scaling, healing, overflow, heart/rupee/fairy/magic/ammo-drop filtering and code guards passed.\n";
}
