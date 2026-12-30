// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/simple_cheats.h"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <unordered_map>
using namespace MM3D::SimpleCheats;
struct Memory {
    std::unordered_map<U32,U32> words;
    std::optional<U32> Read(U32 a){auto i=words.find(a);return i==words.end()?std::nullopt:std::optional<U32>(i->second);}
    void Write(U32 a,U32 v){assert(words.contains(a));words[a]=v;}
};
Memory Fixture() {
    Memory m;for(auto [a,w]:Guards)m.words[a]=w;
    m.words[0x72f5c0]=0x9000000;m.words[0x900016c]=0x9100000;m.words[0x910013c]=0x0402;
    for(U32 a=0x775300;a<=0x7753ec;a+=4)m.words[a]=0xa5a5a5a5;
    m.words[0x234b18]=0x7753d4;m.words[0x234b1c]=0x7753de;
    m.words[0x7751fc]=0x12340006;
    Set(m,0x775312,80,2);Set(m,0x775314,16,2);
    return m;
}
void TestForgetSoaring() {
    Reset();
    auto m = Fixture();
    m.words[0x7753d0] = 0xffffffffu;
    auto expected = m.words;
    expected[0x7753d0] = 0xffff7fffu;
    for (int i = 0; i < 2; ++i) {
        Queue(ForgetSoaring);
        Tick(m, true);
        assert(result == 1 && m.words == expected);
    }
    // Learning the song again must stick on subsequent frames.
    m.words[0x7753d0] |= 0x8000u;
    Tick(m, true);
    assert(m.words[0x7753d0] == 0xffffffffu);

    m.words.erase(0x7753d0);
    const auto before = m.words;
    Queue(ForgetSoaring);
    Queue(Heal);
    Tick(m, true);
    assert(result == -1 && m.words == before);
}
void TestSoaringDestinations() {
    Reset();
    auto initial = Fixture();
    for (auto [address, word] : SoaringGuards)
        initial.words[address] = word;
    for (U32 first : {0xffu, 0u, 4u, 9u}) {
        auto m = initial;
        Set(m, 0x775322, first, 1);
        m.words[0x775324] = 0xabcd8000u | (first == 0xff ? 0u : 1u << first);
        auto expected = m.words;
        expected[0x775324] = 0xabcd83ffu;
        if (first == 0xff) expected[0x775320] = 0xa504a5a5u;
        Queue(SoaringDestinations);
        Tick(m, true);
        assert(result == 1 && m.words == expected);
        m.words[0x775324] = 0;
        Tick(m, true);
        assert(m.words[0x775324] == 0);
    }
    // Preserve every other save field, including the song and upper flag bits.
    for (U32 mask = 0; mask <= AllOwlStatues; ++mask) {
        auto m = initial;
        m.words[0x775324] = 0xabcdfc00u | mask;
        Set(m, 0x775322, mask ? 4 : 0xff, 1);
        auto expected = m.words;
        expected[0x775324] = 0xabcdfc00u;
        expected[0x775320] = 0xa5ffa5a5u;
        Queue(ResetOwlStatues);
        Tick(m, true);
        assert(result == 1 && m.words == expected);
        // A new strike must stay recorded on later ticks.
        m.words[0x775324] |= 1u << 7;
        Set(m, 0x775322, 7, 1);
        const auto after_strike = m.words;
        Tick(m, true);
        assert(m.words == after_strike);
    }
    for (auto [address, word] : SoaringGuards) {
        auto m = initial;
        m.words[address] = word ^ 1;
        const auto before = m.words;
        for (auto action : {SoaringDestinations, ResetOwlStatues}) {
            Queue(action);
            Queue(Heal);
            Tick(m, true);
            assert(result == -1 && m.words == before);
        }
    }
}
void TestRewardShortcuts() {
    namespace K = MM3D::ClassicKoume;
    namespace R = MM3D::SimpleCheats::RewardTests;
    auto save = Fixture();
    for (auto [pc, word] : SwampGuards)
        save.words[pc] = word;
    save.words[K::Week + 12] = save.words[K::Week + 20] = 0x12345601;
    save.words[K::Week + 24] = 0xabcdef00;
    for (U32 missing : {K::Week + 12, K::Week + 20, SwampGuards.front().first}) {
        auto invalid = save;
        invalid.words.erase(missing);
        auto before = invalid.words;
        Queue(CleanSwamp);
        Tick(invalid, true);
        assert(result == -1 && invalid.words == before);
    }
    auto expected = save.words;
    expected[K::Week + 12] |= 8;
    expected[K::Week + 20] |= 2;
    for (int i = 0; i < 2; ++i) {
        Queue(CleanSwamp);
        Tick(save, true);
        assert(result == 1 && save.words == expected);
    }

    Memory code;
    for (auto [pc, word] : R::Guards)
        code.words[pc] = word;
    assert(R::Matches(code));
    code.words[R::ChestPC] ^= 1;
    assert(!R::Matches(code));

    struct Guest {
        std::unordered_map<U32, U32> values;
        U32 Read32(U32 at) const { return values.at(at); }
        U32 Read16(U32 at) const { return Read32(at) & 0xffff; }
        U32 Read8(U32 at) const { return Read32(at) & 0xff; }
        void Write16(U32 at, U32 value) { values.at(at) = value; }
    };
    constexpr U32 actor = 0x900000, play = 0x910000;
    for (bool on : {false, true}) {
        one_koume_hit = reveal_grave_chest = on;
        const Guest boat{{{actor + 0x214, 123}, {K::Save + 0x2e, 0x20}, {K::Save + 0x2f, 0},
                          {R::WrongHits, 0}, {R::Hits, 1}, {R::Record, 19}}};
        auto check_boat = [&](U32 address, U32 value, U32 score) {
            auto guest = boat;
            guest.values.at(address) = value;
            auto after = guest.values;
            if (on && score)
                after[R::Hits] = score;
            std::array<U32, 16> r{};
            r[4] = actor;
            r[11] = K::Save;
            r[15] = R::BoatPC + 4;
            R::Handle(guest, r, R::BoatSVC);
            assert(r[0] == after.at(actor + 0x214) && guest.values == after);
            assert(r[15] == (on && score ? R::FinishCruise : R::BoatPC + 4));
        };
        check_boat(R::Hits, 0, 0);
        check_boat(R::Hits, 1, 21);
        check_boat(R::Hits, 35, 35);
        check_boat(R::Record, 24, 25);
        MM3D::KoumeTargets::enabled = true;
        check_boat(R::Hits, 1, 30);
        check_boat(R::Record, 30, 31);
        check_boat(R::WrongHits, 10, 0);
        MM3D::KoumeTargets::enabled = false;
        check_boat(R::Record, 0xffff, 0);
        check_boat(R::WrongHits, 10, 0);
        check_boat(actor + 0x214, 0, 0);
        check_boat(K::Save + 0x2e, 0, 0); // ordinary ferry
        check_boat(K::Save + 0x2e, 0x60, 0);
        check_boat(K::Save + 0x2f, 1, 0);
        for (U32 other : {0u, play + 0x148, play + 0xc260, actor + 0x1c, actor + 0x418}) {
            Guest chest{{{play + 0x148, 48}, {play + 0xc260, 0},
                         {actor + 0x1c, 0xb190}, {actor + 0x418, K::Heart}}};
            if (other)
                chest.values.at(other) ^= 1;
            const auto before = chest.values;
            std::array<U32, 16> r{};
            r[4] = actor;
            r[5] = play;
            r[15] = R::ChestPC + 4;
            R::Handle(chest, r, R::ChestSVC);
            assert(r[0] == play && chest.values == before);
            assert(r[15] == (on && !other ? R::VisibleChest : R::ChestPC + 4));
        }
    }
    Reset();
    assert(!one_koume_hit && !reveal_grave_chest);
}

void TestSpiderToken() {
    Memory code;
    for (auto [pc, word] : SpiderToken::Guards)
        code.words[pc] = word;
    assert(SpiderToken::Matches(code));
    code.words[SpiderToken::PC] ^= 1;
    assert(!SpiderToken::Matches(code));
    struct Counts {
        U32 value;
        U32 Read16(U32 at) const {
            assert(at == SpiderToken::Counts || at == SpiderToken::Counts + 2);
            return (value >> (at == SpiderToken::Counts ? 0 : 16)) & 0xffff;
        }
        void Write16(U32 at, U32 count) {
            if (at == SpiderToken::Counts)
                value = (value & 0xffff0000) | count;
            else
                value = (value & 0xffff) | (count << 16);
        }
    };
    for (bool on : {false, true})
        for (U32 scene : {0x26u, 0x27u, 0x28u, 0x29u})
            for (U32 count : {0u, 9u, 29u, 30u})
                for (U32 caller : {0x233cdcu, 0x1234u}) {
                    one_skulltula = on;
                    Counts m{scene == 0x27 ? (count << 16) | 7 : 0x70000 | count};
                    const auto before = m.value;
                    std::array<U32, 16> r{};
                    r[0] = scene;
                    r[14] = caller;
                    r[15] = SpiderToken::PC + 4;
                    SpiderToken::Handle(m, r);
                    const bool active = on && caller == 0x233cdc && (scene == 0x27 || scene == 0x28);
                    assert(r[1] == SpiderToken::Base && r[0] == scene && r[14] == caller);
                    assert(r[15] == (active && count == 30 ? 0x239778 : SpiderToken::PC + 4));
                    assert(m.value == (active && count < 30 ? (scene == 0x27 ? 0x1d0007 : 0x7001d) : before));
                }
    Reset();
    assert(!one_skulltula);
}
void TestBomberCatch() {
    using namespace BomberCatch;
    Memory initial;
    for (auto [addr, word] : BomberCatch::Guards)
        initial.words[addr] = word;
    assert(Matches(initial));
    initial.words[PC] ^= 1;
    assert(!Matches(initial));
    initial.words[PC] ^= 1;
    for (auto addr : {WeekMask, EventMask, Caught, Order + 4})
        initial.words[addr & ~3u] = 0xa0a0a0a0;

    std::array<U32, 5> order{1, 2, 3, 4, 5};
    do {
        for (U32 count = 0; count < 5; ++count) {
            auto m = initial;
            Set(m, Caught, count, 1);
            for (U32 i = 0; i < count; ++i)
                Set(m, Order + i, order[i], 1);
            const U32 index = order[count] - 1;
            const auto before = m.words;
            PrepareLastCatch(m, count, index);
            if (count == 4) {
                assert(m.words == before);
                continue;
            }
            assert(Get(m, Caught, 1) == 4 && Get(m, Order + 4, 1) == 0xa0);
            U32 seen = 1u << index;
            for (U32 i = 0; i < 4; ++i) {
                const auto id = Get(m, Order + i, 1).value();
                assert(id >= 1 && id <= 5 && (i >= count || id == order[i]));
                seen |= 1u << (id - 1);
            }
            assert(seen == 31);
            const auto mask = 0xbfu ^ (1u << index);
            assert(Get(m, WeekMask, 1) == mask && Get(m, EventMask, 1) == mask);
            assert(Get(m, Caught - 2, 2) == 0xa0a0 && Get(m, WeekMask + 1, 1) == 0xa0);
        }
    } while (std::next_permutation(order.begin(), order.end()));
    for (U32 id : {0u, 1u, 6u}) {
        auto m = initial;
        Set(m, Caught, 1, 1);
        Set(m, Order, id, 1);
        const auto before = m.words;
        PrepareLastCatch(m, 1, 0);
        assert(m.words == before);
    }
    one_bomber = true;
    Reset();
    assert(!one_bomber);
}
int main(int argc,char** argv) {
    one_town_hit = true;
    Reset();
    assert(!one_town_hit);
    for (U32 arrows : {0, 12, 30, 40, 50}) {
        auto save = Fixture();
        Set(save, Ammunition[0].count, arrows, 1);
        auto expected = save;
        expected.words[0x7753cc] = (save.words[0x7753cc] & ~7u) | 1;
        Set(expected, Ammunition[0].count, std::min(arrows, 30u), 1);
        Queue(SmallestQuiver);
        Tick(save, true);
        assert(result == 1 && save.words == expected.words);
    }
    TestRewardShortcuts();
    TestSpiderToken();
    TestBomberCatch();
    TestForgetSoaring();
    TestSoaringDestinations();
    auto m=Fixture();Reset();const auto initial=m.words;
    Tick(m,true);assert(ready&&m.words==initial);
    for(int bad=0;bad<5;++bad) {
        m=Fixture();Reset();Queue(Rupees500);continuous=511;
        if(bad==1)m.words[Guards[0].first]^=1;
        if(bad==2)m.words[0x910013c]=0x0102;
        if(bad==3)m.words.erase(0x775384);
        if(bad==4)Set(m,0x775312,0,2);
        const auto before=m.words;Tick(m,bad!=0);
        assert(!ready&&result==-1&&pending==0&&m.words==before);
    }
    m=Fixture();Reset();Queue(Rupees500);Tick(m,true);
    assert(Get(m,0x775318,2)==500&&m.words[0x775318]>>16==0xa5a5);
    assert(m.words[0x7751fc]==0x12340000);
    Set(m,0x775318,123,2);Tick(m,true);assert(Get(m,0x775318,2)==123); // Once only.
    Queue(Rupees0);Tick(m,true);assert(Get(m,0x775318,2)==0);
    Queue(Heal);Tick(m,true);assert(Get(m,0x775314,2)==80);
    Queue(Hearts20);Tick(m,true);assert(Get(m,0x775312,2)==320&&Get(m,0x775314,2)==320);
    for(U32 unlocked:{0u,1u})for(U32 upgrade:{0u,1u}) {
        Set(m,0x77531e,unlocked,1);Set(m,0x77531f,upgrade,1);Set(m,0x775317,4,1);
        Queue(Magic);Tick(m,true);assert(Get(m,0x775317,1)==(unlocked?(upgrade?96u:48u):4u));
    }
    m=Fixture();Reset();Queue(Masks);Queue(Items);Tick(m,true);
    // Masks have fixed slots. A misplaced Deku Mask bypasses the rewind question.
    assert(Get(m,0x775371,1)==0x32);
    for(U32 i=0;i<24;++i)assert(Get(m,0x77536c+i,1)==MM3D::MaskInventory::BySlot[i]);
    const auto granted=m.words;
    for(U32 mismatch=0;mismatch<=24;++mismatch) {
        for(U32 i=0;i<24;++i)Set(m,0x77536c+i,i==mismatch?0xff:0x32+i,1);
        const auto before=m.words;
        MM3D::MaskInventory::RepairLegacyOrder(m);
        assert(m.words==(mismatch==24?granted:before));
    }
    MM3D::MaskInventory::RepairLegacyOrder(m);
    assert(m.words==granted);
    for(U32 i=0;i<7;++i)assert(Get(m,0x775384+i,1)==0x12);
    assert(Get(m,0x775354,1)==0xa5&&Get(m,0x77538b,1)==0xa5);
    assert(Get(m,0x775355,1)==1&&Get(m,0x775364,1)==16);
    Queue(Gilded);Tick(m,true);assert(Get(m,0x775352,1)==0x23&&Get(m,0x775353,1)==0xa5);
    Queue(Razor);Queue(Defense);Tick(m,true);assert(Get(m,0x775352,1)==0x22&&Get(m,0x775320,1)==1);
    const U32 upgrades=m.words[0x7753cc],quest=m.words[0x7753d0];
    Queue(Bags);Queue(Songs);Tick(m,true);
    assert(m.words[0x7753cc]==((upgrades&~63u)|27u));
    assert(m.words[0x7753d0]==(quest|0x0101f7cfu));
    for(unsigned i=0;i<Ammunition.size();++i) {
        const auto& a=Ammunition[i];continuous=1u<<i;
        Set(m,a.slot,255,1);Set(m,a.count,0,1);Tick(m,true);assert(Get(m,a.count,1)==0);
        Set(m,a.slot,a.item,1);Tick(m,true);assert(Get(m,a.count,1)==a.amount);
        continuous=0;Set(m,a.count,2,1);Tick(m,true);assert(Get(m,a.count,1)==2);
    }
    continuous=384;Set(m,0x77531e,1,1);Set(m,0x77531f,1,1);Tick(m,true);
    assert(Get(m,0x775314,2)==80&&Get(m,0x775317,1)==96);
    m=Fixture();Reset();
    Queue(DungeonKeys);Tick(m,true);assert(result==1);
    for(U32 i=0;i<4;++i) {
        assert(Get(m,0x7753d4+i,1)==0xa5);
        assert(Get(m,0x7753de + i,1)==99);
    }
    // Test a previously absent boss key and preserve every neighboring byte.
    Set(m,0x7753d5,6,1);Queue(DungeonKeys);Tick(m,true);
    assert(Get(m,0x7753d5,1)==7);
    for(U32 a=0x7753d8;a<0x7753ee;++a)
        if(a<0x7753de||a>0x7753e1)assert(Get(m,a,1)==0xa5);
    for(unsigned bad=0;bad<2;++bad) {
        m=Fixture();Reset();Queue(DungeonKeys);Queue(Heal);
        if(bad==0)m.words.erase(0x7753e0);else m.words[0x234b18]++;
        const auto before=m.words;Tick(m,true);assert(result==-1&&before==m.words);
    }
    for (Action action : {WoodfallFairies, SnowheadFairies}) {
        m=Fixture(); Reset();
        for (auto [at, word] : FairyGuards) m.words[at]=word;
        m.words[FairyCounts]=0x03040702;
        auto expected=m.words;
        expected[FairyCounts]=action==WoodfallFairies ? 0x0304070f : 0x03040f02;
        Queue(action); Tick(m,true);
        assert(result==1 && m.words==expected && !dungeon_ready);
        m.words[FairyCounts]=0; Tick(m,true);
        assert(m.words[FairyCounts]==0);
        for (auto at : {FairyCounts, FairyGuards[0].first, FairyGuards[1].first}) {
            auto invalid=m; invalid.words.erase(at);
            auto before=invalid.words;
            Queue(action); Queue(Hearts20); Tick(invalid,true);
            assert(result==-1 && invalid.words==before);
        }
    }
    {
        namespace Bombers = MM3D::ClassicBombers;
        m = Fixture();
        Reset();
        for (const auto& site : Bombers::Sites) {
            m.words[site.pc] = site.word;
            m.words[site.pc + 4] = site.next;
        }
        for (const auto& site : Bombers::Lineup::Code)
            m.words[site.pc] = site.word;
        Bombers::status = Bombers::Status::On;
        m.words[Bombers::Quest] |= Bombers::Notebook;
        m.words[Bombers::Week] = 0x13572468;
        for (U32 byte = 0; byte < 256; ++byte) {
            m.words[Bombers::Events] = 0xa500beef | (byte << 16);
            auto expected = m.words;
            expected[0x77646c] &= ~0x00200000u;
            Queue(ResetBomberMembership);
            Tick(m, true);
            assert(result == 1 && m.words == expected);
        }
        // Earning the Notebook after a reset must stick on the next tick.
        m.words[Bombers::Events] |= Bombers::Received;
        const auto earned = m.words;
        Tick(m, true);
        assert(m.words == earned && pending == 0);
        for (auto state : {Bombers::Status::Waiting, Bombers::Status::Off,
                           Bombers::Status::Unsupported}) {
            Bombers::status = state;
            Queue(ResetBomberMembership);
            Tick(m, true);
            assert(result == -1 && m.words == earned);
        }
        Bombers::status = Bombers::Status::On;
        for (auto at : {Bombers::Events, Bombers::Sites[0].pc}) {
            auto invalid = m;
            invalid.words.erase(at);
            const auto before = invalid.words;
            Queue(ResetBomberMembership);
            Queue(Hearts20);
            Tick(invalid, true);
            assert(result == -1 && invalid.words == before);
        }
        Bombers::status = Bombers::Status::Waiting;
    }
    const auto temple=[](U32 scene,U32 index) {
        auto m=Fixture();for(auto [at,word]:DungeonGuards)m.words[at]=word;
        m.words[0x9100148]=scene;m.words[0x788928]=(index<<16)|0x5678;
        m.words[0x7753d4]=0xffffffff;
        return m;
    };
    for(auto [scene,index]:std::array<std::pair<U32,U32>,9>{{
        {0x1b,0},{0x1f,0},{0x21,1},{0x44,1},{0x49,2},{0x5f,2},
        {0x16,3},{0x18,3},{0x36,3}}})for(Action action:{RemoveDungeonMap,RemoveDungeonCompass}) {
        m=temple(scene,index);Reset();Tick(m,true);assert(ready&&dungeon_ready);
        auto expected=m.words;const U32 mask=action==RemoveDungeonMap?4u:2u;
        expected[0x7753d4]&=~(mask<<(index*8));
        Queue(action);Tick(m,true);assert(result==1&&m.words==expected);
        // Other temple bytes, keys, fairy counts and all unrelated state stay exact.
        Queue(action);Tick(m,true);assert(m.words==expected); // idempotent
        Set(m,0x7753d4+index,255,1);const auto restored=m.words;
        Tick(m,true);assert(m.words==restored); // one-shot, not continuous
        Queue(RemoveDungeonMap);Queue(RemoveDungeonCompass);Tick(m,true);
        assert(Get(m,0x7753d4+index,1)==249); // boss key and other bits preserved
    }
    for(unsigned bad=0;bad<6;++bad) {
        m=temple(0x49,2);Reset();
        if(bad==0)m.words[0x9100148]=0x37; // cached index outside the temple
        if(bad==1)m.words[0x788928]=4u<<16;
        if(bad==2)m.words[0x788928]=0xffff0000;
        if(bad==3)m.words.erase(0x7753d4);
        if(bad==4)m.words[0x234b04]^=4;
        if(bad==5)m.words.erase(0x788928);
        Queue(RemoveDungeonMap);Queue(RemoveDungeonCompass);
        const auto before=m.words;Tick(m,true);
        assert(ready&&!dungeon_ready&&result==-2&&m.words==before);
    }
    const auto movement=[] {
        auto m=Fixture();m.words[0x72a008]=0x201;m.words[0x9100aac]=0;
        m.words[0x91020dc]=0x9200000;m.words[0x9200000]=0x00020000;
        m.words[0x9211db0]=0;m.words[0x9200068]=std::bit_cast<U32>(-3.f);
        m.words[0x9200064]=std::bit_cast<U32>(5.f);m.words[0x9200074]=std::bit_cast<U32>(-1.f);
        return m;
    };
    m=movement();Reset();auto native=m.words;MoonJump(m);assert(native==m.words);
    moon_jump=true;MoonJump(m);assert(m.words[0x9200068]==std::bit_cast<U32>(12.f));
    native[0x9200068]=std::bit_cast<U32>(12.f);assert(native==m.words);
    for(unsigned bad=0;bad<10;++bad) {
        m=movement();moon_jump=true;
        if(bad==0)m.words[0x72a008]=0x200;
        if(bad==1)m.words[0x72a008]=1;
        if(bad==2)m.words[0x9100aac]=1;
        if(bad==3)m.words[0x9211db0]=0x80;
        if(bad==4)m.words[0x9211db0]=0x20000000;
        if(bad==5)m.words[0x9200000]=0x00050001;
        if(bad==6)m.words[0x91020dc]=0xfffffffc;
        if(bad==7)m.words[Guards[0].first]^=1;
        if(bad==8)m.words[0x9200068]=0x7fc00000;
        if(bad==9)Set(m,0x775314,0,2);
        const auto before=m.words;MoonJump(m);assert(before==m.words);
    }
    Reset();assert(!ready&&!dungeon_ready&&pending==0&&continuous==0&&result==0&&!moon_jump);
    if(argc>1){std::ifstream f(argv[1],std::ios::binary);assert(f);
        const auto check=[&](const auto& guards){for(auto [a,w]:guards){U32 v=0;f.seekg(a-0x100000);f.read(reinterpret_cast<char*>(&v),4);assert(f&&v==w);}};
        // Cross-check all 24 grants against the game's own lookup table.
        for(U32 id=0x32;id<=0x49;++id) {
            f.seekg(0x626cdc+id-0x100000);
            const auto slot=f.get();
            assert(slot>=24&&slot<48&&MM3D::MaskInventory::BySlot[slot-24]==id);
        }
        check(Guards);check(LullabyGuards);check(SoaringGuards);check(DungeonGuards);check(FairyGuards);check(BomberCatch::Guards);check(SpiderToken::Guards);
        check(SwampGuards);check(RewardTests::Guards);}
    std::cout<<"Simple cheats: title/code/play guards, atomic preflight, one-shot effects, ownership, capacities, adjacent fields and session reset passed.\n";
}
