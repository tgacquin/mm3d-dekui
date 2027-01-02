// SPDX-License-Identifier: GPL-2.0-or-later
// clang++ -std=c++20 -Isrc tools/mm3d/difficulty_check.cpp -o /tmp/difficulty-check
#include "mm3d/deku_playground.h"
#include "mm3d/doggy_racetrack.h"
#include "mm3d/honey_darling.h"
#include "mm3d/koume_targets.h"
#include "mm3d/town_shooting_gallery.h"
#include "mm3d/swamp_shooting_gallery.h"
#include "mm3d/spirit_house.h"
#include "mm3d/treasure_chest_shop.h"
#include "mm3d/romani_ranch.h"
#include "mm3d/beaver_race.h"
#include "mm3d/beaver_timing.h"
#include "mm3d/fisherman.h"
#include "mm3d/fisherman_text.h"
#include "mm3d/swordsman_school.h"
#include "mm3d/classic_tatl.h"
#include "mm3d/classic_koume.h"
#include "mm3d/classic_spider_house.h"
#include "mm3d/classic_octoroks.h"
#include "mm3d/difficulty.h"
#include "mm3d/death_penalties.h"
#include "mm3d/repeat_chests.h"
#include "mm3d/screen_shrink.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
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
namespace Shrink = MM3D::ScreenShrink;
constexpr U32 SnowheadBoulderCall = 0x52959c;

namespace Playground = MM3D::DekuPlayground;
namespace Shop = MM3D::HoneyDarling;
namespace Town = MM3D::TownShootingGallery;
namespace Swamp = MM3D::SwampShootingGallery;
namespace Spirit = MM3D::SpiritHouse;
namespace Dogs = MM3D::DoggyRacetrack;
namespace Ranch = MM3D::RomaniRanch;
namespace Beaver = MM3D::BeaverRace;
namespace Fish = MM3D::Fisherman;
namespace ChestShop = MM3D::TreasureChestShop;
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
        const U32 original = grave ? 0x60 : 0x0f, swapped = grave ? 0x0f : 0x60;
        m.Write(row + 0x32, original);
        r[8] = 0;
        run(Koume::RewardIcon);
        assert(r[1] == swapped);
        r[8] = 1;
        r[0] = row + 1;
        m.Write(row + 0x33, original);
        run(Koume::RewardIcon);
        assert(r[1] == original);
        r[0] = row;

        for (auto site : {Koume::ScheduleReward, Koume::ScheduleFlaggedReward}) {
            auto schedule = [&](U32 icon) {
                r[1] = 0;
                r[2] = icon;
                r[14] = r[15] = 0;
                run(site);
                assert(r[1] == 0 && r[14] == Koume::Sites[site].pc + 4 && r[15] == 0x601a08);
                return r[2];
            };
            assert(schedule(original) == swapped);
            assert(schedule(0xff) == 0xff);
            assert(schedule(swapped) == swapped);
            m.Write(Koume::Slot, 0);
            assert(schedule(original) == original);
            m.Write(Koume::Slot, 1);
            m.Write(row + 40, 0);
            assert(schedule(original) == original);
            m.Write(row + 40, grave ? Koume::GraveText : Koume::CruiseText);
        }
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
    namespace PR = MM3D::ProjectRestoration;
    PR::incompatible = true;
    assert(!Octoroks::Enabled());
    PR::incompatible = false;
    for (bool on : {false, true})
        for (U32 scene : {0x45u, 0x13u, 0x49u})
            for (U32 params : {0u, 1u})
                for (U32 model : {0u, 2u}) {
                    auto options = PR::Defaults;
                    options[PR::Ice] = on;
                    options[PR::Deku] = false;
                    PR::requested_disabled = PR::DisabledMask(options);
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
                    PR::requested_disabled = PR::DisabledMask(PR::Defaults);
                    r[15] = Octoroks::SparklesPC + 4;
                    r[1] = 5;
                    Octoroks::Handle(actor, r, Octoroks::SparklesSVC);
                    assert(!r[1] && r[15] == (classic ? 0x3a1b3c : Octoroks::SparklesPC + 4));
                    assert(actor.emitter == (classic ? 0 : 42));
                }
    assert(Octoroks::Enabled());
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

void CheckDoggyRacetrack() {
    namespace D = Dogs;
    assert(!D::enabled);
    Memory code;
    for (const auto& [pc, word] : D::Guards)
        code.Write(pc, word);
    U32 svc = D::FirstSVC;
    for (const auto& [pc, word, next] : D::Sites) {
        assert(D::Instruction(pc, word) == (0xef000000 | svc++));
        assert(D::Instruction(pc, word ^ 1) == (word ^ 1));
        code.Write(pc, word);
        code.Write(pc + 4, next);
    }
    assert(D::CodeMatches(code));
    for (auto& entry : code.words) {
        entry.second ^= 1;
        assert(!D::CodeMatches(code));
        entry.second ^= 1;
    }
    for (const auto& [pc, word, next] : D::Sites)
        code.Write(pc, D::Instruction(pc, word));
    assert(D::CodeMatches(code));

    Memory m;
    std::array<U32, 16> r{};
    D::Hook hook;
    hook.generator.seed(234);
    auto run = [&](D::SiteIndex site) { hook.Handle(m, r, site); };
    auto row = [](U32 i) { return D::DogTable + i * D::DogStride; };
    for (U32 i = 0; i < D::DogCount; ++i) {
        // Unique profile values expose duplicate picks and mismatched phases.
        m.Write(row(i) + D::SpeedClass, (i << 16) | (i + 1));
        m.Write(row(i) + D::SwitchPoint, ((0x3539 + i) << 16) | (i + 8));
    }
    const auto original = m.words;
    std::array<U32, D::DogCount> last{};
    for (bool hard : {false, true, true, false}) {
        D::enabled = hard;
        std::array<U32, D::DogCount> speeds{};
        U32 seen = 0;
        for (U32 i = 0; i < D::DogCount; ++i) {
            r[0] = row(i);
            run(D::InitialSpeed);
            assert(r[0] >= 1 && r[0] <= D::DogCount);
            if (!hard)
                assert(r[0] == i + 1);
            speeds[i] = r[0];
            seen |= 1u << (r[0] - 1);
        }
        assert(seen == (1u << D::DogCount) - 1);
        if (hard)
            assert(speeds != last);
        last = speeds;
        D::enabled = !hard; // Pending changes must wait until the next race.
        for (U32 i = 0; i < D::DogCount; ++i) {
            for (auto site : {D::EarlyPace, D::StartingPace, D::EarlySpeed, D::LateSpeed,
                              D::SwitchPointRead, D::SprintSpeed}) {
                r[0] = row(i);
                auto expected = r;
                expected[site == D::SprintSpeed ? 1 : 0] = speeds[i] + (site == D::SwitchPointRead ? 7 : 0);
                run(site);
                assert(r == expected);
            }
        }
        assert(m.words == original);
        auto result = m;
        constexpr U32 host = 0x900000;
        r[4] = host;
        r[5] = host + 0xb00;
        for (U32 place = 1; place <= D::DogCount; ++place) {
            r[1] = (place << 3) | 7;
            run(D::PayoutPlace);
            assert(r[1] == (hard && (place == 4 || place == 5) ? 6 : place));
            for (U32 bet : {10, 40, 50, 70, 80, 90}) {
                const U32 paid = r[1] == 1 ? 3 * bet : r[1] == 2 ? 2 * bet : r[1] <= 5 ? bet : 0;
                const U32 message = place == 1 ? 0x352a : place == 2 ? 0x352b : paid ? 0x352c : 0x352d;
                result.Write(host + D::PayoutOffset, paid);
                result.Write(r[5] + D::ResultTextOffset, 0xabcd0000 | message);
                hook.Handle(result, r, D::BonusPayout);
                assert((r[0] >= 150) == (paid >= 150 && (!hard || place == 1)));
                assert(result.Read(host + D::PayoutOffset) == paid);
            }
        }
    }
    D::enabled = false;
}

void CheckFishermanText() {
    namespace Text = MM3D::FishermanText;
    constexpr U32 owner = 0x100000, base = 0x200000, entry = base + 16;
    Memory m;
    m.Write(owner + 4, base);
    m.Write(owner + 8, entry);
    m.Write(owner + 12, 128);
    m.Write(owner + 16, 20);
    m.Write(base, 0x47534d47);
    m.Write(base + 4, 1);
    m.Write(base + 8, 1);
    m.Write(base + 12, 2);
    m.Write(entry, Text::Rules);

    // Price variants can start on either half of a word. Preserve the fee
    // and every byte outside the score digit, even after repeated lookups.
    for (U32 offset : {40, 42}) {
        for (std::string fee : {"20", "40", "60"}) {
            const auto rules = "20 points, " + fee + " Rupees";
            m.Write(entry + 12, offset);
            m.Write(entry + 16, U32(rules.size()));
            for (U32 i = 36; i < 68; i += 4)
                m.Write(base + i, 0xabababab);
            for (U32 i = 0; i < rules.size(); ++i) {
                auto& word = m.words.at(base + ((offset + i) & ~3u));
                const U32 shift = ((offset + i) & 3) * 8;
                word = (word & ~(255u << shift)) | (U32(rules[i]) << shift);
            }
            const auto original = m.words;
            for (bool hard : {false, true, true, false}) {
                Text::Message(m, owner, Text::Rules, hard);
                const auto row = Text::Archive::ReadRow(m, base, 128, 1, Text::Rules, true);
                assert(row && row->bytes == (hard ? "22" : "20") + rules.substr(2));
            }
            assert(m.words == original);
        }
    }

    // Include a message-end control with its required halfword alignment.
    for (std::string note : {"20 points within two minutes!", "20 points en deux minutes",
                             "20 puntos en dos minutos", "20 o più punti in 2 minuti",
                             "2 Minuten 20 Punkte", "20 pontos em dois minutos",
                             "20 punktów w ciągu dwóch minut", "20 очков за две минуты",
                             "ﻦﻴﺘﻘﻴﻗﺩ ﻝﻼﺧ ﺔﻄﻘﻧ 20", "2分钟内获得20分"}) {
        note += '\x7f';
        note.resize(((note.size() + 1) & ~size_t(1)) + 2, '\0');
        const auto original = note;
        assert(Text::RewriteNote(note, false, true));
        assert(note.find("22") != note.npos && note.size() == original.size());
        assert(!Text::RewriteNote(note, false, true));
        assert(Text::RewriteNote(note, false, false) && note == original);
    }
    std::string unknown = "20 points";
    assert(!Text::RewriteNote(unknown, false, true) && unknown == "20 points");
}

namespace Timing = Beaver::Timing;

void CheckBeaverTiming() {
    Timing::Run run;
    for (const U32 count : {20, 25}) {
        for (const auto start : Beaver::Starts) {
            for (const bool hard : {true, false}) {
                std::ostringstream log;
                run.Begin(log, count, start.seconds, hard);
                U32 limit = (hard ? Beaver::StartSeconds(count, start.seconds != 120) : start.seconds) * 100;
                // The first ring takes 12s. With 2s splits thereafter the
                // tightest point is just before collecting the first bonus.
                U32 elapsed = 1200;
                for (U32 i = 0; i < count; ++i) {
                    run.Record(log, limit, limit - elapsed);
                    limit += hard ? 300 : 0;
                    elapsed += 200;
                }
                run.Record(log, limit, limit - elapsed, Timing::FinishSVC, true);
                assert(!run.target && run.rings == count && run.elapsed == elapsed);
                assert(log.str().find("per ring: Ring 1.") != std::string::npos);
                assert(log.str().find("start: 13s. Suggested start for a 4s margin: 16s") != std::string::npos);
            }
        }
    }
    std::ostringstream log;
    run.Begin(log, 25, 120, false);
    for (U32 i = 1; i <= 25; ++i)
        run.Record(log, 12000, 12000 - i * 300);
    run.Record(log, 12000, 12000 - 8251, Timing::FinishSVC, true);
    assert(run.checkpoint == "Finish" && run.tightest == 751);
    assert(log.str().find("start: 8s. Suggested start for a 4s margin: 12s") != std::string::npos);
    for (U32 event : {Timing::FinishSVC, Timing::TimeoutSVC}) {
        std::ostringstream incomplete;
        run.Begin(incomplete, 20, 100, false);
        run.Record(incomplete, 10000, 9100);
        run.Record(incomplete, 10000, event == Timing::TimeoutSVC ? 0 : 200, event, false);
        assert(!run.target && incomplete.str().find("No estimate") != std::string::npos);
    }
}

void CheckBeaverRace() {
    Beaver::Hook race;
    std::array<U32, 16> regs{};
    regs[5] = 0x123456;
    for (const auto& layout : Beaver::Layouts) {
        assert(Beaver::Instruction(layout.ring, Beaver::RingWord) == (0xef000000 | Beaver::RingSVC));
        assert(Beaver::Instruction(layout.ring, 0) == 0);
        for (auto start : Beaver::Starts) {
            const auto pc = layout.first_start + start.offset;
            assert(Beaver::Instruction(pc, Beaver::TimerWord) == (0xef000000 | Beaver::TimerSVC));
            assert(Beaver::Instruction(pc, 0) == 0);
            for (bool hard : {false, true}) {
                Beaver::enabled = hard;
                regs[1] = start.seconds;
                const U32 count = start.offset < 0x104 ? 25 : 20;
                const U32 expected = count == 20 ? (start.seconds == 120 ? 31 : 29)
                                                : (start.seconds == 120 ? 25 : 21);
                race.StartRace(regs, count);
                assert(regs[0] == 4 && regs[1] == (hard ? expected : start.seconds));
                Memory m;
                m.Write(Beaver::Entrance, Beaver::RaceStart);
                m.Write(Beaver::State, 4);
                m.Write(Beaver::Limit + 4, 0);
                m.Write(Beaver::Remaining + 4, 0);
                U32 limit = regs[1] * 100;
                m.Write(Beaver::Limit, limit);
                m.Write(Beaver::Remaining, limit - 137);
                Beaver::enabled = !hard; // Changes apply on the next start.
                for (unsigned i = 0; i < count; ++i) {
                    race.PassRing(m, regs);
                    limit += hard ? 300 : 0;
                    assert(regs[0] == regs[5] && m.Read(Beaver::Limit) == limit);
                    assert(m.Read(Beaver::Remaining) == limit - 137);
                }
                race.PassRing(m, regs);
                assert(m.Read(Beaver::Limit) == limit);
            }
        }
    }
    Beaver::enabled = true;
    regs[1] = 120;
    race.StartRace(regs, 0);
    assert(regs[1] == 120 && !race.initial);
    race.StartRace(regs, 20);
    constexpr U32 initial = 3100;
    Memory valid;
    valid.words = {{Beaver::Entrance, Beaver::RaceStart}, {Beaver::State, 4},
                   {Beaver::Limit, initial}, {Beaver::Remaining, 1},
                   {Beaver::Limit + 4, 0}, {Beaver::Remaining + 4, 0}};
    for (auto [at, value] : std::array<std::pair<U32, U32>, 8>{{
             {Beaver::Entrance, 0x8e00}, {Beaver::State, 3}, {Beaver::Remaining, 0},
             {Beaver::Remaining, initial + 1}, {Beaver::Limit, initial - 1}, {Beaver::Limit, initial + 1},
             {Beaver::Limit + 4, 1}, {Beaver::Remaining + 4, 1}}}) {
        Memory m = valid;
        m.Write(at, value);
        auto before = m.words;
        race.PassRing(m, regs);
        assert(m.words == before);
    }
    race.PassRing(valid, regs);
    assert(valid.Read(Beaver::Remaining) == 301);
    Beaver::enabled = false;
}

void CheckFisherman() {
    assert(!Fish::enabled);
    for (const auto [timer, landing, score] : Fish::Layouts) {
        assert(Fish::Instruction(timer, Fish::TimerWord) == (0xef000000 | Fish::TimerSVC));
        assert(Fish::Instruction(landing, Fish::LandingWord) == (0x0f000000 | Fish::LandingSVC));
        assert(Fish::Instruction(landing - Fish::AirOffset, Fish::AirWord) == (0xef000000 | Fish::AirSVC));
        assert(Fish::Instruction(score, Fish::ScoreWord) == (0x2f000000 | Fish::ScoreSVC));
        for (bool hard : {false, true, false}) {
            Fish::enabled = hard;
            for (U32 points : {20, 21, 22, 23}) {
                std::array<U32, 16> regs{};
                regs[0] = points;
                regs[15] = score + 4;
                Fish::HandleScore(regs);
                assert(regs[15] == score + (hard && points < 22 ? 4 : 0x4c));
            }
        }
        assert(Fish::Instruction(timer + 4, Fish::TimerWord) == Fish::TimerWord);
        assert(Fish::Instruction(landing, Fish::LandingWord ^ 1) == (Fish::LandingWord ^ 1));
    }
    constexpr U32 host = 0x1000, player = 0x2000, path = 0x3000;
    Memory mem;
    mem.Write(host + 0x300, path);
    mem.Write(host + 0x304, 4);
    // Great Bay Coast, cleared layout, center island path 12.
    constexpr std::int16_t corners[]{-1168, -370, -781, -1039, -366, -781,
                                     -1041, -362, -654, -1168, -365, -652};
    for (unsigned i = 0; i < 12; i += 2)
        mem.Write(path + i * 2, std::uint16_t(corners[i]) | (U32(corners[i+1]) << 16));
    mem.Write(player + 0x24, std::bit_cast<U32>(-1100.f));
    mem.Write(player + 0x2c, std::bit_cast<U32>(-710.f));
    mem.Write(player + 0x94, 2);
    const auto read = [&](U32 at) { return mem.Read(at); };
    constexpr U32 none = 0xffffffff;
    unsigned rolls = 0;
    const auto land = [&](U32 previous, U32 island, U32 lit, unsigned choice) {
        mem.Write(host + 0x320, lit);
        std::array<U32, 16> regs{};
        regs[0] = previous;
        regs[4] = host;
        regs[5] = island;
        regs[6] = player;
        regs[15] = 0x39c574;
        Fish::HandleLanding(regs, read, [&](unsigned n) { assert(n == 12); ++rolls; return choice; });
        if (regs[15] == 0x39c64c) {
            assert(regs[0] == previous);
            return lit;
        }
        assert(regs[15] == 0x39c5b8 && regs[0] < 3);
        return regs[0] + (regs[0] >= lit);
    };
    assert(land(1, none, 2, 0) == 2);
    Fish::enabled = true;
    assert(land(none, none, 2, 0) == 2); // Start or repeat center contact.
    assert(land(1, 1, 2, 0) == 2);
    mem.Write(player + 0x94, 128);
    assert(land(1, none, 2, 0) == 2);
    mem.Write(player + 0x94, 2);
    mem.Write(player + 0x24, std::bit_cast<U32>(-694.f));
    assert(land(1, none, 2, 0) == 2); // Fisherman's island.
    mem.Write(player + 0x24, std::bit_cast<U32>(-1100.f));
    mem.words.erase(path);
    assert(land(1, none, 2, 0) == 2);
    mem.Write(path, std::uint16_t(corners[0]) | (U32(corners[1]) << 16));
    assert(rolls == 0);
    for (U32 previous = 0; previous < 4; ++previous) {
        for (U32 lit = 0; lit < 4; ++lit) {
            std::array<unsigned, 4> hits{};
            for (unsigned choice = 0; choice < 12; ++choice)
                ++hits.at(land(previous, none, lit, choice));
            for (U32 i = 0; i < 4; ++i)
                assert(hits[i] == (i == lit ? 6 : i == previous ? 0 : lit == previous ? 2 : 3));
        }
    }
    assert(rolls == 4 * 4 * 12);

    // Each flight from an outer island rolls once, even over a long jump.
    Fish::Jump jump;
    unsigned air_rolls = 0;
    const auto frame = [&](U32 flags, unsigned choice) {
        std::array<U32, 16> regs{};
        regs[1] = flags;
        regs[4] = host;
        regs[6] = player;
        regs[15] = 0x39c510;
        jump.Update(regs, read, [&](unsigned n) { assert(n == 30); ++air_rolls; return choice; });
        const U32 lit = mem.words.at(host + 0x320);
        if (regs[15] == 0x39c510) {
            assert(regs[0] == player);
            return lit;
        }
        assert(regs[15] == 0x39c5b8 && regs[0] < 3);
        return regs[0] + (regs[0] >= lit);
    };
    for (U32 previous = 0; previous < 4; ++previous) {
        mem.Write(host + 0xbac, previous);
        for (U32 lit = 0; lit < 4; ++lit) {
            mem.Write(host + 0x320, lit);
            std::array<unsigned, 4> hits{};
            for (unsigned choice = 0; choice < 30; ++choice) {
                frame(129, choice);
                for (int tick = 1; tick <= 20; ++tick) {
                    const auto result = frame(tick == 1 ? 4 : 0, choice);
                    if (tick == 6)
                        ++hits.at(result);
                    else
                        assert(result == lit);
                }
            }
            for (U32 i = 0; i < 4; ++i)
                assert(hits[i] == (i == lit ? 24 : i == previous ? 0 : lit == previous ? 2 : 3));
        }
    }
    mem.Write(host + 0xbac, none);
    frame(129, 0);
    for (int i = 0; i < 20; ++i)
        frame(0, 0);
    mem.Write(host + 0xbac, 0);
    for (U32 flags : {129, 4, 0, 0, 32, 0, 0, 0, 0, 0, 0, 0})
        frame(flags, 0);
    Fish::enabled = false;
    for (U32 flags : {129, 4, 0, 0, 0, 0, 0, 0})
        frame(flags, 0);
    assert(air_rolls == 4 * 4 * 30);
}

void CheckRomaniRanch() {
    using namespace Ranch;
    assert(!Ranch::enabled);
    for (U32 pc : MarkerPCs) {
        assert(Ranch::Instruction(pc, MarkerBranch) == (0x0f000000 | MarkerSVC));
        assert(Ranch::Instruction(pc + 4, MarkerBranch) == MarkerBranch);
        assert(Ranch::Instruction(pc, MarkerBranch ^ 1) == (MarkerBranch ^ 1));
        for (U32 params = 0; params < 0x10000; ++params) {
            assert(MarkerTarget(pc + 4, params, false) == pc + 0x240);
            const bool alien = ((params >> 4) & 15) == 1;
            assert(MarkerTarget(pc + 4, params, true) == pc + (alien ? 0x24c : 0x240));
        }
    }
    for (auto [progress, ranch, invasion] : Layouts) {
        Memory code;
        code.Write(progress - 4, 0xee002a10);
        code.Write(progress, 0xeddf0a34);
        code.Write(progress + 4, 0xeeb80ac0);
        code.Write(progress + 8, 0xee200a20);
        code.Write(progress + 216, 0x3991a2b4);
        for (U32 pc : {ranch, invasion}) {
            code.Write(pc - 4, 0xe2810c0e);
            code.Write(pc, 0xe2800011);
            code.Write(pc + 4, pc == ranch ? 0xe15c0000 : 0xe1500002);
        }
        for (U32 pc : {progress, ranch, invasion}) {
            const U32 word = code.words.at(pc);
            const U32 svc = pc == progress ? RateSVC : DeadlineSVC;
            assert(Ranch::Instruction(pc, word) == (0xef000000 | svc));
            assert(Ranch::Instruction(pc, word ^ 1) == (word ^ 1));
            assert(Ranch::Instruction(pc + 4, word) == word);
            assert(Ranch::CodeMatches(code, pc));
            for (auto& [address, value] : code.words) {
                value ^= 1;
                assert(!Ranch::CodeMatches(code, pc));
                value ^= 1;
            }
        }
    }

    // Slow, normal and Fast time reach the same endpoint at different real times.
    const float hard_rate = std::bit_cast<float>(ProgressRate(true));
    assert(2057 * hard_rate < 1.f && 2058 * hard_rate > 1.f);
    for (U32 step : {1, 2, 3}) {
        for (U32 spawn : {6826, 7126, 12000}) {
            assert(ArrivalDeadline(spawn, false) == spawn + 3601);
            assert(ArrivalDeadline(spawn, true) == spawn + 2058);
            for (U32 now = 6826; now < 14336; now += step) {
                const U32 elapsed = now > spawn ? now - spawn : 0;
                const float native = elapsed * std::bit_cast<float>(ProgressRate(false));
                const float hard = elapsed * hard_rate;
                assert(std::abs(hard - native * 1.75f) < 0.000001f);
                assert((hard > 1.f) == (now >= ArrivalDeadline(spawn, true)));
                assert((native > 1.f) == (now >= ArrivalDeadline(spawn, false)));
            }
        }
    }
}

void CheckTreasureChestShop() {
    namespace T = ChestShop;
    assert(!T::enabled);
    assert(T::Instruction(T::DurationPC, T::DurationWord) == (0xef000000 | T::SVC));
    assert(T::Instruction(T::DurationPC, T::DurationWord ^ 1) == (T::DurationWord ^ 1));
    assert(T::Instruction(Spirit::PC, T::DurationWord) == T::DurationWord);
    Memory code;
    code.Write(T::DurationPC - 4, 0xaafffff9);
    code.Write(T::DurationPC, 0xe3a0102d);
    code.Write(T::DurationPC + 4, 0xe3a00004);
    code.Write(T::DurationPC + 8, 0xeb020505);
    assert(T::CodeMatches(code));
    for (auto& [address, word] : code.words) {
        word ^= 1;
        assert(!T::CodeMatches(code));
        word ^= 1;
    }
    std::array<U32, 16> regs{};
    regs.fill(0xfeed);
    for (bool hard : {false, true, false}) {
        T::enabled = hard;
        auto expected = regs;
        expected[1] = hard ? 35 : 45;
        T::Handle(regs);
        assert(regs == expected);
    }
}

void CheckSpiritHouse() {
    std::array<U32, 16> r{};
    assert(!Spirit::enabled);
    assert(Spirit::Instruction(Spirit::PC, Spirit::Word) == (0xef000000 | Spirit::SVC));
    assert(Spirit::Instruction(Spirit::PC, Spirit::Word ^ 1) == (Spirit::Word ^ 1));
    assert(Spirit::Instruction(0x3b7eb0, Spirit::Word) == Spirit::Word);
    for (bool hard : {false, true, false}) {
        Spirit::enabled = hard;
        Spirit::Handle(r);
        assert(r[1] == (hard ? 120 : 180));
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
                for (const auto& [pc, word] : Town::HitGuards) m.Write(pc, word);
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

namespace Swords = MM3D::SwordDamage;

void CheckSwordDamage() {
    namespace S = Swords;
    struct Tables : Memory {
        U32 Read8(U32 at) const {
            return (words.at(at & ~3u) >> (8 * (at & 3))) & 255;
        }
    } memory;
    for (const auto& [address, value] : S::Guards)
        memory.Write(address, value);
    memory.Write(S::MeleeTable + 12, 0x02010804); // Kokiri
    assert(!S::weaker_gilded && !S::weaker_great_fairy);

    for (U32 i = 0; i < S::Sites.size(); ++i) {
        const auto& site = S::Sites[i];
        for (U32 pc : {site.original_pc, site.restoration_pc}) {
            memory.Write(pc - 4, site.before);
            memory.Write(pc, site.instruction);
            memory.Write(pc + 4, site.after);
            assert(CodeMatches(memory, pc));
            assert(Instruction(pc, site.instruction) == (0xef000000 | (S::FirstSVC + i)));
            assert(Instruction(pc, site.instruction ^ 1) == (site.instruction ^ 1));
            for (U32 at : {pc - 4, pc, pc + 4, S::MeleeTable + 28, S::SpinTable}) {
                memory.words[at] ^= 1;
                assert(!CodeMatches(memory, pc));
                memory.words[at] ^= 1;
            }
        }
        const auto original = memory.words;
        for (bool gilded : {false, true}) {
            for (bool fairy : {false, true}) {
                S::weaker_gilded = gilded;
                S::weaker_great_fairy = fairy;
                const U32 expected[] = {0, 1, 2, gilded ? 2u : 3u, fairy ? 3u : 4u, 5, 6};
                for (U32 sword = 0; sword <= 6; ++sword) {
                    std::array<U32, 16> regs{};
                    if (i == S::Melee || i == S::FollowUp) {
                        const U32 dest = i == S::Melee ? 7 : 8;
                        regs[0] = sword;
                        regs[dest] = S::MeleeTable;
                        auto wanted = regs;
                        wanted[dest] += 8 * expected[sword];
                        S::Handle(memory, regs, i);
                        assert(regs == wanted);
                        if (sword >= 1 && sword <= 4) {
                            assert(memory.Read8(regs[dest] + 6) == expected[sword]);
                            assert(memory.Read8(regs[dest] + 7) == expected[sword] * 2);
                            assert(memory.Read8(regs[dest] + 4) == 4 && memory.Read8(regs[dest] + 5) == 8);
                        }
                    } else if (sword >= 1 && sword <= 4) {
                        regs[3] = S::SpinTable + ((i == S::QuickGreat || i == S::ChargedGreat) ? 4 : 0);
                        regs[i == S::QuickGreat || i == S::QuickRegular ? 2 : 0] = sword - 1;
                        auto wanted = regs;
                        wanted[3] = expected[sword];
                        S::Handle(memory, regs, i);
                        assert(regs == wanted);
                    }
                }
                assert(memory.words == original);
            }
        }
    }
    S::weaker_gilded = S::weaker_great_fairy = false;
}

namespace Cruise = MM3D::KoumeTargets;

void CheckKoumeTargets() {
    namespace C = Cruise;
    using Pattern = C::Pattern;
    namespace Offset = C::Offset;
    constexpr U32 targetRadius = 0x258, targetAction = 0x2e093c;
    Memory m;
    std::array<U32, 16> r{};
    C::Hook hook;
    hook.generator.seed(123);
    constexpr U32 actor = 0x100000, koume = 0x200000, stack = 0x300000;
    constexpr U32 chain = stack + Offset::ChainMatrixOnStack, model = stack + 128;
    auto run = [&](C::SiteIndex site) { hook.Handle(m, r, site); };
    auto put = [&](U32 at, float value) { m.Write(at, std::bit_cast<U32>(value)); };
    auto get = [&](U32 at) { return std::bit_cast<float>(m.words.at(at)); };
    auto near = [](float x, float y) { return std::abs(x - y) < 0.001f; };
    auto spawn = [&] {
        r[4] = actor;
        r[0] = targetAction;
        put(actor + targetRadius, 15.f);
        m.Write(actor + Offset::DespawnTimer, 38); // Native spawn also clears the hit flag.
        run(C::Spawn);
        assert(m.Read(actor + Offset::TargetAction) == targetAction);
    };
    assert(!C::enabled);
    constexpr U32 record = MM3D::GuestAddress::KoumeRecordWord;
    for (U32 best : {19u, 24u, 29u, 30u, 45u}) {
        const U32 saved = (best << 16) | 0xabcd;
        m.Write(record, saved);
        for (bool hard : {false, true, false}) {
            C::enabled = hard;
            const U32 required = hard && best < 30 ? 30 : best + 1;
            const auto checkRecord = [&](C::SiteIndex site, U32 base, U32 dest) {
                r[base] = C::RecordBase;
                auto expected = r;
                expected[dest] = ((required - 1) << 16) | 0xabcd;
                run(site);
                assert(r == expected && m.Read(record) == saved);
            };
            checkRecord(C::FinishRecord, 2, 1);
            checkRecord(C::ReturnRecord, 0, 2);
            checkRecord(C::DisplayRecord, 0, 0);
        }
    }
    m.Write(koume + Offset::Child, actor);
    m.Write(koume + Offset::ChainModel, 0x1234);
    m.Write(actor + Offset::TargetModel, 0x5678);
    put(koume + Offset::WorldX, 100);
    put(koume + Offset::WorldY, 200);
    put(koume + Offset::WorldZ, 300);
    r[5] = koume;
    C::enabled = true;
    // Both speeds in both directions, plus the pendulum and teleport.
    // Each spawn reuses the actor address.
    constexpr std::size_t variants = 6;
    std::set<std::pair<Pattern, float>> seen;
    for (int i = 0; i < 512 && seen.size() < variants; ++i) {
        spawn();
        const auto pattern = hook.target.pattern;
        const float speed = hook.target.orbitSpeed;
        assert(hook.target.frame == 0 && !hook.target.drawn && hook.target.drawnYaw == 0);
        assert(get(actor + targetRadius) == 15.f);
        const bool blink = pattern == Pattern::Blink;
        const bool swing = pattern == Pattern::Pendulum;
        if (blink || swing)
            assert(speed == 1.f);
        else {
            assert(std::abs(speed) == 1.f || std::abs(speed) == 1.15f);
            assert(pattern == (speed < 0 ? Pattern::Clockwise : Pattern::Counterclockwise));
        }
        if (!seen.emplace(pattern, speed).second)
            continue;
        float lastSide = 0, lastY = 0;
        for (U32 frame = 0; frame < 240; ++frame) {
            const U32 tick = frame % 30;
            // Circles and swings must stay visible and hittable throughout.
            const bool visible = !blink || tick < 27;
            assert(hook.target.orbitSpeed == speed);
            // Rotate the camera 90 degrees after 48 ticks. Screen-right
            // then points down the negative world Z axis.
            const bool turned = frame >= 48;
            m.Write(actor + Offset::ShapeRotation, turned ? 0x40000000 : 0);
            put(chain, turned ? 0 : 0.007f);
            put(chain + 32, turned ? -0.007f : 0);
            put(chain + 12, 100);
            put(chain + 28, 190);
            put(chain + 44, 300);
            r[13] = stack;
            run(C::Chain);
            assert(r[0] == 0); // All harder targets move independently of the chain.
            // Native child placement copies the chain's translation.
            for (U32 row = 0; row < 3; ++row)
                put(model + 12 + row * 16, get(chain + 12 + row * 16));
            r[13] = model;
            run(C::Target);
            assert(r[0] == (visible ? 0x5678u : 0u));
            if (visible) {
                // All three local axes stay full size, including during the swing.
                for (U32 col = 0; col < 12; col += 4) {
                    const float length = std::hypot(get(model + col), get(model + col + 16),
                                                    get(model + col + 32));
                    assert(std::abs(length - 0.008f) < 0.000001f);
                }
                assert(near(get(model + 8), turned ? 0.008f : 0));
                assert(near(get(model + 40), turned ? 0 : 0.008f));
                const float x = get(model + 12) - 2500 * get(model + 4) - 100;
                const float y = get(model + 28) - 2500 * get(model + 20) - 200;
                const float z = get(model + 44) - 2500 * get(model + 36) - 300;
                const float side = turned ? -z : x;
                assert(near(turned ? x : z, 0));
                assert(near(std::hypot(side, y - 8), 48));
                if (blink) {
                    if (frame != 0) {
                        const bool moved = !near(side, lastSide) || !near(y, lastY);
                        assert(moved == (tick == 0));
                    }
                } else if (swing) {
                    assert(y <= 8.001f);
                    if (frame % 20 == 0)
                        assert(near(side, 0) && near(y, -40));
                    if (frame % 20 == 10)
                        assert(near(side, frame % 40 == 10 ? 48 : -48) && near(y, 8));
                    // Compare distance per tick near the bottom and the turning points.
                    const float travel = std::hypot(side - lastSide, y - lastY);
                    if (frame % 20 == 1)
                        assert(travel > 11);
                    if (frame % 20 == 11)
                        assert(travel > 0 && travel < 1);
                } else {
                    // Check the actual hit center across multiple revolutions.
                    const double angle = 2 * std::numbers::pi * frame * speed / 48;
                    assert(near(side, 48 * std::sin(angle)));
                    assert(near(y, 8 - 48 * std::cos(angle)));
                }
                lastSide = side;
                lastY = y;
            }
            r[15] = 0;
            run(C::RegisterCollision);
            assert(r[15] == (visible ? 0 : C::TargetReturnPC));
            assert(hook.target.frame == frame + 1);
        }

        // Score just before a teleport or while the target is moving.
        // Registration advances the pattern before the game reports the hit.
        hook.target.frame = blink ? 26 : 6;
        r[13] = model;
        run(C::Target);
        assert(r[0] == 0x5678);
        const auto impact = m.words;
        run(C::RegisterCollision);
        const U32 frameAfterHit = hook.target.frame;
        assert(hook.target.Visible() == !blink);
        m.Write(actor + Offset::ShapeRotation, 0);
        for (U32 remaining = 38; remaining > 0; --remaining) {
            m.Write(actor + Offset::DespawnTimer, (1u << 16) | remaining);
            r[13] = stack;
            const auto beforeChain = m.words;
            run(C::Chain);
            assert(m.words == beforeChain);
            assert(r[0] == 0);
            // The arrow moves the target and then lodges in a wall.
            const float position = remaining > 30 ? float(remaining) : 30.f;
            put(model + 12, position);
            r[13] = model;
            run(C::Target);
            assert(r[0] == 0x5678 && get(model + 12) == position);
            for (U32 row = 0; row < 3; ++row)
                for (U32 col = 0; col < 3; ++col) {
                    const U32 at = model + 16 * row + 4 * col;
                    assert(m.Read(at) == impact.at(at));
                }
            r[15] = 0;
            run(C::RegisterCollision);
            assert(!r[15] && hook.target.frame == frameAfterHit);
        }
    }
    assert(seen.size() == variants);
    // Both native ten-hit checks must retain their original load and comparison.
    for (U32 pc : {0x2b2a84u, 0x52a150u}) {
        assert(C::Instruction(pc, 0xe1d129ba) == 0xe1d129ba);
        assert(C::Instruction(pc + 4, 0xe352000a) == 0xe352000a);
    }
    C::enabled = false;
    spawn();
    assert(get(actor + targetRadius) == 15 && !hook.target.actor);
    const auto before = m.words;
    run(C::Chain);
    assert(r[0] == 0x1234);
    run(C::Target);
    assert(r[0] == 0x5678);
    r[15] = 0;
    run(C::RegisterCollision);
    assert(r[1] == koume + Offset::CollisionContext && !r[15] && m.words == before);

    for (const auto& [pc, word] : C::Guards)
        m.Write(pc, word);
    for (const auto& [pc, word, next] : C::Sites) {
        m.Write(pc, word);
        m.Write(pc + 4, next);
    }
    assert(C::CodeMatches(m));
    U32 svc = C::FirstSVC;
    for (const auto& [pc, word, next] : C::Sites) {
        assert(C::Instruction(pc, word) == (0xef000000 | svc++));
        m.Write(pc, word ^ 1);
        assert(!C::CodeMatches(m));
        m.Write(pc, C::Instruction(pc, word));
        assert(C::CodeMatches(m));
        m.Write(pc + 4, next ^ 1);
        assert(!C::CodeMatches(m));
        m.Write(pc + 4, next);
    }
    for (const auto& [pc, word] : C::Guards) {
        m.Write(pc, word ^ 1);
        assert(!C::CodeMatches(m));
        m.Write(pc, word);
    }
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
    constexpr std::array<U32, 3> targets{4500, 4000, 3500};
    for (U32 day = 0; day < targets.size(); ++day) {
        const U32 address = 0x776388 + day * 4;
        const U32 record = 4000 + day * 1000;
        m.Write(address, record);
        for (bool hard : {false, true, false}) {
            P::enabled = hard;
            const U32 target = hard ? targets[day] : record;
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
            checkTime(P::ResultText, 0, hard ? target - 1 : record);
            assert(m.Read(address) == record);
            constexpr U32 lift = 0x200000;
            constexpr U32 normal = std::bit_cast<U32>(0.1f);
            constexpr U32 height = std::bit_cast<U32>(0.15f);
            const U32 horizontal = hard ? std::bit_cast<U32>(0.085f) : normal;
            r[4] = lift;
            m.Write(lift + 0x58, normal);
            m.Write(lift + 0x5c, height);
            m.Write(lift + 0x60, normal);
            for (int pass = 0; pass < 2; ++pass) {
                r[5] = ~0u;
                handle(P::PlatformInit);
                assert(r[5] == 0 && r[4] == lift);
                assert(m.Read(lift + 0x58) == horizontal && m.Read(lift + 0x60) == horizontal);
                assert(m.Read(lift + 0x5c) == height);
            }
            r[4] = lift + 0x220;
            m.Write(lift + 0x70, std::bit_cast<U32>(12.f));
            for (int frame = 0; frame < 3; ++frame) {
                handle(P::Platform);
                assert(std::bit_cast<float>(s[0]) == (hard ? 15.f : 12.f));
            }
            assert(m.Read(lift + 0x70) == std::bit_cast<U32>(12.f));
            assert(m.Read(lift + 0x58) == horizontal && m.Read(lift + 0x60) == horizontal);
        }
        P::enabled = true;
        r[0] = address;
        const U32 win = targets[day] - 1;
        r[3] = win;
        r[15] = 0;
        handle(P::SaveRecord);
        assert(m.Read(address) == (day ? win : record));
        assert(r[15] == (day ? 0 : P::RecordReturn));
        P::enabled = false;
        r[3] = win; // Option switched off after the finish
        r[15] = 0;
        handle(P::SaveRecord);
        assert(r[15] == P::RecordReturn);
        assert(m.Read(address) == (day ? win : record));
    }
    P::enabled = true;
    for (U32 address : {0x776384u, 0x776389u, 0x776394u}) {
        m.Write(address, 1234);
        r[0] = address;
        handle(P::ResultText);
        assert(r[0] == 1234);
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
    constexpr U32 goht=attacker+0x4000, game=0x30000000, player=game+0x40000;
    m.words[goht] = 0xff09016e;
    m.words[attacker+0x128] = goht;
    assert(hit() == 2); // A regular enemy with a boss parent
    m.words[attacker] = 0x1207017a;
    assert(hit() == 1); // Goht's boulders and stalactites
    m.words[attacker+0x128] = 0;
    assert(hit() == 2);
    m.words[attacker] = m.words[goht];
    assert(hit() == 1); // Electricity uses Goht's own colliders
    m.words[attacker] = 0x120900cb;
    m.words[attacker+28] = 10;
    assert(hit() == 1); // Odolwa bug
    constexpr U32 majora = attacker+0x9000;
    m.words[sp+72] = majora;
    m.words[majora] = 0x000500d1;
    for (U32 type : {100,101}) {
        m.words[majora+28] = 0xff230000 | type;
        assert(hit()==1); // Remains and Incarnation fire
    }
    m.words[majora+28] = 102;
    assert(hit()==2);
    m.words[majora]=0x000900d1;
    m.words[majora+28]=30;
    assert(hit()==1);
    m.words[sp+72]=attacker;
    for (auto [pc,word] : KnockbackCode) m.words[pc]=word;
    assert(Instruction(KnockbackPC,KnockbackWord)==(0xef000000|KnockbackSVC));
    assert(Instruction(KnockbackPC, KnockbackWord) !=
           Shrink::Instruction(Shrink::GuardPC, Shrink::GuardWord));
    assert(Instruction(KnockbackPC,0)==0 && CodeMatches(m,KnockbackPC));
    for (auto [pc,word] : KnockbackCode) {
        m.words[pc]^=1;
        assert(!CodeMatches(m,KnockbackPC));
        m.words[pc]=word;
    }
    ScriptedHit pending;
    m.words[game+0x20dc]=player;
    m.words[sp+32]=game;
    m.words[sp+36]=player;
    m.words[sp+84]=0x20c600;
    m.words[player+0x11ee0]=0x81230308;
    const auto queue = [&](U32 source,U32 call,U32 owner=0) {
        std::array<U32,16> r{game,source,0xffff8123,8};
        r[14]=call+4;
        if (call==WhipStrikeCall) r[10]=owner;
        if (call==WhipThrowCall) r[4]=owner;
        pending.Observe(m,r,12);
        assert(r[0]==game+0x2000 && r[1]==source && r[2]==0xffff8123 && r[3]==8);
    };
    const auto scripted = [&](U32 frame=13) {
        return DamageMultiplier(m,sp,U32(-8),&pending,frame);
    };
    assert(scripted()==2); // Ignore stale r10 from a boss collision
    {
        // A normal Goron roll into a Snowhead boulder triggers knockback without damage.
        queue(attacker, 0x3197c8);
        std::array<U32, 16> hit{game, 0x097fa580, 0xfffff757, 0};
        hit[14] = SnowheadBoulderCall + 4;
        hit[15] = KnockbackPC + 4;
        auto expected = hit;
        expected[0] += 0x2000;
        pending.Observe(m, hit, 12);
        assert(hit == expected);
        assert(scripted() == 2); // The earlier boss hit was discarded.
    }
    queue(attacker,0x3197c8);
    assert(scripted()==1 && scripted()==2); // Fire ring, once
    for (U32 call : {WhipStrikeCall, WhipThrowCall}) {
        queue(0,call,majora);
        assert(scripted()==1);
        queue(0,call);
        assert(scripted()==2);
    }
    queue(0,FallingBlocksCall);
    assert(scripted()==1);
    queue(goht,0x497694);
    assert(scripted(12)==1);
    queue(attacker,0x3197c8);
    queue(0,0x24a984);
    assert(scripted()==2); // Replaced by another actor's request
    queue(attacker,0x3197c8);
    assert(scripted(15)==2);
    for (U32 at : {sp+32,sp+36,player+0x11ee0}) {
        queue(attacker,0x3197c8);
        m.words[at]^=1;
        assert(scripted()==2);
        m.words[at]^=1;
    }
    m.words[sp+84]=0x20cb48;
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

void CheckLightArrowRewards() {
    namespace E = MM3D::EnemyRewards;
    constexpr U32 sp = 0x30000000, actor = 0x20000000;
    for (U32 lr : {E::OriginalRandomDropReturn, E::RestorationRandomDropReturn}) {
        Memory m;
        for (auto [at, word] : E::RandomDropGuards(lr))
            m.Write(at, word);
        m.Write(sp + 48, actor);
        m.Write(actor + 0x124, 0x00200000);
        assert(E::Classify(m, sp, lr) == E::Source::Special);
        assert(E::Classify(m, sp, lr + 4) == E::Source::Normal);
        for (auto [at, word] : E::RandomDropGuards(lr)) {
            m.Write(at, word ^ 1);
            assert(E::Classify(m, sp, lr) == E::Source::Normal);
            m.Write(at, word);
        }
        for (bool reduced : {true, false}) {
            reduce_light_arrow_rewards = reduced;
            m.Write(sp + 8, LightArrowDrop());
            for (U32 flags : {0, 0x20, 0x21, 0x22, 0x60}) {
                m.Write(actor + 0x124, 0xff00ffff | (flags << 16));
                const bool bonus = flags == 0x20 || flags == 0x60;
                for (int rate : {0, 10}) {
                    special_rupee_drop_rate = rate;
                    rupee_drop_rate = 10 - rate;
                    std::array<U32, 16> regs{};
                    regs[2] = 14;
                    regs[13] = sp;
                    regs[14] = lr;
                    Spawn(m, regs);
                    assert((regs[15] == lr) == (bonus ? rate == 0 : rate == 10));
                }
            }
        }
    }
    rupee_drop_rate = special_rupee_drop_rate = 10;
}

void CheckRupeeTableRewards() {
    namespace E = MM3D::EnemyRewards;
    constexpr U32 sp = 0x30000000;
    for (U32 lr : {E::OriginalRandomDropReturn, E::RestorationRandomDropReturn}) {
        Memory m;
        for (auto [at, word] : E::RandomDropGuards(lr))
            m.Write(at, word);
        for (auto site : E::RupeeCalls(lr)) {
            m.Write(site.caller - 4, site.call);
            m.Write(site.caller - 20, 0xe3a03090);
            m.Write(sp + 92, site.caller);
            m.Write(sp + 56, 0x90);
            assert(E::Classify(m, sp, lr) == E::Source::Special);
            for (U32 at : {site.caller - 4, site.caller - 20, sp + 92, sp + 56}) {
                m.words[at] ^= 1;
                assert(E::Classify(m, sp, lr) == E::Source::Normal);
                m.words[at] ^= 1;
            }
            for (int rate : {0, 10}) {
                special_rupee_drop_rate = rate;
                rupee_drop_rate = 10 - rate;
                for (U32 type : {1, 2, 0x16}) { // Blue, red, returned shield
                    m.Write(sp + 8, type);
                    std::array<U32, 16> regs{};
                    regs[2] = 14;
                    regs[13] = sp;
                    regs[14] = lr;
                    Spawn(m, regs);
                    assert((regs[15] == lr) == (rate == 0 && type != 0x16));
                }
            }
        }
    }
    rupee_drop_rate = special_rupee_drop_rate = 10;
}

void CheckEnemyRewards() {
    namespace E = MM3D::EnemyRewards;
    constexpr U32 actor = 0x20000000, play = 0x21000000, sp = 0x30000000;
    Memory m;
    for (auto [at, word] : E::DirectDropGuards) m.Write(at, word);
    for (auto [at, word] : E::StunnedReDeadGuards) m.Write(at, word);
    m.Write(E::StunnedReDead.caller - 4, E::StunnedReDead.call);
    for (auto [at, word] : E::RandomDropGuards(E::RestorationRandomDropReturn)) m.Write(at, word);
    for (auto spawn : E::Spawns) {
        const auto& site = E::Sites[spawn.hook];
        const bool direct = spawn.hook == E::Takkuri || spawn.hook == E::LargeDodongo;
        const U32 saved = sp + (direct ? 28 : 60);
        const U32 lr = direct ? 0x23861c : 0x29a2f8;
        m.Write(site.caller - 4, site.call);
        m.Write(saved, actor);
        m.Write(saved + 32, site.caller);
        m.Write(saved + (spawn.hook == E::Takkuri ? 24 : 8), play);
        m.Write(play + 0x148, 0x80000000 | site.scene);
        m.Write(actor, 0x07050000 | site.actor);
        m.Write(actor + 8, std::bit_cast<U32>(float(spawn.x)));
        m.Write(actor + 16, std::bit_cast<U32>(float(spawn.z)));
        assert(E::Classify(m, sp, lr) == E::Source::Special);
        if (spawn.hook == E::ReDead) {
            m.Write(saved + 32, E::StunnedReDead.caller);
            m.Write(sp + 48, actor);
            assert(E::Classify(m, sp, lr) == E::Source::Special);
            for (auto [at, word] : E::StunnedReDeadGuards) {
                m.Write(at, word ^ 1);
                assert(E::Classify(m, sp, lr) == E::Source::Normal);
                m.Write(at, word);
            }
            m.Write(play + 0x148, 0x58);
            assert(E::Classify(m, sp, lr) == E::Source::Normal);
            m.Write(play + 0x148, site.scene);
            m.Write(sp + 48, 0);
            assert(E::Classify(m, sp, lr) == E::Source::Normal);
            m.Write(saved + 32, site.caller);
        }
        m.Write(sp + 8, 0x14);
        for (int rate : {0, 10, 0, 10}) {
            special_rupee_drop_rate = rate;
            rupee_drop_rate = 10 - rate;
            std::array<U32, 16> r{};
            r[2] = 14;
            r[13] = sp;
            r[14] = lr;
            Spawn(m, r);
            assert((r[15] == lr) == (rate == 0));
        }
        m.Write(play + 0x148, 0x58);
        assert(E::Classify(m, sp, lr) == E::Source::Normal);
        m.Write(play + 0x148, site.scene);
        m.Write(actor + 8, std::bit_cast<U32>(float(spawn.x + 1)));
        assert(E::Classify(m, sp, lr) == E::Source::Normal);
    }
    special_rupee_drop_rate = 4;
    for (int roll = 0; roll < 10; ++roll) {
        const auto draw = [roll]{ return roll; };
        assert(SuppressDrop(14, 19, draw, E::Source::Special) == (roll >= 4));
        assert(SuppressDrop(14, 19, draw));
        assert(!SuppressDrop(14, 3, draw, E::Source::Special));
    }
    m.Write(0x5559ac, 0xebf38a6d);
    m.Write(sp + 60, 0x5559b0);
    const auto loot = E::Classify(m, sp, 0x23861c);
    assert(loot == E::Source::ReturnedLoot && !SuppressDrop(14, 1, []{ return 9; }, loot));
    rupee_drop_rate = special_rupee_drop_rate = 10;
}

void CheckPayouts() {
    namespace C = MM3D::CuriosityShop;
    Memory m;
    for (auto [at, word] : C::Guards) m.Write(at, word);
    assert(C::CodeMatches(m));
    for (auto [at, word] : C::Guards) {
        m.Write(at, word ^ 1);
        assert(!C::CodeMatches(m));
        m.Write(at, Instruction(at, word));
        assert(C::CodeMatches(m));
    }
    assert(Instruction(C::Offer, 0x31d220b0) == (0x3f000000 | C::OfferSVC));
    constexpr U32 original[]{20,20,20,20,0,20,5,20,20,50,50,200,20,20,20,200,5,0,200,0,0};
    constexpr U32 changed[] {10,10,10,10,0,10,5, 5, 5,50,25,200, 5, 5,20,200,5,0,200,0,0};
    std::array<U32, 16> r{};
    r[5] = 0x20000000;
    for (bool on : {false, true, false}) {
        C::reduced = on;
        for (U32 i = 0; i < std::size(original); ++i) {
            const U32 addr = C::Prices + 2 * (19 + i);
            m.Write(addr & ~3u, original[i] << (8 * (addr & 2)));
            r[0] = r[2] = addr;
            C::Handle(m, r, C::OfferSVC);
            C::Handle(m, r, C::DialogueSVC);
            assert(r[0] == r[2] && r[2] == (on ? changed[i] : original[i]));
            m.Write(r[5] + 0x84, r[2]);
            m.Write(C::PendingRupees, 0xabcffffe);
            C::Handle(m, r, C::AcceptSVC);
            assert(r[2] == (r[0] == 25 ? 20 : r[0]));
            assert(m.Read(C::PendingRupees) == (r[0] == 25 ? 0xabcf0003 : 0xabcffffe));
        }
    }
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
void CheckQuickSpin() {
    Memory code;
    for (auto [pc, word] : QuickSpinCode)
        code.Write(pc, word);
    for (auto edit : SpinPayment)
        code.Write(edit.pc, edit.original);
    assert(CodeMatches(code, QuickSpinPC));
    for (auto edit : SpinPayment) {
        assert(CodeMatches(code, edit.pc));
        assert(Instruction(edit.pc, edit.original) == edit.replacement);
        assert(Instruction(edit.pc, 0) == 0);
        code.Write(edit.pc, edit.original ^ 1);
        assert(!CodeMatches(code, QuickSpinPC));
        for (auto other : SpinPayment)
            assert(!CodeMatches(code, other.pc));
        code.Write(edit.pc, edit.original);
    }
    assert(Instruction(0x45b2b0, 0xe320f000) == 0x15c4b28a);
    assert(Instruction(0x45b2b8, 0xe5992db4) == 0x1bfb65f8);
    assert(Instruction(0x45b200, 0xe5c4628a) == 0xe5c4628a);
    assert(Instruction(QuickSpinPC, QuickSpinWord) == (0xef000000 | QuickSpinSVC));
    assert(Instruction(QuickSpinPC, 0) == 0);
    assert(Instruction(QuickSpinPC + 4, QuickSpinWord) == QuickSpinWord);
    for (auto [pc, word] : QuickSpinCode) {
        code.Write(pc, word ^ 1);
        assert(!CodeMatches(code, QuickSpinPC));
        for (auto edit : SpinPayment) assert(!CodeMatches(code, edit.pc));
        code.Write(pc, word);
    }

    for (U32 sword = 0; sword < 4; ++sword) {
        for (int units = 0; units <= MM3D::MagicConsumption::MaxQuickSpinUnits; ++units) {
            assert(SpinParameters(sword, 0, false, units) == ((U32(units) << 8) | sword));
            assert(SpinParameters(sword, 0, true, units) == sword); // Sword beam
            assert(SpinParameters(sword, 0x200, false, units) == (0x200 | sword));
            assert(SpinParameters(sword, 0x100, false, units) == (0x100 | sword));
        }
    }
}

namespace Magic = MM3D::MagicConsumption;
void CheckMagicConsumption() {
    using Op = Magic::Operation;
    struct Guest : Memory {
        std::uint8_t Read8(U32 at) { return words.at(at); }
        void Write16(U32 at, std::uint16_t value) { words[at] = value; }
    } memory;
    constexpr U32 save = MM3D::GuestAddress::ActiveSave;
    constexpr U32 unlimited = MM3D::GuestAddress::WeekEventFlags + 14;
    constexpr U32 timer = 0x90003c;
    std::array<U32, 16> r{};
    assert(Magic::multiplier == 1);
    for (U32 quarters = 4; quarters <= 8; ++quarters) {
        for (bool chateau : {false, true}) for (bool cheat : {false, true}) {
            Magic::Drain drain;
            memory.Write(unlimited, chateau ? 8 : 0);
            const U32 factor = chateau || cheat ? 4 : quarters;
            auto apply = [&](Op op) { drain.Apply(op, memory, r, quarters / 4.f, cheat); };
            for (U32 mode = 0; mode < 8; ++mode) {
                for (U32 base : {0, 1, 2, 4, 8}) {
                    r[1] = base;
                    r[2] = mode;
                    apply(Op::Request);
                    assert(r[5] == (mode == 0 || mode == 4 || mode == 7 ? base * factor / 4 : base));
                    assert(r[1] == base && r[2] == mode);
                }
            }
            // Quick spins use the high byte of the sword effect for a mode 0 request.
            for (int units = 1; units <= Magic::MaxQuickSpinUnits; ++units) {
                Magic::Drain spins;
                constexpr U32 full_meter = 96;
                U32 balance = full_meter;
                r[4] = timer - 60;
                for (U32 i = 1; i <= 4; ++i) {
                    r[1] = (SpinParameters(1, 0, false, units) >> 8) & 0xff;
                    r[2] = 0;
                    spins.Apply(Op::Request, memory, r, quarters / 4.f, cheat);
                    spins.Apply(Op::Reserve, memory, r, quarters / 4.f, cheat);
                    r[1] = *memory.Read(r[4] + 142);
                    r[2] = balance;
                    spins.Apply(Op::Payment, memory, r, quarters / 4.f, cheat);
                    balance = r[1];
                    assert(balance == full_meter - i * units * factor / 4);
                }
            }
            // Only paid actions count toward the fractional cost.
            r[4] = timer - 60;
            for (U32 mode : {0, 4, 7}) {
                const U32 base = mode == 7 ? 1 : 2;
                U32 balance = 48;
                for (U32 i = 1; i <= 8; ++i) {
                    r[1] = base;
                    r[2] = mode;
                    apply(Op::Request);
                    if (mode == 7) {
                        r[0] = balance;
                        apply(Op::Immediate);
                        balance = r[0];
                    } else {
                        apply(Op::Reserve);
                        if (i == 1) { // Cancel, then reserve again.
                            apply(Op::Request);
                            apply(Op::Reserve);
                        }
                        r[1] = 8;
                        apply(Op::Request); // Rejected while the spin is active.
                        r[1] = *memory.Read(r[4] + 142);
                        r[2] = balance;
                        apply(Op::Payment);
                        balance = r[1];
                    }
                    assert(balance == 48 - i * base * factor / 4);
                }
            }
            for (U32 fill = 0; fill <= 96; ++fill) {
                memory.Write(MM3D::GuestAddress::MagicFill, fill);
                for (Op op : {Op::Arrow, Op::Bubble, Op::Beam, Op::Spikes}) {
                    r[0] = op == Op::Beam ? save : save + 256;
                    r[1] = op == Op::Bubble ? save + 256 : 8;
                    const U32 base = op == Op::Arrow ? 8 : op == Op::Beam ? 1 : 2;
                    apply(op);
                    const U32 cost = ((fill * 2 * factor) % 4 + base * factor) / 4;
                    assert((r[op == Op::Bubble] >= base) == (fill >= cost));
                }
                r[0] = fill;
                apply(Op::Startup);
                assert(r[0] == fill - ((fill + 1) * 2 * factor / 4 - fill * 2 * factor / 4));
            }
            for (U32 interval : {15, 17, 120}) {
                memory.Write(timer, interval);
                U32 spent = 0;
                for (U32 frame = 1; frame <= 4 * interval; ++frame) {
                    r[1] = *memory.Read(timer);
                    apply(Op::Tick);
                    if (r[1] == 0) {
                        ++spent;
                        r[1] = interval;
                        apply(Op::Reload);
                        assert(r[1] == interval);
                    } else {
                        memory.Write(timer, r[1]);
                    }
                    const U32 ticks = frame * factor / 4;
                    assert(spent == ticks / interval);
                    assert(memory.Read(timer) == interval - ticks % interval);
                }
            }
        }
    }
}

void CheckMagicCode(std::ifstream& file, bool restoration) {
    Memory code;
    auto load = [&](U32 pc) {
        file.seekg(pc - 0x100000);
        file.read(reinterpret_cast<char*>(&code.words[pc]), 4);
        assert(file);
    };
    load(0x68d628);
    for (auto site : Magic::Sites) {
        const U32 pc = restoration ? site.restoration : site.original;
        load(pc);
        load(pc + 4);
    }
    U32 svc = Magic::FirstSVC;
    for (auto site : Magic::Sites) {
        const U32 pc = restoration ? site.restoration : site.original;
        assert(Instruction(pc, *code.Read(pc)) == (0xef000000 | svc++));
        assert(Instruction(pc, 0) == 0 && CodeMatches(code, pc));
        assert(!CodeMatches(code, restoration ? site.original : site.restoration));
        code.Write(pc + 4, 0);
        assert(!CodeMatches(code, restoration ? Magic::Sites.front().restoration : Magic::Sites.front().original));
        code.Write(pc + 4, site.next);
    }
}

void CheckTimeLostOnDeath() {
    using MM3D::DeathPenalties::HoursLater;
    // Compute the departure cutoffs from wall-clock hours independently of
    // the game's elapsed-tick calculation, including fractional tick hours.
    constexpr U32 ticks[] = {0, 2731, 5462, 8192, 10923, 13654, 16384};
    for (int hours = 1; hours <= 6; ++hours) {
        const U32 dawn_cutoff = (6 - hours) * 65536 / 24;
        const U32 dusk_cutoff = (18 - hours) * 65536 / 24;
        for (U32 day = 1; day <= 3; ++day) {
            for (U32 time = 0; time < 65536; ++time) {
                const auto target = HoursLater(day, time, hours);
                const bool dawn = time >= dawn_cutoff && time < 16384;
                const bool dusk = time >= dusk_cutoff && time < 49152;
                assert(target && target->time == (time + ticks[hours]) % 65536);
                assert(target->day == day + dawn && target->crash == (day == 3 && dawn));
                assert(target->dawn == dawn && target->dusk == dusk);
            }
        }
    }
    for (int hours : {-1, 0, 7})
        assert(!HoursLater(3, 0x3fff, hours));
}

int main(int argc,char** argv) {
    CheckTimeLostOnDeath();
    CheckMagicConsumption();
    CheckQuickSpin();
    CheckPlayground();
    CheckSwordDamage();
    CheckKoumeTargets();
    CheckHoneyDarling();
    CheckTownShootingGallery();
    CheckSwampShootingGallery();
    CheckSpiritHouse();
    CheckDoggyRacetrack();
    CheckRomaniRanch();
    CheckBeaverRace();
    CheckBeaverTiming();
    CheckFisherman();
    CheckFishermanText();
    CheckTreasureChestShop();
    CheckKoume();
    CheckSpiderHouse();
    CheckOctoroks();
    CheckSwordsmanSchool();
    CheckBossDamage();
    CheckChests();
    CheckEnemyRewards();
    CheckRupeeTableRewards();
    CheckLightArrowRewards();
    CheckPayouts();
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
    namespace E = MM3D::EnemyRewards;
    const auto check_rate = [](std::atomic<int>& slider, U32 type, E::Source source = E::Source::Normal) {
        for (int rate = 0; rate <= 10; ++rate) {
            slider = rate;
            int rolls = 0, kept = 0;
            for (int i = 0; i < 10; ++i) {
                auto roll = [&] { ++rolls; return i; };
                kept += !SuppressDrop(0xe, type | 0x8000, roll, source);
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
        check_rate(special_rupee_drop_rate, LightArrowDrop(), E::Source::Special);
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
        CheckMagicCode(f, restoration);
        {
            Memory code;
            const auto read = [&](U32 at) {
                f.seekg(at - 0x100000);
                f.read(reinterpret_cast<char*>(&code.words[at]), 4);
                assert(f);
            };
            const auto [first, ring, clock] = Beaver::Layouts[restoration ? 0 : 1];
            for (auto start : Beaver::Starts) {
                read(first + start.offset - 4);
                read(first + start.offset);
                read(first + start.offset + 4);
            }
            for (U32 pc = ring - 0x78; pc <= ring + 0x18; pc += 4)
                read(pc);
            for (U32 pc = clock; pc <= clock + 0x84; pc += 4)
                read(pc);
            for (U32 at : {first - 0x2c, first + 0x30, first + 0xd8})
                read(at);
            assert(Beaver::CodeMatches(code, ring));
            for (auto start : Beaver::Starts)
                assert(Beaver::CodeMatches(code, first + start.offset));
            const U32 finish = Timing::FinishPC[restoration ? 0 : 1];
            for (U32 at : {finish + 0x244, finish + 0x25c})
                read(at);
            for (U32 pc = finish - 12; pc <= finish + Timing::TimeoutOffset + 8; pc += 4)
                read(pc);
            for (U32 pc : {finish, finish + Timing::TimeoutOffset}) {
                assert(Timing::Matches(code, pc));
                assert(Timing::Instruction(pc, code.words[pc]) != code.words[pc]);
                assert(Timing::Instruction(pc, 0) == 0);
            }
            code.words[finish] ^= 1;
            assert(!Timing::Matches(code, finish));
            code.words[ring - 4] ^= 1;
            assert(!Beaver::CodeMatches(code, ring) && !Beaver::CodeMatches(code, first));
            const auto [timer, landing, score] = Fish::Layouts[restoration ? 0 : 1];
            for (U32 pc = timer - 4; pc <= timer + 8; pc += 4)
                read(pc);
            for (U32 pc = landing - 0x68; pc <= landing + 0x330; pc += 4)
                read(pc);
            for (U32 pc = score - 12; pc <= score + 4; pc += 4)
                read(pc);
            assert(Fish::CodeMatches(code, score) && Fish::CodeMatches(code, landing - Fish::AirOffset));
            code.words[score - 4] ^= 1;
            assert(!Fish::CodeMatches(code, score) && !Fish::CodeMatches(code, timer));
            code.words[score - 4] ^= 1;
            assert(Fish::CodeMatches(code, timer) && Fish::CodeMatches(code, landing));
            code.words[landing + 0x70] ^= 1;
            assert(!Fish::CodeMatches(code, timer) && !Fish::CodeMatches(code, landing));
            const auto& layout = Ranch::Layouts[restoration ? 0 : 1];
            for (U32 pc : {layout.progress, layout.ranch_check, layout.invasion_check}) {
                read(pc - 4);
                read(pc);
                read(pc + 4);
            }
            read(layout.progress + 8);
            read(layout.progress + 216);
            assert(Ranch::CodeMatches(code, layout.progress));
            const U32 marker = Ranch::MarkerPCs[restoration ? 0 : 1];
            for (U32 at : {marker - 8, marker - 4, marker, marker + 4,
                           marker + 0x240, marker + 0x244, marker + 0x24c}) {
                read(at);
            }
            assert(Ranch::CodeMatches(code, marker));
            code.words[marker - 4] ^= 1;
            assert(!Ranch::CodeMatches(code, marker));
            for (const auto& guard : Swords::Guards)
                read(guard[0]);
            for (const auto& site : Swords::Sites) {
                const U32 pc = restoration ? site.restoration_pc : site.original_pc;
                for (U32 at = pc - 4; at <= pc + 4; at += 4)
                    read(at);
                assert(CodeMatches(code, pc));
            }
        }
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
            const U32 lr = restoration ? E::RestorationRandomDropReturn : E::OriginalRandomDropReturn;
            for (auto site : E::RupeeCalls(lr)) {
                f.seekg(site.caller - 20 - 0x100000);
                std::array<U32, 5> instructions{};
                f.read(reinterpret_cast<char*>(instructions.data()), sizeof(instructions));
                assert(f && instructions[0] == 0xe3a03090 && instructions[4] == site.call);
            }
            for (auto [at, word] : E::RandomDropGuards(lr)) {
                f.seekg(at - 0x100000);
                U32 actual{};
                f.read(reinterpret_cast<char*>(&actual), 4);
                assert(f && actual == word);
            }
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
            for (const auto [pc, word] : KnockbackCode) read(pc);
            assert(CodeMatches(code,KnockbackPC));
            for (const auto [pc, word] : QuickSpinCode) read(pc);
            for (auto edit : SpinPayment) read(edit.pc);
            assert(CodeMatches(code, QuickSpinPC));
            for (auto edit : SpinPayment) assert(CodeMatches(code, edit.pc));
            read(SnowheadBoulderCall - 0x14);
            read(SnowheadBoulderCall);
            assert(code.Read(SnowheadBoulderCall - 0x14) == 0xe3a03000); // MOV r3, #0
            assert(code.Read(SnowheadBoulderCall) == 0xebff68f1); // BL KnockbackPC
            for (const auto [at,word] : std::array<std::array<U32,2>,6>{{
                {0x6606ec,0x0900d1}, {0x34d62c,0xe3500064}, {0x34d634,0x13500065},
                {0x34d884,0xe3a03005}, {0x34d894,0xebfb0fa6}, {0x38a414,0xebfa57f7}}}) {
                read(at);
                assert(code.Read(at)==word);
            }
            read(0x6786e4); // En_Hakurock profile
            read(0x44f884); // ID passed to both child spawn calls
            read(0x660b5c); // Goht profile
            assert(code.Read(0x6786e4)==0x07017a && code.Read(0x44f884)==0x17a &&
                   code.Read(0x660b5c)==0x09016e);
            for (auto s : Koume::Sites) read(s.pc);
            for (auto s : Koume::Guards) read(s.pc);
            assert(Koume::CodeMatches(code));
            read(Chests::Offer);
            read(Chests::Open);
            for (const auto& entry : Chests::Checks) read(entry[0]);
            assert(Chests::CodeMatches(code));
            namespace E = MM3D::EnemyRewards;
            for (auto [pc, word] : E::DirectDropGuards) {
                read(pc);
                assert(code.Read(pc) == word);
            }
            for (auto [pc, word] : E::StunnedReDeadGuards) {
                read(pc);
                assert(code.Read(pc) == word);
            }
            read(E::StunnedReDead.caller - 4);
            assert(code.Read(E::StunnedReDead.caller - 4) == E::StunnedReDead.call);
            for (const auto& site : E::Sites) {
                read(site.caller - 4);
                assert(code.Read(site.caller - 4) == site.call);
            }
            read(0x5559ac);
            code.Write(0x30000000 + 60, 0x5559b0);
            assert(E::Classify(code, 0x30000000, 0x23861c) == E::Source::ReturnedLoot);
            for (auto [pc, word] : MM3D::CuriosityShop::Guards) read(pc);
            assert(MM3D::CuriosityShop::CodeMatches(code));
            for (auto [pc, word, next] : Playground::Sites) {
                read(pc);
                read(pc + 4);
            }
            read(Playground::RecordReturn);
            read(Playground::RecordReturn + 4);
            assert(Playground::CodeMatches(code));
            for (const auto& site : Cruise::Sites) {
                read(site.pc);
                read(site.pc + 4);
            }
            for (const auto& guard : Cruise::Guards)
                read(guard[0]);
            assert(Cruise::CodeMatches(code));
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
            for (U32 at = Spirit::PC - 4; at <= Spirit::PC + 8; at += 4)
                read(at);
            assert(Spirit::CodeMatches(code));
            for (U32 at = ChestShop::DurationPC - 4; at <= ChestShop::DurationPC + 8; at += 4)
                read(at);
            assert(ChestShop::CodeMatches(code));
            for (const auto& site : Dogs::Sites) {
                read(site.pc);
                read(site.pc + 4);
            }
            for (const auto& guard : Dogs::Guards)
                read(guard[0]);
            assert(Dogs::CodeMatches(code));
            for (U32 at = Spirit::PC - 4; at <= Spirit::PC + 8; at += 4) {
                code.words[at] ^= 1;
                assert(!Spirit::CodeMatches(code));
                code.words[at] ^= 1;
            }
            for (U32 offset : {0, 4, 8, 12}) read(Swamp::PC + offset);
            assert(Swamp::CodeMatches(code));
            code.words[Swamp::PC + 12] ^= 1;
            assert(!Swamp::CodeMatches(code));
            code.words[Swamp::PC + 12] ^= 1;
            for (const auto& [address, expected] : Town::HitGuards) {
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
        const U32 fairy_init = restoration ? 0x31f1e4 : 0x31f130;
        const U32 direct_fairy = restoration ? 0x2384d8 : 0x2382e4;
        const U32 timed_fairy = restoration ? 0x547858 : 0x5479c8;
        for (auto [at, expected] : std::array<std::pair<U32, U32>, 7>{{
                 {0x675328, 0x00070010}, {0x675338, fairy_init}, {fairy_init + 0x254, 0xe200000f},
                 {direct_fairy, 0xe3800002}, {direct_fairy + 0x24, 0xe3a02010},
                 {timed_fairy, 0xe3800002}, {timed_fairy + 0x20, 0xe3a02010}}}) {
            U32 word=0;f.clear();f.seekg(at-0x100000);
            f.read(reinterpret_cast<char*>(&word),4);assert(word==expected);
        }
        // Both builds use the same offsets from their En_Item00 jump table.
        const U32 pickup_table = restoration ? 0x428c24 : 0x428d7c;
        // Installed pickup dispatch identifies magic jars, bomb and arrow refill
        // items, plus the get-item IDs for sticks and both nut quantities.
        for(const auto [type,offset,word]:std::array<std::array<U32,3>,11>{{
            {4,0x1a0,0xe3a0108f},{11,0x1a0,0xe3a0108f},
            {5,0x1b8,0xe3a01093},{8,0x1d0,0xe3a01094},
            {9,0x1e8,0xe3a01095},{10,0x200,0xe3a01096},
            {12,0x11c,0xe3a05028},{13,0x114,0xe3a05019},
            {23,0x124,0xe3a0502a},{14,0x230,0xe3a0107a},
            {15,0x248,0xe3a01079}}}) {
            const U32 target = pickup_table + offset;
            U32 actual=0;f.clear();f.seekg(pickup_table+type*4-0x100000);
            f.read(reinterpret_cast<char*>(&actual),4);assert(actual==target);
            f.seekg(target-0x100000);f.read(reinterpret_cast<char*>(&actual),4);
            assert(actual==word);
        }
        // Native En_Item00 pickup dispatch: these five types grant rupee items.
        // Validate classification against the installed binary, not only the filter.
        for(const auto [type, offset, item]:std::array<std::array<U32,3>,5>{{
            {0,0x74,0x84},{1,0x94,0x85},{2,0xb4,0x87},
            {19,0xf4,0x8a},{20,0xd4,0x88}}}) {
            const U32 target = pickup_table + offset;
            U32 word=0;f.clear();f.seekg(pickup_table+type*4-0x100000);
            f.read(reinterpret_cast<char*>(&word),4);assert(word==target);
            f.seekg(target+8-0x100000);f.read(reinterpret_cast<char*>(&word),4);
            assert(word==(0xe3a01000|item));
        }
    }
    std::cout<<"Deku Playground, Honey & Darling, Koume targets, Town and Swamp Shooting Galleries, Spirit House, Doggy Racetrack, Treasure Chest Shop, Romani Ranch, Fisherman's Jumping Game, Beaver Race, Swordsman's School, boss and sword damage, enemy and repeat chest rewards, damage scaling, healing, overflow, heart/rupee/fairy/magic/ammo-drop filtering and code guards passed.\n";
}
