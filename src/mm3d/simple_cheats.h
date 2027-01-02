// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_bombers.h"
#include "mm3d/classic_fairies.h"
#include "mm3d/classic_koume.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/koume_targets.h"
#include "mm3d/mask_inventory.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include "mm3d/ui_layout.h"

namespace MM3D::SimpleCheats {

using U32 = std::uint32_t;

enum Action : unsigned {
    Rupees500,
    Rupees0,
    Heal,
    Hearts20,
    Magic,
    Masks,
    Items,
    Defense,
    Gilded,
    Razor,
    Songs,
    ForgetSoaring,
    ForgetLullaby,
    SoaringDestinations,
    ResetOwlStatues,
    Bags,
    SmallestQuiver,
    DungeonKeys,
    RemoveDungeonMap,
    RemoveDungeonCompass,
    WoodfallFairies,
    SnowheadFairies,
    ResetBomberMembership,
    CleanSwamp,
    Count
};

inline constexpr std::array<const char*, Count> Labels{"500 rupees",
                                                       "0 rupees",
                                                       "Refill hearts",
                                                       "20 hearts + refill",
                                                       "Refill magic",
                                                       "All masks",
                                                       "All items",
                                                       "Enhanced defense",
                                                       "Mirror Shield + Gilded Sword",
                                                       "Mirror Shield + Razor Sword",
                                                       "All boss remains and songs",
                                                       "Forget Song of Soaring",
                                                       "Forget Goron Lullaby",
                                                       "Unlock all Song of Soaring destinations",
                                                       "Reset all owl statues",
                                                       "Largest quiver and bomb bag",
                                                       "Smallest quiver",
                                                       "All dungeon small keys + boss keys",
                                                       "Remove current dungeon map",
                                                       "Remove current dungeon compass",
                                                       "15 Woodfall Stray Fairies",
                                                       "15 Snowhead Stray Fairies",
                                                       "Reset Bomber membership",
                                                       "Clean up Southern Swamp and rescue Koume"};
inline constexpr std::array<const char*, Count> Help{
    "Sets carried rupees to 500.",
    "Clears carried rupees and pending rupee changes.",
    "Refills health to your current maximum.",
    "Sets maximum health to 20 hearts and refills it.",
    "Refills the magic meter if you have already unlocked magic.",
    "Adds all 24 masks.",
    "Adds the usable items and replaces all seven bottle slots with empty bottles.",
    "Enables enhanced defense.",
    "Sets sword and shield equipment; reopen the equipment screen to refresh it.",
    "Sets sword and shield equipment; reopen the equipment screen to refresh it.",
    "Grants the four remains and song flags; preserves heart pieces and notebook progress.",
    "Forgets only the Song of Soaring. With Classic Song of Soaring enabled, check the stone "
    "left of the waterfall to relearn it. Saving before you relearn it keeps the song forgotten.",
    "Clears the intro, full lullaby and this cycle's Elder and son conversations. "
    "Use outside their rooms in winter, then speak to the crying baby as Goron Link. "
    "Saving keeps the change.",
    "Activates all ten owl statues. You still need the Song of Soaring to warp. Save to keep the change.",
    "Closes all ten owls and clears their warp destinations. Keeps the Song of Soaring. "
    "Re-enter the area to refresh visible statues. Saving keeps the reset.",
    "Upgrades quiver and bomb bag capacity; preserves wallet, stick and nut upgrades.",
    "Sets quiver capacity to 30 and trims excess arrows. Keeps your bomb bag and Shooting Gallery progress.",
    "Gives 99 small keys and the boss key for each of the four temples. Preserves maps, compasses and stray fairies.",
    "Removes only this temple's map. Reopen the map screen to refresh it.",
    "Removes only this temple's compass. Reopen the map screen to refresh it.",
    "Sets Woodfall's count to 15. Enter the fountain to claim the reward.",
    "Sets Snowhead's count to 15. Enter the fountain to claim the reward.",
    "Earn the Notebook from Jim again. Keeps your code and other quest progress. "
    "Re-enter Clock Town after using this. Saving will keep the change.",
    "For this cycle, clears the poison and puts Koume at the boat counter. "
    "Re-enter the swamp and speak to her as human Link. Saving keeps the change until time resets."};
// The kiosk script checks the rescue before it checks Woodfall. The scene
// loader also reads the latter bit to redirect the poisoned swamp (66) to 6.
inline constexpr std::array<std::pair<U32, U32>, 2> SwampFlags{{
    {ClassicKoume::Week + 12, 0x08},
    {ClassicKoume::Week + 20, 0x02},
}};

inline constexpr std::array<std::pair<U32, U32>, 8> SwampGuards{{
    {0x6737d0, 0x0c001016},
    {0x6737d4, 0x0e080008},
    {0x6737e4, 0x00100c67},
    {0x6737e8, 0x7a000214},
    {0x12a8f4, 0xe5d01264},
    {0x12a8f8, 0xe3110002},
    {0x12a900, 0xe3590042},
    {0x12a904, 0x03a09006},
}};

inline constexpr U32 QuestFlags = GuestAddress::QuestFlags;
inline constexpr U32 SoaringLearned = 0x8000u;
inline constexpr U32 SongsAndRemains = 0x0101f7cfu; // Includes the Goron Lullaby intro.
inline constexpr U32 AllOwlStatues = 0x03ffu;

// Equipment upgrades store the quiver and bomb bag in adjacent three-bit fields.
inline constexpr U32 QuiverMask = 0x07, BombBagMask = 0x38;
inline constexpr U32 SmallQuiverLevel = 1, MaxQuiverAndBombBag = 0x1b;
inline constexpr U32 BossKeyBit = 1, CompassBit = 2, DungeonMapBit = 4;

// The Elder tests the two song bits at 0x244368 and the conversation flags
// at 0x244328 and 0x266be8. Reset the son's sleeping state too (0x358a08).
inline constexpr std::array<std::pair<U32, U32>, 4> LullabyReset{{{QuestFlags, 0x01000080},
                                                                  {0x7761d8 + 0x266, 0x04},
                                                                  {0x7761d8 + 0x268, 0xf0},
                                                                  {0x7761d8 + 0x29d, 0x80}}};

inline constexpr std::array<std::pair<U32, U32>, 9> LullabyGuards{{{0x244424, 0x7761d8},
                                                                   {0x244428, QuestFlags - 0x1f8},
                                                                   {0x24442c, 0x626c3c},
                                                                   {0x626c58, 0x80},
                                                                   {0x626c9c, 0x01000000},
                                                                   {0x244328, 0xe5d00268},
                                                                   {0x266be8, 0xe5d00268},
                                                                   {0x266c38, 0xe5d0029d},
                                                                   {0x358a08, 0xe5d00266}}};

// Native owl activation at 0x348270 updates the flags and, if unset, the first owl.
inline constexpr std::array<std::pair<U32, U32>, 3> SoaringGuards{
    {{0x3482a0, 0x7752d8}, {0x348288, 0xe1c234bc}, {0x348294, 0x05c1014a}}};

// The pickup routine and fairy counter both index this byte array.
inline constexpr U32 FairyCounts = GuestAddress::FairyCounts;
inline constexpr std::array<std::pair<U32, U32>, 2> FairyGuards{
    {{0x25a824, FairyCounts}, {0x599274, FairyCounts}}};

struct Ammo {
    const char* label;
    U32 count;
    U32 slot;
    U32 item;
    U32 amount;
};

// USA Restoration uses the 0x775xxx save layout, not the supplied v1.1
// 0x776xxx layout. Inventory IDs and equipment masks match game/common_data.h.
inline constexpr std::array<Ammo, 7> Ammunition{
    {{"Infinite arrows", 0x775391, 0x775355, 1, 99},
     {"Infinite bombs", 0x775396, 0x77535a, 6, 99},
     {"Infinite Bombchus", 0x775397, 0x77535b, 7, 99},
     {"Infinite Deku nuts", 0x775399, 0x77535d, 9, 50},
     {"Infinite Deku sticks", 0x775398, 0x77535c, 8, 99},
     {"Infinite magic beans", 0x77539a, 0x77535e, 10, 99},
     {"Infinite Powder Kegs", 0x77539c, 0x775360, 12, 99}}};

inline std::atomic<U32> pending{0}, continuous{0};
constexpr U32 InfiniteMagicMask = 1u << 8;
inline std::atomic<bool> ready{false};
inline std::atomic<bool> dungeon_ready{false};
inline std::atomic<bool> moon_jump{false};
inline std::atomic<bool> one_skulltula{false};
inline std::atomic<bool> one_bomber{false};
inline std::atomic<bool> one_town_hit{false};
inline std::atomic<bool> one_koume_hit{false};
inline std::atomic<bool> reveal_grave_chest{false};
inline std::atomic<bool> always_deku_butler{false};
inline std::atomic<int> result{0}; // 0 idle, 1 applied, -1 unsupported save, -2 no current temple.

inline void Reset() {
    pending = 0;
    continuous = 0;
    ready = false;
    dungeon_ready = false;
    moon_jump = false;
    one_bomber = false;
    one_skulltula = false;
    one_town_hit = false;
    one_koume_hit = false;
    reveal_grave_chest = false;
    always_deku_butler = false;
    result = 0;
}

inline void Queue(Action a) {
    if (a < Count)
        pending.fetch_or(1u << a);
}

inline constexpr std::array<std::pair<U32, U32>, 7> Guards{{{0x4bfab4, 0xe92d4ff0},
                                                            {0x4bfabc, 0xe1a04000},
                                                            {0x4bfdbc, 0x7752d8},
                                                            {0x4bfdc0, 0x626c3c},
                                                            {0x58d920, 0x7752d8},
                                                            {0x7d0910, 0xe2804c01},
                                                            {0x7d08f8, 0xebfffa1b}}};

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (auto [a, w] : Guards)
        if (memory.Read(a) != w)
            return false;
    return true;
}

template <class Memory>
std::optional<U32> Get(Memory& memory, U32 at, unsigned bytes) {
    auto w = memory.Read(at & ~3u);
    if (!w)
        return {};
    return (*w >> ((at & 3) * 8)) & (bytes == 1 ? 255u : 65535u);
}

template <class Memory>
void Set(Memory& memory, U32 at, U32 value, unsigned bytes) {
    const U32 shift = (at & 3) * 8, mask = (bytes == 1 ? 255u : 65535u) << shift;
    if (auto word = memory.Read(at & ~3u))
        memory.Write(at & ~3u, (*word & ~mask) | ((value << shift) & mask));
}

namespace DekuButler {
constexpr U32 PC = 0x31e7d4, Word = 0xe5d90267, SVC = 0xfff981;
constexpr U32 RaceSetup = 0x31e7ec;
constexpr U32 SavePage = GuestAddress::ActiveSave + 0x1000;
constexpr U32 ActorId = 0x117, RaceParams = 1;
inline constexpr std::pair<U32, U32> Guards[]{
    {0x31e560, 0xe92d4ff0}, {0x31e764, 0xe1d401bc}, {0x31e77c, 0x0a000005},
    {PC, Word},             {0x31e7d8, 0xe3100020}, {0x31e7dc, 0x0a000047},
    {0x31e7e0, 0xe5d902ad}, {0x31e7e4, 0xe3100002}, {0x31e7e8, 0x1a000044},
    {RaceSetup, 0xe2872a02}, {0x31e8d0, SavePage},  {0x31e8e0, 0x4c4380},
    {0x31e910, 0xeafc2f70},
};

template <class Memory>
bool Matches(Memory& memory) {
    for (const auto& [address, value] : Guards)
        if (memory.Read32OrNullopt(address) != value)
            return false;
    return true;
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs) {
    regs[0] = memory.Read8(regs[9] + 0x267); // ldrb r0, [r9, #0x267]
    const U32 actor = regs[4], play = regs[7];
    if (!always_deku_butler || regs[9] != SavePage || !actor || !play)
        return;

    // The race doors have already reset. Skip the princess-returned and race-finished
    // checks for this instance only, leaving both flags and the reward logic intact.
    if (memory.Read16(play + PlayField::SceneWord) == SceneId::DekuShrine &&
        memory.Read16(actor) == ActorId && memory.Read16(actor + 0x1c) == RaceParams)
        regs[15] = RaceSetup;
}
} // namespace DekuButler

namespace RewardTests {
constexpr U32 BoatPC = 0x52daf8, BoatWord = 0xe5940214, BoatSVC = 0xfff976;
constexpr U32 ChestPC = 0x31cd44, ChestWord = 0xe1a00005, ChestSVC = 0xfff977;
constexpr U32 FinishCruise = 0x52dac0, VisibleChest = 0x31cd58;
constexpr U32 Hits = GuestAddress::KoumeTargetHits, WrongHits = GuestAddress::KoumeWrongHits;
constexpr U32 Record = GuestAddress::KoumeRecord;
inline constexpr std::array<std::pair<U32, U32>, 16> Guards{{
    {BoatPC, BoatWord},
    {BoatPC - 4, 0x1a000061},
    {0x52dd04, ClassicKoume::Save},
    {FinishCruise, 0xe5db002e},
    {0x52dad4, 0xe5cb002f},
    {0x52dadc, 0xe584020c},
    {0x52dd1c, 0x52d84c},
    {KoumeTargets::ReturnRecordPC - 4, 0xe1d119b8},
    {KoumeTargets::ReturnRecordPC, 0xe590223c},
    {KoumeTargets::ReturnBaseLiteral, KoumeTargets::RecordBase},
    {ChestPC, ChestWord},
    {ChestPC + 4, 0xebf9679d},
    {0x31cd54, 0x0a000004},
    {VisibleChest, 0xe5d403e9},
    {0x31cdb8, 0xe58402a8},
    {0x31d094, 0x587e90},
}};

template <class Memory>
bool Matches(Memory& memory) {
    for (const auto& [address, value] : Guards)
        if (memory.Read(address) != value)
            return false;
    return true;
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs, U32 svc) {
    if (svc == ChestSVC) {
        regs[0] = regs[5]; // mov r0, r5 before the room switch lookup
        // Only change this unopened chest's initial action. Leave the Big Poe
        // switch, collectible flag and normal reward/Notebook sequence alone.
        if (reveal_grave_chest && ClassicKoume::BigPoeChest(memory, regs[4], regs[5]) &&
            memory.Read32(regs[4] + 0x418) == ClassicKoume::Heart)
            regs[15] = VisibleChest;
        return;
    }

    regs[0] = memory.Read32(regs[4] + 0x214); // current boat path
    constexpr U32 save = ClassicKoume::Save;
    if (!one_koume_hit || !regs[0] || regs[11] != save ||
        (memory.Read8(save + 0x2e) & 0x60) != 0x20 || (memory.Read8(save + 0x2f) & 1) ||
        memory.Read16(WrongHits) >= 10)
        return;

    // Wait for a scored target on an active shooting cruise. The native end
    // action handles the return trip and Koume compares the score to the record.
    const U32 hits = memory.Read16(Hits);
    if (!hits)
        return;
    const U32 best = memory.Read16(Record);
    if (best >= 99)
        return;
    const U32 minimum = KoumeTargets::enabled.load() ? KoumeTargets::MinimumHits : 21u;
    memory.Write16(Hits, std::max({hits, minimum, best + 1}));
    regs[15] = FinishCruise;
}
} // namespace RewardTests

namespace SpiderToken {
// Both contact and Hookshot pickups call this increment through Item_Give
// before checking for 30. The upper half is Swamp, the lower is Oceanside.
constexpr U32 PC = 0x239758, Word = 0xe59f1030, SVC = 0xfffac5;
constexpr U32 Base = 0x7761d8, Counts = Base + 0x210;
inline constexpr std::array<std::pair<U32, U32>, 12> Guards{{
    {PC, Word},
    {PC + 4, 0xe3500027},
    {PC + 8, 0xe5912210},
    {0x239774, 0xe5810210},
    {0x239778, 0xe12fff1e},
    {0x239790, Base},
    {0x233cd8, 0xeb00169e},
    {0x1dc120, Base},
    {0x529f8c, 0xe3a0106e},
    {0x529fa4, 0xe350001e},
    {0x52a03c, 0xe3a0106e},
    {0x52a054, 0xe350001e},
}};

template <class Memory>
bool Matches(Memory& memory) {
    for (const auto& [address, value] : Guards)
        if (memory.Read(address) != value)
            return false;
    return true;
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs) {
    regs[1] = Base; // displaced literal load
    if (!one_skulltula || regs[14] != 0x233cdc || (regs[0] != 0x27 && regs[0] != 0x28))
        return;
    const U32 address = Counts + (regs[0] == 0x27 ? 2 : 0);
    if (memory.Read16(address) < 30)
        memory.Write16(address, 29); // let the game count the real last token
    else
        regs[15] = 0x239778; // another spider in this room must not give 31
}
} // namespace SpiderToken

namespace BomberCatch {
// Both hide-and-seek routes reach this load only after a valid catch.
// The game uses the old count as the index into its five catch messages.
constexpr U32 PC = 0x317a44, Word = 0xe1d707da, SVC = 0xfffac4;
constexpr U32 FlagsBase = ClassicBombers::SaveBase + 0x1000;
constexpr U32 OrderBase = ClassicBombers::SaveBase + 0x1300;
constexpr U32 Caught = OrderBase + 0x7a, Order = Caught + 1;
constexpr U32 WeekMask = FlagsBase + 0x29c, EventMask = FlagsBase + 0x25b;
inline constexpr std::array<std::pair<U32, U32>, 9> Guards{{
    {PC, Word},
    {PC + 4, 0xe0810080},
    {0x317a68, 0xe7c10002},
    {0x317a7c, 0xe5c4037a},
    {0x317c18, FlagsBase},
    {0x317c1c, OrderBase},
    {0x317c20, 0x671a84},
    {0x671a8c, 0x72c},
    {0x568db4, OrderBase},
}};

template <class Memory>
bool Matches(Memory& memory) {
    for (const auto& [address, value] : Guards)
        if (memory.Read(address) != value)
            return false;
    return true;
}

template <class Memory>
void PrepareLastCatch(Memory& memory, U32 count, U32 actorIndex) {
    if (count >= 4 || actorIndex >= 5)
        return;
    const auto week = Get(memory, WeekMask, 1), events = Get(memory, EventMask, 1);
    if (!week || !events || !Get(memory, Order + 4, 1))
        return;

    // Keep earlier catches in order. Reserve the final slot for the real
    // catch, which sets its own flags and starts the normal victory scene.
    U32 seen = 1u << actorIndex;
    for (U32 i = 0; i < count; ++i) {
        const auto id = Get(memory, Order + i, 1);
        if (!id || *id < 1 || *id > 5 || (seen & (1u << (*id - 1))))
            return;
        seen |= 1u << (*id - 1);
    }
    for (U32 i = 0; i < 5; ++i) {
        if (!(seen & (1u << i)))
            Set(memory, Order + count++, i + 1, 1);
    }
    const U32 others = 0x1fu & ~(1u << actorIndex);
    Set(memory, WeekMask, *week | others, 1);
    Set(memory, EventMask, *events | others, 1);
    Set(memory, Caught, 4, 1);
}
} // namespace BomberCatch

template <class Memory>
bool InGame(Memory& memory) {
    auto context = memory.Read(GuestAddress::UiContextPointer);
    if (!context || *context < 0x100000 || *context > 0x3ffff000 || (*context & 3))
        return false;
    auto game = memory.Read(*context + UiField::Game);
    if (!game || *game < 0x100000 || *game > 0x3ffff000 || (*game & 3))
        return false;
    auto state = memory.Read(*game + PlayField::StateWord);
    auto health = Get(memory, GuestAddress::HealthCapacity, 2);
    return state && (*state & 65535) == 0x0402 && health && *health >= 16 && *health <= 320;
}

inline constexpr std::array<std::pair<U32, U32>, 6> DungeonGuards{{
    {0x233e08, 0xe59f2cf4},
    {0x233f30, 0xe1d225b2},
    {0x234b04, 0x7888d8},
    {0x234b18, GuestAddress::DungeonItems},
    {0x626c40, 2},
    {0x626c44, 4} // native compass/map grant masks
}};

template <class Memory>
std::optional<U32> CurrentDungeon(Memory& memory) {
    if (!InGame(memory))
        return {};
    for (auto [at, word] : DungeonGuards)
        if (memory.Read(at) != word)
            return {};
    const auto context = memory.Read(GuestAddress::UiContextPointer),
               game = memory.Read(*context + UiField::Game);
    const auto scene = Get(memory, *game + PlayField::SceneWord, 2);
    if (!scene)
        return {};
    // The native dungeon index can remain cached outside a temple. Accept
    // only temple scenes (both Stone Tower orientations) and their boss rooms.
    switch (*scene) {
    case 0x1b:
    case 0x1f:
    case 0x21:
    case 0x44:
    case 0x49:
    case 0x5f:
    case 0x16:
    case 0x18:
    case 0x36:
        break;
    default:
        return {};
    }

    // Same halfword used by the native map/compass/key grant code, not the
    // currently highlighted floor or a guessed inventory index from the scene.
    constexpr U32 CurrentDungeonIndex = 0x7888d8 + 0x52;
    const auto index = Get(memory, CurrentDungeonIndex, 2);
    if (!index || *index >= 4 || !Get(memory, GuestAddress::DungeonItems + *index, 1))
        return {};
    return index;
}

template <class Memory>
void FillMagic(Memory& memory) {
    const auto unlocked = Get(memory, GuestAddress::MagicAcquired, 1);
    const auto upgrade = Get(memory, GuestAddress::WoodfallFairyReward, 1);
    if (unlocked && *unlocked && upgrade) {
        const auto level = ClassicFairies::MagicLevel(memory, *upgrade);
        Set(memory, GuestAddress::MagicFill, ClassicFairies::Capacity(level), 1);
    }
}

// Called from Restoration's guarded pad-update hook, once per game update.
// The slow general cheat timer is unsuitable for a steady ascent. Only change
// vertical velocity: releasing the chord leaves native gravity/collision intact.
template <class Memory>
void MoonJump(Memory& memory) {
    if (!moon_jump || !CodeMatches(memory) || !InGame(memory))
        return;
    const auto buttons = memory.Read(GuestAddress::HeldButtons);
    if (!buttons || (*buttons & 0x201) != 0x201)
        return; // L + A
    const auto context = memory.Read(GuestAddress::UiContextPointer),
               game = memory.Read(*context + UiField::Game);
    const auto pause = Get(memory, *game + PlayField::PauseWord, 2),
               player = memory.Read(*game + PlayField::Player);
    if (!pause || (*pause & 3) || !player || *player < 0x100000 || *player > 0x3ffe0000 ||
        (*player & 3))
        return;
    const auto id = memory.Read(*player), flags = memory.Read(*player + LinkField::Flags1),
               speed = memory.Read(*player + 0x68);
    if (!id || (*id & ActorIdAndCategory) != PlayerActor || !flags || (*flags & 0x30800081) || !speed ||
        !std::isfinite(std::bit_cast<float>(*speed)) ||
        Get(memory, GuestAddress::Health, 2).value_or(0) == 0)
        return;
    memory.Write(*player + 0x68, std::bit_cast<U32>(12.f));
}

template <class Memory>
void Apply(Memory& memory, Action action) {
    switch (action) {
    case Rupees500:
    case Rupees0:
        Set(memory, GuestAddress::Rupees, action == Rupees500 ? 500 : 0, 2);
        Set(memory, GuestAddress::PendingRupees, 0, 2);
        break;
    case Hearts20:
        Set(memory, GuestAddress::HealthCapacity, 320, 2);
        [[fallthrough]];
    case Heal:
        if (auto cap = Get(memory, GuestAddress::HealthCapacity, 2))
            Set(memory, GuestAddress::Health, *cap, 2);
        break;
    case Magic:
        FillMagic(memory);
        break;
    case Masks:
        MaskInventory::GrantAll(memory);
        break;
    case Items:
        for (U32 i : {1u, 2u, 3u, 4u, 6u, 7u, 8u, 9u, 10u, 12u, 13u, 14u, 15u, 16u})
            Set(memory, GuestAddress::InventoryItems + i, i, 1);
        for (U32 i = 0; i < 7; ++i)
            Set(memory, GuestAddress::Bottles + i, 0x12, 1);
        break;
    case Defense:
        Set(memory, GuestAddress::EnhancedDefense, 1, 1);
        break;
    case Gilded:
    case Razor:
        Set(memory, GuestAddress::Sword, action == Gilded ? 0x23 : 0x22, 1);
        break;
    case Songs:
        if (const auto flags = memory.Read(QuestFlags))
            memory.Write(QuestFlags, *flags | SongsAndRemains);
        break;
    case ForgetSoaring:
        if (const auto flags = memory.Read(QuestFlags); flags && (*flags & SoaringLearned))
            memory.Write(QuestFlags, *flags & ~SoaringLearned);
        break;
    case CleanSwamp:
        for (auto [address, mask] : SwampFlags)
            if (const auto flags = Get(memory, address, 1))
                Set(memory, address, *flags | mask, 1);
        break;
    case ForgetLullaby:
        for (auto [address, mask] : LullabyReset) {
            const auto word = address & ~3u;
            if (const auto flags = memory.Read(word))
                memory.Write(word, *flags & ~(mask << (8 * (address & 3))));
        }
        break;
    case ResetOwlStatues:
        if (const auto flags = Get(memory, GuestAddress::OwlStatueFlags, 2)) {
            Set(memory, GuestAddress::OwlStatueFlags, *flags & ~AllOwlStatues, 2);
            // Native activation records the next owl as the first only if this is unset.
            Set(memory, GuestAddress::SoaringDestination, 0xff, 1);
        }
        break;
    case SoaringDestinations:
        if (const auto flags = Get(memory, GuestAddress::OwlStatueFlags, 2)) {
            Set(memory, GuestAddress::OwlStatueFlags, *flags | AllOwlStatues, 2);
            if (Get(memory, GuestAddress::SoaringDestination, 1) == 0xffu)
                Set(memory, GuestAddress::SoaringDestination, 4, 1); // Clock Town
        }
        break;
    case Bags:
        if (auto upgrades = memory.Read(GuestAddress::EquipmentUpgrades))
            memory.Write(GuestAddress::EquipmentUpgrades,
                         (*upgrades & ~(QuiverMask | BombBagMask)) | MaxQuiverAndBombBag);
        break;
    case SmallestQuiver:
        if (auto upgrades = memory.Read(GuestAddress::EquipmentUpgrades))
            memory.Write(GuestAddress::EquipmentUpgrades,
                         (*upgrades & ~QuiverMask) | SmallQuiverLevel);
        if (Get(memory, Ammunition[0].count, 1).value_or(0) > 30)
            Set(memory, Ammunition[0].count, 30, 1);
        break;
    case DungeonKeys:
        // Native item-grant code indexes these arrays at 0x233f30/0x233f4c.
        for (U32 i = 0; i < 4; ++i) {
            Set(memory, GuestAddress::DungeonItems + i,
                Get(memory, GuestAddress::DungeonItems + i, 1).value_or(0) | BossKeyBit, 1);
            Set(memory, GuestAddress::SmallKeyCounts + i, 99, 1);
        }
        break;
    case WoodfallFairies:
    case SnowheadFairies:
        Set(memory, FairyCounts + (action == SnowheadFairies ? 1 : 0), 15, 1);
        break;
    case ResetBomberMembership:
        // Keep native Notebook ownership intact for saves loaded with Classic Bombers off.
        if (const auto events = memory.Read(ClassicBombers::Events);
            events && (*events & ClassicBombers::Received)) {
            memory.Write(ClassicBombers::Events, *events & ~ClassicBombers::Received);
        }
        break;
    case RemoveDungeonMap:
    case RemoveDungeonCompass:
        if (const auto dungeon = CurrentDungeon(memory)) {
            const U32 address = GuestAddress::DungeonItems + *dungeon,
                      mask = action == RemoveDungeonMap ? DungeonMapBit : CompassBit;
            if (const auto items = Get(memory, address, 1))
                Set(memory, address, *items & ~mask, 1);
        }
        break;
    default:
        break;
    }
}

template <class Memory>
void Tick(Memory& memory, bool supported_title) {
    const U32 requests = pending.exchange(0);
    bool supported = supported_title && CodeMatches(memory) && InGame(memory);
    // Preflight every save word used by these cheats before making any writes.
    if (supported)
        for (U32 at = 0x775300; at <= QuestFlags; at += 4)
            if (!memory.Read(at)) {
                supported = false;
                break;
            }
    if (supported && !memory.Read(GuestAddress::PendingRupees))
        supported = false;
    if (supported && (requests & (1u << CleanSwamp))) {
        for (auto [address, word] : SwampGuards)
            if (memory.Read(address) != word)
                supported = false;
        for (auto [address, mask] : SwampFlags)
            if (!memory.Read(address & ~3u))
                supported = false;
    }
    if (supported && (requests & (1u << ForgetLullaby))) {
        for (auto [address, word] : LullabyGuards)
            if (memory.Read(address) != word)
                supported = false;
        for (auto [address, mask] : LullabyReset)
            if (!memory.Read(address & ~3u))
                supported = false;
    }
    if (supported && (requests & ((1u << SoaringDestinations) | (1u << ResetOwlStatues)))) {
        for (auto [address, word] : SoaringGuards)
            if (memory.Read(address) != word)
                supported = false;
    }
    if (supported && (requests & (1u << DungeonKeys))) {
        if (memory.Read(0x234b18) != GuestAddress::DungeonItems ||
            memory.Read(0x234b1c) != GuestAddress::SmallKeyCounts)
            supported = false;
        for (U32 at = GuestAddress::DungeonItems; at <= 0x7753e0; at += 4)
            if (!memory.Read(at))
                supported = false;
    }
    if (supported && (requests & ((1u << WoodfallFairies) | (1u << SnowheadFairies)))) {
        for (auto [address, word] : FairyGuards)
            if (memory.Read(address) != word)
                supported = false;
        if (!memory.Read(FairyCounts))
            supported = false;
    }
    if (supported && (requests & (1u << ResetBomberMembership))) {
        supported = ClassicBombers::status == ClassicBombers::Status::On &&
                    ClassicBombers::CodeMatches(memory) &&
                    memory.Read(ClassicBombers::Events).has_value();
    }
    ready = supported;
    dungeon_ready = false;
    if (!supported) {
        if (requests)
            result = -1;
        return;
    }
    dungeon_ready = CurrentDungeon(memory).has_value();
    if ((requests & ((1u << RemoveDungeonMap) | (1u << RemoveDungeonCompass))) && !dungeon_ready) {
        result = -2;
        return;
    }
    for (unsigned i = 0; i < Count; ++i)
        if (requests & (1u << i))
            Apply(memory, Action(i));
    const U32 held = continuous.load();
    for (unsigned i = 0; i < Ammunition.size(); ++i)
        if (held & (1u << i)) {
            const auto& a = Ammunition[i];
            if (Get(memory, a.slot, 1) == a.item)
                Set(memory, a.count, a.amount, 1);
        }
    if (held & (1u << 7))
        Apply(memory, Heal);
    if (held & InfiniteMagicMask)
        FillMagic(memory);
    if (requests)
        result = 1;
}
} // namespace MM3D::SimpleCheats
