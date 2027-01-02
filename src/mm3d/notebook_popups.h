// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/region.h"
#include "mm3d/ui_layout.h"

namespace MM3D::NotebookPopups {

constexpr bool IsFailure(std::uint32_t message) {
    return message >= 0x4e47 && message <= 0x4e73;
}

// Ownership bit in the quest flags word.
constexpr std::uint32_t owned = 0x40000;

constexpr bool NeedsRumorDetails(std::uint16_t flags) {
    constexpr std::uint16_t RumorListed = 0x80;
    constexpr std::uint16_t RumorDetailsAvailable = 0x02;
    return (flags & RumorListed) && !(flags & RumorDetailsAvailable);
}

// Notice IDs 1 through 29 describe introductions. The schedule stores
// 28 people separately from the 122 event rows. Resolve the saved flag
// against those tables before deciding whether this is a repeat.
constexpr std::uint32_t LastIntroduction = 29;
constexpr std::uint32_t PersonCount = 28, PersonStride = 76;
constexpr std::uint32_t EventCount = 122, EventStride = 92, FailureFlagOffset = 76;

constexpr std::uint32_t NoticeMessages = 0x689270, NoticeFlags = 0x6894d4;

namespace NpcClose {
using Word = std::uint32_t;
constexpr Word Start = 0x1d1a48, AfterLoad = Start + 4, Dispatch = 0x1d7870;
// The ordinary dispatch path always sets r5 to 17. This marker survives
// the game's event processor and is restored from the native stack on exit.
constexpr Word Early = 0x4e504343;
constexpr Word Advance = 0x1adbd0, Window = GuestAddress::MessageWindowPointer;

// Actor-controlled dialogue uses the non-choice advance check. Capture only
// a successful press and consume it on the next close in this same update.
struct Press {
    Word play{}, box{}, line{};
    std::int64_t when{};
};

inline Press last{};

template <class Memory, class Registers>
void Observe(Memory& memory, Registers& regs, std::int64_t now) {
    regs[0] &= 3; // displaced AND
    last = {};
    if (!regs[0] || regs[4] < PlayField::Input)
        return;
    const Word play = regs[4] - PlayField::Input, box = memory.Read32OrNullopt(Window).value_or(0);
    if (!box || memory.Read32OrNullopt(box + MessageField::Game) != play)
        return;
    last = {play, box, memory.Read32(box + MessageField::Id), now};
}

// Only jump between functions with the same saved registers and d8 frame.
// Verify the processing call, both notification hooks, and continuation tail.
template <class Memory>
bool Supported(Memory& memory) {
    constexpr Word words[][2]{
        {0x1d1a1c, 0xe92d4070},    {0x1d1a20, 0xe1a04000},    {0x1d1a24, 0xe1a06001},
        {0x1d1a28, 0xed2d8b02},    {AfterLoad, 0xe3a01000},   {0x1d2850, 0xe59111f8},
        {0x1d7770, 0xe92d4070},    {0x1d777c, 0xed2d8b02},    {0x1d77d8, 0xe3a05011},
        {0x1d7840, 0xe5940444},    {0x1d7844, 0xe6ff1071},    {0x1d7848, 0xecbd8b02},
        {0x1d784c, 0xe8bd4070},    {0x1d7850, 0xeaffdd73},    {Dispatch, 0xebffeba7},
        {0x1d7874, 0xe3500000},    {0x1d7878, 0xe320f000},    {0x1d2ca0, GuestAddress::ActiveSave},
        {Advance, 0xe2000003},     {Advance + 4, 0xe8bd8070}, {0x1adb98, 0xe2804028},
        {0x1c5288, Window - 0x2c}, {0x1ef27c, 0xeaff89e5}};
    for (auto& p : words)
        if (memory.Read32OrNullopt(p[0]) != p[1])
            return false;
    return true;
}

// MM3D checks the cycle flag first, then looks up the permanent person record
// at 1d2960. Schedule rows are not in event ID order. Leave unknown rows to MM3D.
constexpr Word Schedule = GuestAddress::NotebookSchedule, People = GuestAddress::NotebookPeople,
               Events = GuestAddress::NotebookEvents;

// MM3D checks both representations of completion in the saved event (1d28b4).
constexpr bool EventCompleted(Word state) {
    constexpr Word CompletionFlag = 0x40;
    constexpr Word StatusMask = 0x30;
    constexpr Word CompletedStatus = 0x10;
    return (state & CompletionFlag) || (state & StatusMask) == CompletedStatus;
}

// Match the failure flag lookup at 1bb3c4. MM3D still updates the cycle flag
// when we skip a notification.
template <class Memory>
bool CanReportFailure(Memory& memory, Word flag) {
    const Word rows = memory.Read32OrNullopt(Schedule + 0xc).value_or(0);
    if (!flag || !rows || (rows & 3) || rows > 0xffffffffu - EventCount * EventStride)
        return false;
    for (Word i = 0; i < EventCount; ++i) {
        const auto row = memory.Read32OrNullopt(rows + EventStride * i + FailureFlagOffset);
        if (!row)
            return false;
        if ((*row & 0xffff) == flag) {
            const Word state = memory.Read8(Events + 2 * i);
            return !EventCompleted(state);
        }
    }
    return false;
}

template <class Memory>
bool CanNotify(Memory& memory, Word event, Word flag, Word message) {
    if (IsFailure(message))
        return CanReportFailure(memory, flag);
    constexpr Word PersonRecorded = 0x01;
    if (event > LastIntroduction) // Quest updates have their own notification rules.
        return true;
    const Word rows = memory.Read32OrNullopt(Schedule + 0x10).value_or(0);
    if (!rows || (rows & 3) || rows > 0xffffffffu - PersonCount * PersonStride)
        return false;
    for (Word i = 0; i < PersonCount; ++i) {
        const auto row = memory.Read32OrNullopt(rows + PersonStride * i);
        if (!row)
            return false;
        if ((*row >> 16) == flag)
            return !(memory.Read8(People + 2 * i) & PersonRecorded);
    }
    return false;
}

template <class Memory, class Registers, class Table>
bool Eligible(Memory& memory, const Registers& regs, Press press, std::int64_t now,
              const Table& messages) {
    constexpr Word AdvanceButtons = 3; // A or B
    if (regs[6] != 1 || (regs[0] != 7 && regs[0] != 8 && regs[0] != 12))
        return false;
    const Word box = regs[4], play = press.play, line = press.line;
    if (!play || press.box != box || !line || line >= 0xffff || now < press.when ||
        now - press.when > 2000 || memory.Read32(box + MessageField::Game) != play ||
        memory.Read32(box + MessageField::Id) != line ||
        !(memory.Read8(play + PlayField::PressedButtons) & AdvanceButtons) ||
        memory.Read32(box + 0x42c) || memory.Read8(box + 0x439) ||
        memory.Read32(box + 0x3f8) != 0xffffffffu || memory.Read32(box + 0x3fc) != 0xffffffffu)
        return false;
    // Only a direct native call to CloseTextbox or its wrapper. Leave forced
    // cleanup, timed text, nested chains and receipt processing to MM3D.
    const Word lr = regs[14];
    // The Bomb Shop Lady tests the queue at 2b4b58 immediately after closing.
    // Let the normal close drain it so she waits for the popup before the iris wipe.
    if (lr == 0x2b4b38)
        return false;
    if (lr < 0x100004 || lr > 0x620000 || (lr & 3))
        return false;
    const Word call = memory.Read32OrNullopt(lr - 4).value_or(0);
    // LR points just past the call. ARM branches measure from the
    // instruction address plus eight, so the displacement starts at LR + 4.
    constexpr Word CloseTextbox = 0x1ef228, CloseWrapper = 0x1d1a18;
    const auto branch = [lr](Word addr) { return 0xeb000000u | (((addr - lr - 4) >> 2) & 0xffffff); };
    if (call != branch(CloseTextbox) && call != branch(CloseWrapper))
        return false;
    const Word context = play + PlayField::MessageContext;
    if (memory.Read8(context + NoticeQueue::Count) != 1 ||
        !(memory.Read32(GuestAddress::QuestFlags) & owned))
        return false;
    const Word owner = memory.Read16(context + NoticeQueue::OwnerMessage),
               event = memory.Read16(context + NoticeQueue::Events);
    if ((owner != 0xffff && owner != line) || event >= std::size(messages) ||
        event == NoticeQueue::NotebookReceipt || !messages[event] ||
        memory.Read16(NoticeMessages + event * 2) != messages[event])
        return false;
    const Word flag = memory.Read16(NoticeFlags + event * 2);
    return (flag & 255) && !(memory.Read8(GuestAddress::WeekEventFlags + (flag >> 8)) & flag) &&
           CanNotify(memory, event, flag, messages[event]);
}
} // namespace NpcClose

using U = std::uint32_t;
using T = std::int64_t;
constexpr U SVC = 0xfff180, cue = 0x010007c1, failureCue = 0x010007dc;

struct Point {
    U pc, word;
};

// The game mounts its dialogue before the first notebook event. No JIT
// instructions are replaced until the complete set of messages is ready.
inline std::atomic_bool requested{}, enabled{};

namespace EventProcessor {
constexpr U Entry = 0x1d2714, CheckPending = 0x1d2c88, StartTextbox = 0x21bafc;
constexpr U SavedPlay = 0x50, SavedR4 = 0x54, SavedReturn = 0x74, Notebook = 0x08;
constexpr U LastNativeNotice = 0x40; // Signed index, negative when the native queue is empty.
constexpr U CloseReturnA = NpcClose::Dispatch + 4, CloseReturnB = 0x1d7e6c, NextReturn = 0x1cd040;

// These actors process events directly and resume gameplay with no dialogue.
struct ActorCall {
    U address, next_instruction;
};
constexpr ActorCall StandaloneCalls[]{
    {0x257980, 0xe2840e25}, // rock sirloin
    {0x2f84d4, 0xe1d40cf2}, // Goron Shrine torches
    {0x3104ac, 0xe1a00004}, // Sun's Mask failure
    {0x323e08, 0xe1a00004}, // Lottery Shop purchase
    {0x3593e8, 0xe59f1028}, // Goron Elder's son
    {0x5530c0, 0xe320f000}, // Gossip Stones
};

template <class Memory>
bool Standalone(Memory& memory, U return_address) {
    for (const auto& [call, continuation] : StandaloneCalls) {
        if (return_address != call + 4)
            continue;
        const U branch = 0xeb000000u | (((Entry - call - 8) >> 2) & 0xffffff);
        return memory.Read32OrNullopt(call) == branch &&
               memory.Read32OrNullopt(return_address) == continuation;
    }
    return false;
}

constexpr U FrogReturn = 0x5865dc, FrogClose = 0x5865e4;
constexpr U SeaSnakeReturn = 0x363be4, SeaSnakeDispatch = 0x335aa8;
constexpr U FishermanInit = 0x45a354, FishermanDispatch = 0x45a548, ActorInit = 0x138;
constexpr U ActorInitReturns[]{0x174b30, 0x175028, 0x19136c};
constexpr U Fisherman = 29, JumpingFailure = 301, SeaSnakes = 200;
constexpr U LaundryFrog = 182, SwampFrog = 184, WoodfallFrog = 186, GreatBayFrog = 188;

struct Destination {
    U box{};
    bool open_now{};
};

// Both handlers end with B instead of BL. The saved return address belongs
// to the actor update or initialization loop, not to the branch itself.
template <class Memory>
bool FishermanResult(Memory& memory, U caller, U frame, U id) {
    if (id != Fisherman && id != JumpingFailure)
        return false;
    for (U address : ActorInitReturns) {
        if (caller != address)
            continue;
        const U actor = memory.Read32(frame + SavedR4);
        return actor && memory.Read32OrNullopt(actor + ActorInit) == FishermanInit &&
               memory.Read32OrNullopt(caller - 4) == 0xe12fff32 && // BLX r2
               memory.Read32OrNullopt(FishermanDispatch) == 0xeaf5e071;
    }
    return false;
}

template <class Memory>
Destination ActorWindow(Memory& memory, U caller, U frame, U game, U id) {
    const bool frog = caller == FrogReturn &&
                      (id == LaundryFrog || id == SwampFrog || id == WoodfallFrog ||
                       id == GreatBayFrog) &&
                      memory.Read32OrNullopt(FrogReturn - 4) == 0xebf1304d &&
                      memory.Read32OrNullopt(FrogClose) == 0xebf1a30f;
    const bool reward = caller == SeaSnakeReturn && id == SeaSnakes &&
                        memory.Read32OrNullopt(SeaSnakeReturn - 4) == 0xe12fff32 &&
                        memory.Read32OrNullopt(SeaSnakeDispatch) == 0xeafa7319;
    if (!frog && !reward && !Standalone(memory, caller) &&
        !FishermanResult(memory, caller, frame, id))
        return {};
    if (!game || memory.Read32(frame + SavedPlay) != game)
        return {};
    // Match MM3D's pending-notice check at 1bb380 before selecting silent recording.
    const U notebook = memory.Read32(frame + Notebook);
    if (!notebook || !(memory.Read16(notebook + LastNativeNotice) & 0x8000))
        return {};
    const U box = memory.Read32(NpcClose::Window);
    if (!box)
        return {};
    const U phase = memory.Read32OrNullopt(box + MessageField::Phase).value_or(~0u);
    // The frog closes its own dialogue immediately. The sea snake handler
    // reaches Record only after MM3D matches the item receipt. In both cases
    // let the existing close hooks show the notice after the original text.
    if ((frog || reward) && phase >= 1 && phase <= 16)
        return {box, false};
    if (!frog && phase == 0)
        return {box, true};
    return {};
}
} // namespace EventProcessor

enum Hook : U {
    Record,
    CloseA,
    CloseB,
    ProcessedA,
    ProcessedB,
    StartMessage,
    NextMessage,
    Rumor,
    SoundPriority,
    ActorClose,
    ActorAdvance,
    QueueEvent,
    FinishEvents,
    HookCount
};

constexpr std::array<Point, HookCount> sites{{
    {0x1d2850, 0xe59111f8}, // after MM3D's duplicate and message checks
    {0x1d7864, 0xe7d11000},
    {0x1d7e5c, 0xe7d11000}, // closing dialogue
    {0x1d7878, 0xe320f000},
    {0x1d7e70, 0xe320f000},          // just processed records
    {0x1cd094, 0xe594035c},          // native start after dispatch
    {0x1cd08c, 0xe3a00000},          // next dialogue already requested
    {0x5683c8, 0xe1a00009},          // Bomber advances the final rumor line
    {0x5d2168, 0xe59d006c},          // default player priority for a single sound request
    {NpcClose::Start, 0xe5940314},   // before an actor starts closing its textbox
    {NpcClose::Advance, 0xe2000003}, // actor advance, excluding choices
    {0x220528, 0xe003300c},          // event flag check before the duplicate return
    {EventProcessor::CheckPending, 0xe59d0008}, // final native notification check
}};

constexpr U notices[] = {
    // Indexed by MM3D schedule event, zero for events with no notification.
    0,      0x2134, 0x2135, 0x2136, 0x2137, 0x2138, 0x2139, 0x213a, 0x213b, 0x213c, 0x213d, 0x213e,
    0x213f, 0x2140, 0x2141, 0x2142, 0x2143, 0x2144, 0,      0x2146, 0x2148, 0x2149, 0x214a, 0x214b,
    0x214c, 0x214d, 0x214e, 0x214f, 0x2150, 0x2151, 0x2152, 0x2153, 0x2154, 0,      0x2156, 0x2157,
    0x2158, 0x2159, 0x215a, 0x215b, 0,      0x215d, 0,      0x215f, 0x2160, 0x2161, 0,      0x2163,
    0x2164, 0x2165, 0x2166, 0x2167, 0x2168, 0x2169, 0x216a, 0x216b, 0x216c, 0x216d, 0x216e, 0x216f,
    0x2170, 0x2171, 0x2172, 0x2173, 0x2174, 0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0x2175, 0,      0x2176, 0,      0x2177, 0,      0x2178, 0,      0x2179, 0,
    0x217a, 0,      0x217b, 0,      0x217c, 0,      0x217d, 0,      0x217e, 0,      0x217f, 0,
    0x2180, 0,      0x2181, 0,      0x2182, 0,      0x2183, 0,      0x2184, 0,      0x2185, 0,
    0x2186, 0,      0x2187, 0,      0x2188, 0,      0x2189, 0,      0x218a, 0,      0x218b, 0,
    0x218c, 0,      0x218d, 0,      0x218e, 0,      0x218f, 0,      0x2190, 0,      0x2191, 0,
    0x2192, 0,      0x2193, 0,      0x2194, 0,      0x2195, 0,      0x2196, 0,      0x2197, 0,
    0x2198, 0,      0x2199, 0,      0x219a, 0,      0x219b, 0,      0x219c, 0,      0x219d, 0,
    0x219e, 0,      0x219f, 0,      0x21a0, 0,      0x21a1, 0,      0x21a2, 0,      0x21a3, 0,
    0x21a4, 0,      0x21a5, 0,      0x21a6, 0,      0x21a7, 0,      0x21a8, 0,      0x21a9, 0,
    0x21aa, 0,      0x21ab, 0,      0x21ac, 0,      0x21ad, 0,      0x21ae, 0,      0x21af, 0,
    0x21b0, 0,      0x21b1, 0,      0x21b2, 0,      0x21b3, 0,      0x21b4, 0,      0x21b5, 0,
    0x21b6, 0,      0x21b7, 0,      0x21b8, 0,      0x21b9, 0,      0x21ba, 0,      0x21bb, 0,
    0x21bc, 0,      0x21bd, 0,      0x21be, 0,      0x21bf, 0,      0x21c0, 0,      0x21c1, 0,
    0x21c2, 0,      0x21c3, 0,      0x21c4, 0,      0x21c8, 0x21c5, 0,      0x21c6, 0,      0x21c7,
    0,      0x21c9, 0,      0x21ca, 0,      0x21cb, 0,      0x21cc, 0,      0x4e47, 0x4e49, 0x4e4a,
    0x4e4b, 0x4e4c, 0x4e4d, 0x4e52, 0x4e5d, 0x4e5e, 0x4e5f, 0x4e48, 0x4e4e, 0x4e4f, 0x4e50, 0x4e51,
    0x4e53, 0x4e54, 0x4e55, 0x4e56, 0x4e57, 0x4e58, 0x4e59, 0x4e5a, 0x4e5b, 0x4e5c, 0x4e60, 0x4e61,
    0x4e62, 0x4e63, 0x4e64, 0x4e65, 0x4e66, 0x4e67, 0x4e68, 0x4e69, 0x4e6a, 0x4e6b, 0x4e6c, 0x4e6d,
    0x4e6e, 0x4e6f, 0x4e70, 0x4e71, 0x4e72, 0x4e73};

// Verify the entire handoff before intercepting any one instruction.
// A partial match could suppress a record without opening its textbox.
template <class Memory>
bool CodeMatches(Memory& memory) {
    for (const auto& p : sites)
        if (memory.Read32OrNullopt(p.pc) != p.word)
            return false;
    constexpr U checks[][2]{{EventProcessor::Entry, 0xe92d4ff1},
                            {EventProcessor::Entry + 4, 0xe24dd050},
                            {EventProcessor::CheckPending + 4, 0xebffa1bb},
                            {EventProcessor::CheckPending + 8, 0xe28dd054},
                            {EventProcessor::CheckPending + 16, 0xe8bd8ff0},
                            {EventProcessor::StartTextbox, 0xe92d40f7},
                            {EventProcessor::StartTextbox + 0x60, 0xebfec520},
                            {0x1bb380, 0xe1d004f0},
                            {0x1bb3ec, 0xe596500c},
                            {0x1bb3e4, 0xe3a0904c},
                            {0x1bb438, 0xe35c007a},
                            {0x1d28c4, 0xe3100040},
                            {0x1d28dc, 0xe2000030},
                            {0x1d28e0, 0xe3500010},
                            {0x1c12e4, GuestAddress::ActiveSave},
                            {0x5683cc, 0xebf21b95},
                            {0x5686e4, 0x309fec},
                            {0x5684ac, 0xebf19a5c},
                            {0x5d1f5c, 0xe92d4fff},
                            {0x5d1f60, 0xe24dd0a4},
                            {0x5d2174, 0xe58d0078},
                            {0x5d2290, 0xebfffb29},
                            {0x1d2c9c, NoticeFlags},
                            {0x1d78ec, 0x83ed},
                            {0x1d83a8, 0x83ed},
                            {0x1cee44, 0xe3a00008},
                            {0x18f134, NpcClose::Schedule},
                            {0x1bb394, 0xe5922010},
                            {0x1bb3a4, 0xe1d330b2},
                            {0x1bb3b4, 0xe350001c},
                            {0x1b41d0, 0xe2800b06},
                            {0x1b41d4, 0xe2800f73},
                            {0x1b41dc, GuestAddress::ActiveSave},
                            {0x1d2988, 0xe3100001},
                            {0x220508, 0xe2800020},
                            {0x220518, 0xe1140005},
                            {0x220524, 0xe5dcc250},
                            {0x220530, 0xe3530000},
                            {0x220534, 0x0a000003},
                            {0x220548, 0xe5d033cd},
                            {0x22054c, 0xe3720001},
                            {0x22056c, 0x11c02eb2}};
    for (const auto& p : checks)
        if (memory.Read32OrNullopt(p[0]) != p[1])
            return false;
    return NpcClose::Supported(memory);
}

inline U Site(U pc, U word) {
    if (!enabled)
        return 0;
    if ((pc < 0x1cd08c || pc > 0x1d86b4) && pc != NpcClose::Advance && pc != 0x5683c8 &&
        pc != 0x5d2168 && pc != sites[QueueEvent].pc)
        return 0;
    for (U i = 0; i < sites.size(); ++i)
        if (sites[i].pc == pc && sites[i].word == word)
            return 0xef000000 | (SVC + i);
    return 0;
}

// One queue belongs to one gameplay context and message box. The game
// can request a follow-up while a notice is showing. Save that message in
// deferred and resume it once the queued notices have been displayed.
struct Queue {
    U play{}, box{}, current{}, deferred{}, next{}, count{};
    std::array<U, 12> ids{};
    U standalone_frame{};

    bool add(U id) {
        if (!id || count >= ids.size())
            return false;
        for (U i = 0; i < count; ++i)
            if (ids[i] == id)
                return true;
        ids[count++] = id;
        return true;
    }
};

inline Queue q;

constexpr bool IsRumor(U id) {
    return id >= 0x52d1 && id <= 0x530e;
}

// Native dismissal outlives the queue. Retain only the identity of the painted
// message so its final frames cannot re-arm audio, input or reveal timing.
struct Display {
    U box{}, play{}, id{};

    // Use the same identity as the brown plate, including the final fade
    // after the queue hands dismissal back to the game.
    template <class Memory>
    bool OnScreen(Memory& memory) const {
        if (!enabled || !id || !box || !play || memory.Read(NpcClose::Window) != box)
            return false;
        const auto phase = memory.Read(box + MessageField::Phase).value_or(0);
        return phase && Matches(box, memory.Read(box + MessageField::Game).value_or(0),
                                memory.Read(box + MessageField::Id).value_or(0), phase);
    }

    bool Matches(U window, U game, U message, U phase) const {
        if (!id || window != box || play != game || id != message)
            return false;
        return (q.current == id && q.box == box && q.play == play) || (phase >= 13 && phase <= 16);
    }
};

inline Display displayed;
inline bool sent{};
// A performance can release Link before its final notice is dismissed.
// Never change player, camera or script state. Only neutralize the circle
// pad while the exact compact window is active, even after the jingle.
inline std::atomic<std::uint64_t> motionWindow{};
inline std::atomic<T> motionSeen{-1};

inline void ObserveWindow(T now) {
    motionSeen.store(now);
    motionWindow.store((std::uint64_t(displayed.box) << 32) | displayed.id);
}

template <class Memory, class Axis>
void Movement(Memory& memory, U& pad, Axis& x, Axis& y, T now) {
    if (!enabled)
        return;
    const auto token = motionWindow.load();
    if (!token)
        return;
    const auto seen = motionSeen.load();
    if (seen < 0 || now < seen || now - seen > 250000)
        return;
    const U box = U(token >> 32), id = U(token);
    if (!box || !id || memory.Read32OrNullopt(NpcClose::Window) != box ||
        memory.Read32OrNullopt(box + MessageField::Id) != id)
        return;
    const auto phase = memory.Read32OrNullopt(box + MessageField::Phase).value_or(0);
    if (!phase || phase > 16)
        return;
    x = y = 0;
    constexpr U CirclePadDirections = 0xf0000000u; // Artic also precomputes digital directions.
    pad &= ~CirclePadDirections;
}

inline void Reset() {
    q = {};
    sent = false;
    motionWindow = 0;
    NpcClose::last = {};
}

inline std::atomic<T> gate{}, started{};

// All 45 failure rows share these message IDs across the supported regions.
constexpr U CueFor(U id) {
    return IsFailure(id) ? failureCue : cue;
}

inline std::atomic<U> handle{}, expectedCue{cue};
inline bool heard{};
inline U held{};

inline void StartSession(std::uint64_t title, bool selected) {
    enabled = false;
    requested = selected && Region::Supported(title);
    Reset();
    displayed = {};
    motionSeen = -1;
    gate = 0;
    started = 0;
    handle = 0;
    expectedCue = cue;
    heard = false;
    held = 0;
}

inline void Arm(T now, U sound = cue) {
    expectedCue = sound;
    started = 0;
    handle = 0;
    heard = false;
    gate = now + (sound == failureCue ? 1000000 : 1650000);
}

inline void Sound(U id, U h, T now) {
    if (!enabled)
        return;
    if (!gate.load() || id != expectedCue.load())
        return;
    handle = h;
    started = now;
}

inline void BeginNotice(T now) {
    sent = false;
    Arm(now, CueFor(q.current));
}

// The input gate can open earlier when the sound system has confirmed
// playback. Times in this hook are microseconds.
constexpr T MinimumNoticeTime(U cue_id, bool heard_cue) {
    if (cue_id == failureCue)
        return heard_cue ? 0 : 900'000;
    return heard_cue ? 1'250'000 : 1'460'000;
}

template <typename Memory>
void Input(Memory& memory, U& pad, T now) {
    if (!enabled)
        return;
    constexpr U advance_buttons = 0x00000c0f;
    const T gate_until = gate.load();
    held &= pad;
    if (gate_until) {
        const T started_at = started.load();
        bool wait = now < gate_until;
        if (started_at && now >= started_at && now - started_at < 4000000) {
            U sound_handle = handle.load();
            U voice = (sound_handle >= 0x100000 && sound_handle < 0x40000000 && !(sound_handle & 3))
                          ? memory.Read32OrNullopt(sound_handle).value_or(0)
                          : 0;
            const U cue_id = expectedCue.load();
            const bool playing = voice >= 0x100000 && voice < 0x3fffff00 && !(voice & 3) &&
                                 memory.Read32OrNullopt(voice + 0xac) == cue_id;
            heard |= playing;
            // The descending failure cue ends sooner than the schedule jingle.
            const T minimum_duration = MinimumNoticeTime(cue_id, heard);
            wait = playing || now - started_at < minimum_duration;
        }
        if (wait && now + 2000000 >= gate_until)
            held |= pad & advance_buttons;
        else
            gate = 0;
    }
    pad &= ~held;
}

template <class Memory, class Registers>
void Handle(Memory& memory, Registers& regs, U site, T now) {
    // Capture the reward receipt before the NPC closes the original
    // dialogue. Record runs later and decides which notifications to queue.
    if (site == QueueEvent) {
        regs[3] &= regs[12]; // displaced AND, preserving the native ownership test's flags
        // Some rewards queue quest updates without a message ID, then attach
        // the receipt to the NPC record. A duplicate NPC skips the native
        // owner store. Keep its receipt so MM3D waits for that textbox to close.
        const U context = regs[0], event = regs[1], receipt = regs[2];
        if (!regs[3] || !(regs[4] & owned) || !event || event > LastIntroduction || !receipt ||
            receipt > 0xff || !context || memory.Read16(context + NoticeQueue::OwnerMessage) != 0xffff)
            return;
        const U count = memory.Read8(context + NoticeQueue::Count);
        if (!count || count > NoticeQueue::Capacity)
            return;
        for (U i = 0; i < count; ++i) {
            const U pending = memory.Read16(context + NoticeQueue::Events + 2 * i);
            if (pending > LastIntroduction && pending < std::size(notices) && notices[pending]) {
                memory.Write16(context + NoticeQueue::OwnerMessage, receipt);
                break;
            }
        }
        return;
    }
    if (site == ActorAdvance) {
        NpcClose::Observe(memory, regs, now);
        return;
    }
    if (site == ActorClose) {
        const auto press = NpcClose::last;
        NpcClose::last = {};
        if (!q.count && !q.current && NpcClose::Eligible(memory, regs, press, now, notices)) {
            regs[0] = memory.Read32(regs[4] + MessageField::Game);
            regs[5] = NpcClose::Early;
            regs[15] = NpcClose::Dispatch;
        } else
            regs[0] = memory.Read32(regs[4] + 0x314); // displaced LDR
        return;
    }
    if (site == ProcessedA && regs[5] == NpcClose::Early) {
        // A skipped, stale or unsupported record must still close normally.
        // Never wait for a future event.
        const U message_box = regs[4];
        if (regs[0] || q.count != 1 || q.next || q.current || q.box != message_box ||
            q.play != memory.Read32(message_box + MessageField::Game)) {
            regs[0] = memory.Read32(message_box + 0x314);
            regs[15] = NpcClose::AfterLoad;
            return;
        }

        // The normal site 3 path below continues immediately with the same box.
    }
    if (site == SoundPriority) {
        // Read the original priority before MM3D applies any explicit start options.
        // Only the compact popup calls PlayEffect with return address 0x1cd094.
        // Check the saved LR at each step through StartSound, leaving the sound
        // archive and every other caller (including the full notebook) alone.
        const U stack_pointer = regs[13];
        regs[0] = memory.Read32(stack_pointer + 0x6c);
        if (regs[0] == 80 && gate.load() && expectedCue.load() == failureCue &&
            memory.Read32(stack_pointer + 0xac) == failureCue &&
            memory.Read32(stack_pointer + 0xd4) == 0x5d1cec &&
            memory.Read32OrNullopt(stack_pointer + 0xec) == 0x17c0e0 &&
            memory.Read32OrNullopt(stack_pointer + 0xfc) == 0x19826c &&
            memory.Read32OrNullopt(stack_pointer + 0x13c) == 0x1cd094)
            regs[0] = 110; // same priority as NA_SE_SY_SCHEDULE_WRITE
        return;
    }

    // Rumors reuse the current conversation instead of opening a new box.
    if (site == Rumor) {
        constexpr U PendingRumor = 0x974, RumorEvent = 1, Greeting = 8, RumorMessage = 12;
        const U actor = regs[7], game = regs[9];
        regs[0] = game; // displaced mov
        if (!actor || !game || regs[4] != actor + 0xb00 || !memory.Read8(actor + 0xb9b))
            return;
        const U record = memory.Read32(actor + PendingRumor),
                message_box = memory.Read32(GuestAddress::MessageWindowPointer);
        if (!record || !message_box || memory.Read32(message_box + MessageField::Game) != game)
            return;
        const U id = memory.Read32(record + RumorMessage),
                current_message = memory.Read16(message_box + MessageField::Id);
        if (!IsRumor(id))
            return;
        if (q.current == id && q.play == game && q.box == message_box && current_message == id) {
            // 30a190 already recorded this rumor. Consume the actor's pending
            // presentation as 30a050 does, then let the Bomber finish normally.
            memory.Write32(actor + PendingRumor, 0);
            Reset();
            return;
        }
        if (q.count || !current_message || current_message != memory.Read16(record + Greeting) ||
            !(memory.Read32(GuestAddress::QuestFlags) & owned))
            return;
        // The skipped notebook animation normally calls 1c1158 at 5b17fc.
        const U event = memory.Read8(record + RumorEvent);
        if (event >= EventCount)
            return;
        const auto flags = memory.Read16(GuestAddress::NotebookEvents + 2 * event);
        if (NeedsRumorDetails(flags)) {
            regs[1] = event;
            regs[14] = 0x5683c8;
            regs[15] = 0x1c1158;
            return;
        }

        // Continue the conversation in place. Its scripted end code (0x2b)
        // hands the next advance back to this same Bomber, including follow-ups.
        q = Queue{game, message_box};
        q.add(id);
        q.next = 1;
        q.current = id;
        BeginNotice(now);
        regs[1] = id;
        regs[14] = 0x56848c;
        regs[15] = 0x1cee24;
        return;
    }
    if (site == Record) {
        using namespace EventProcessor;
        const U id = regs[0], frame = regs[13];
        if (!(regs[1] & owned) || id >= std::size(notices) || !notices[id])
            return;
        const U game = regs[8] - PlayField::MessageContext;
        const U caller = memory.Read32(frame + SavedReturn);
        const bool dialogue = caller == CloseReturnA || caller == CloseReturnB || caller == NextReturn;
        // Only the dialogue handlers save the message window in r4. Actors
        // usually save themselves there, even when the last textbox is gone.
        if (!dialogue && q.count && q.standalone_frame != frame)
            return;
        const auto [message_box, open_now] = dialogue
                                                 ? Destination{memory.Read32(frame + SavedR4), false}
                                                 : ActorWindow(memory, caller, frame, game, id);
        if (!message_box || memory.Read32OrNullopt(message_box + MessageField::Game) != game ||
            memory.Read16(regs[5] + 2 * id) != notices[id] ||
            !NpcClose::CanNotify(memory, id, memory.Read16(NoticeFlags + 2 * id), notices[id]))
            return;
        if (q.play != game || q.box != message_box)
            q = Queue{game, message_box};
        // This one read selects MM3D's silent record path. Never write the quest field.
        if (q.add(notices[id])) {
            q.standalone_frame = open_now ? frame : 0;
            regs[1] &= ~owned;
        }
        return;
    }
    if (site == FinishEvents) {
        using namespace EventProcessor;
        regs[0] = memory.Read32(regs[13] + Notebook); // displaced LDR
        if (!q.standalone_frame || q.standalone_frame != regs[13])
            return;
        // The processor has drained its records. Open the first notice without
        // a speaker, then resume the native check with its stack still intact.
        // The ordinary close hooks will advance any remaining notices.
        q.standalone_frame = 0;
        q.current = q.ids[q.next++];
        BeginNotice(now);
        regs[0] = q.play;
        regs[1] = q.current;
        regs[2] = 0;
        regs[14] = CheckPending;
        regs[15] = StartTextbox;
        return;
    }
    if (site == StartMessage) {
        NpcClose::last = {};
        if (regs[4] == displayed.box && regs[6] != displayed.id) {
            displayed = {};
            motionWindow = 0;
        }
        if (IsRumor(q.current) && q.box == regs[4] && q.current != regs[6])
            Reset();
        if (q.current && regs[4] == q.box && regs[6] == q.current && !sent) {
            displayed = {q.box, q.play, q.current};
            ObserveWindow(now);
            sent = true;
            // MM3D's schedule write (5aef2c) or failed event (5b1640).
            regs[0] = CueFor(q.current);
            regs[14] = 0x1cd094;
            regs[15] = 0x2006e4;
        } else
            regs[0] = memory.Read32(regs[4] + 0x35c);
        return;
    }
    const bool direct = site == NextMessage, closing = site == CloseA || site == CloseB;
    const U message_box = regs[4], game = memory.Read32(message_box + MessageField::Game);
    if (direct)
        regs[0] = 0;

    if (!game || (!direct && !closing && regs[0] != 0))
        return;
    const U current_message = memory.Read16(message_box + MessageField::Id);
    if (!q.count || q.play != game || q.box != message_box)
        return;
    if (closing && q.current && q.current != current_message) {
        Reset();
        return;
    }
    if (direct) {
        // ContinueTextbox itself calls the direct handler. Do not discard its siblings.
        if (q.current && regs[6] == q.current)
            return;
        if (q.current || !regs[6] || regs[6] >= 65535 || regs[5]) {
            Reset();
            return;
        }
        q.deferred = regs[6];
    }
    U message{};
    if (q.next < q.count)
        message = q.ids[q.next++];
    else {
        message = q.deferred;
        Reset();
        if (!message)
            return;
    }
    if (q.count) {
        q.current = message;
        BeginNotice(now);
    }
    if (direct) {
        regs[6] = message;
        return;
    }

    // Enter the same tail as a scripted next message. Both call 0x1cee24.
    if (site == CloseA || site == ProcessedA) {
        regs[1] = message;
        regs[15] = 0x1d7840;
    } else {
        regs[0] = message;
        regs[15] = 0x1d7cf4;
    }
}
} // namespace MM3D::NotebookPopups
