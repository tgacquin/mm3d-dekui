// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include "mm3d/region.h"
namespace MM3D::NotebookPopups {
constexpr bool IsFailure(std::uint32_t message) {
    return message >= 0x4e47 && message <= 0x4e73;
}

namespace NpcClose {
using Word = std::uint32_t;
constexpr Word Start = 0x1d1a48, AfterLoad = Start + 4, Dispatch = 0x1d7870;
// The ordinary dispatch path always sets r5 to 17. This marker survives
// the game's event processor and is restored from the native stack on exit.
constexpr Word Early = 0x4e504343;
constexpr Word Advance = 0x1adbd0, Window = 0x6b3724;
// Actor-controlled dialogue uses the non-choice advance check. Capture only
// a successful press and consume it on the next close in this same update.
struct Press {
    Word play{}, box{}, line{};
    std::int64_t when{};
};
inline Press last{};
template <class M, class R>
void Observe(M& m, R& r, std::int64_t now) {
    r[0] &= 3; // displaced AND
    last = {};
    if (!r[0] || r[4] < 40)
        return;
    const Word play = r[4] - 40, box = m.Read32OrNullopt(Window).value_or(0);
    if (!box || m.Read32OrNullopt(box + 0x444) != play)
        return;
    last = {play, box, m.Read32(box + 0x3f4), now};
}

// Only jump between functions with the same saved registers and d8 frame.
// Verify the processing call, both notification hooks, and continuation tail.
template <class M>
bool Supported(M& m) {
    constexpr Word words[][2]{
        {0x1d1a1c, 0xe92d4070},    {0x1d1a20, 0xe1a04000},    {0x1d1a24, 0xe1a06001},
        {0x1d1a28, 0xed2d8b02},    {AfterLoad, 0xe3a01000},   {0x1d2850, 0xe59111f8},
        {0x1d7770, 0xe92d4070},    {0x1d777c, 0xed2d8b02},    {0x1d77d8, 0xe3a05011},
        {0x1d7840, 0xe5940444},    {0x1d7844, 0xe6ff1071},    {0x1d7848, 0xecbd8b02},
        {0x1d784c, 0xe8bd4070},    {0x1d7850, 0xeaffdd73},    {Dispatch, 0xebffeba7},
        {0x1d7874, 0xe3500000},    {0x1d7878, 0xe320f000},    {0x1d2ca0, 0x7751d8},
        {Advance, 0xe2000003},     {Advance + 4, 0xe8bd8070}, {0x1adb98, 0xe2804028},
        {0x1c5288, Window - 0x2c}, {0x1ef27c, 0xeaff89e5}};
    for (auto& p : words)
        if (m.Read32OrNullopt(p[0]) != p[1])
            return false;
    return true;
}

// MM3D checks the cycle flag first, then looks up the permanent person record
// at 1d2960. Schedule rows are not in event ID order. Leave unknown rows to MM3D.
constexpr Word Schedule = 0x72f060, People = 0x7751d8 + 0x19cc, Events = 0x7751d8 + 0x18ac;
// Match MM3D's failure flag lookup (1bb3c4) and saved status checks (1d28b4).
// Leave skipped records on the native path, which still updates the cycle flag.
template <class M>
bool CanReportFailure(M& m, Word flag) {
    constexpr Word count = 122, stride = 92;
    const Word rows = m.Read32OrNullopt(Schedule + 0xc).value_or(0);
    if (!flag || !rows || (rows & 3) || rows > 0xffffffffu - count * stride)
        return false;
    for (Word i = 0; i < count; ++i) {
        const auto row = m.Read32OrNullopt(rows + stride * i + 76);
        if (!row)
            return false;
        if ((*row & 0xffff) == flag) {
            const Word state = m.Read8(Events + 2 * i);
            return !(state & 0x40) && (state & 0x30) != 0x10;
        }
    }
    return false;
}

template <class M>
bool CanNotify(M& m, Word event, Word flag, Word message) {
    if (IsFailure(message))
        return CanReportFailure(m, flag);
    if (event > 29) // Quest updates have their own notification rules.
        return true;
    const Word rows = m.Read32OrNullopt(Schedule + 0x10).value_or(0);
    if (!rows || (rows & 3) || rows > 0xffffffffu - 28 * 76)
        return false;
    for (Word i = 0; i < 28; ++i) {
        const auto row = m.Read32OrNullopt(rows + 76 * i);
        if (!row)
            return false;
        if ((*row >> 16) == flag)
            return !(m.Read8(People + 2 * i) & 1);
    }
    return false;
}

template <class M, class R, class Table>
bool Eligible(M& m, const R& r, Press press, std::int64_t now, const Table& messages) {
    if (r[6] != 1 || (r[0] != 7 && r[0] != 8 && r[0] != 12))
        return false;
    const Word box = r[4], play = press.play, line = press.line;
    if (!play || press.box != box || !line || line >= 0xffff || now < press.when ||
        now - press.when > 2000 || m.Read32(box + 0x444) != play || m.Read32(box + 0x3f4) != line ||
        !(m.Read8(play + 0x34) & 3) || m.Read32(box + 0x42c) || m.Read8(box + 0x439) ||
        m.Read32(box + 0x3f8) != 0xffffffffu || m.Read32(box + 0x3fc) != 0xffffffffu)
        return false;
    // Only a direct native call to CloseTextbox or its wrapper. Leave forced
    // cleanup, timed text, nested chains and receipt processing to MM3D.
    const Word lr = r[14];
    // The Bomb Shop Lady tests the queue at 2b4b58 immediately after closing.
    // Let the normal close drain it so she waits for the popup before the iris wipe.
    if (lr == 0x2b4b38)
        return false;
    if (lr < 0x100004 || lr > 0x620000 || (lr & 3))
        return false;
    const Word call = m.Read32OrNullopt(lr - 4).value_or(0);
    const auto branch = [lr](Word addr) {
        return 0xeb000000u | (((addr - lr - 4) >> 2) & 0xffffff);
    };
    if (call != branch(0x1ef228) && call != branch(0x1d1a18))
        return false;
    if (m.Read8(play + 0x83ed) != 1 || !(m.Read32(0x7753d0) & 0x40000u))
        return false;
    const Word owner = m.Read16(play + 0x8402), event = m.Read16(play + 0x83ee);
    if ((owner != 0xffff && owner != line) || event >= std::size(messages) || event == 47 ||
        !messages[event] || m.Read16(0x689270 + event * 2) != messages[event])
        return false;
    const Word flag = m.Read16(0x6894d4 + event * 2);
    return (flag & 255) && !(m.Read8(0x7751d8 + 0x1250 + (flag >> 8)) & flag) &&
           CanNotify(m, event, flag, messages[event]);
}
} // namespace NpcClose

using U = std::uint32_t;
using T = std::int64_t;
constexpr U SVC = 0xfff180, cue = 0x010007c1, failureCue = 0x010007dc, owned = 0x40000;
struct Point {
    U pc, word;
};
// The game mounts its dialogue before the first notebook event. No JIT
// instructions are replaced until the complete set of messages is ready.
inline std::atomic_bool requested{}, enabled{};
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
    HookCount
};
constexpr std::array<Point, HookCount> sites{{
    {0x1d2850, 0xe59111f8}, // after MM3D's duplicate and message checks
    {0x1d7864, 0xe7d11000},
    {0x1d7e5c, 0xe7d11000}, // closing dialogue
    {0x1d7878, 0xe320f000},
    {0x1d7e70, 0xe320f000},         // just processed records
    {0x1cd094, 0xe594035c},         // native start after dispatch
    {0x1cd08c, 0xe3a00000},         // next dialogue already requested
    {0x5683c8, 0xe1a00009},         // Bomber advances the final rumor line
    {0x5d2168, 0xe59d006c},         // default player priority for a single sound request
    {NpcClose::Start, 0xe5940314},  // before an actor starts closing its textbox
    {NpcClose::Advance, 0xe2000003}, // actor advance, excluding choices
    {0x220528, 0xe003300c} // event flag check before the duplicate return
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
template <class M>
bool CodeMatches(M& m) {
    for (const auto& p : sites)
        if (m.Read32OrNullopt(p.pc) != p.word)
            return false;
    constexpr U checks[][2]{{0x1bb3ec, 0xe596500c}, {0x1bb3e4, 0xe3a0904c}, {0x1bb438, 0xe35c007a},
                            {0x1d28c4, 0xe3100040}, {0x1d28dc, 0xe2000030}, {0x1d28e0, 0xe3500010},
                            {0x1c12e4, 0x7751d8},
                            {0x5683cc, 0xebf21b95}, {0x5686e4, 0x309fec},   {0x5684ac, 0xebf19a5c},
                            {0x5d1f5c, 0xe92d4fff}, {0x5d1f60, 0xe24dd0a4}, {0x5d2174, 0xe58d0078},
                            {0x5d2290, 0xebfffb29}, {0x1d2c9c, 0x6894d4},   {0x1d78ec, 0x83ed},
                            {0x1d83a8, 0x83ed},     {0x1cee44, 0xe3a00008}, {0x18f134, NpcClose::Schedule},
                            {0x1bb394, 0xe5922010}, {0x1bb3a4, 0xe1d330b2}, {0x1bb3b4, 0xe350001c},
                            {0x1b41d0, 0xe2800b06}, {0x1b41d4, 0xe2800f73}, {0x1b41dc, 0x7751d8},
                            {0x1d2988, 0xe3100001},    {0x220508, 0xe2800020},   {0x220518, 0xe1140005},
                            {0x220524, 0xe5dcc250},    {0x220530, 0xe3530000},   {0x220534, 0x0a000003},
                            {0x220548, 0xe5d033cd},    {0x22054c, 0xe3720001},   {0x22056c, 0x11c02eb2}};
    for (const auto& p : checks)
        if (m.Read32OrNullopt(p[0]) != p[1])
            return false;
    return NpcClose::Supported(m);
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
struct Queue {
    U play{}, box{}, current{}, deferred{}, next{}, count{};
    std::array<U, 12> ids{};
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
    template <class M>
    bool OnScreen(M& m) const {
        if (!enabled || !id || !box || !play || m.Read(NpcClose::Window) != box)
            return false;
        const auto phase = m.Read(box + 0x3dc).value_or(0);
        return phase && Matches(box, m.Read(box + 0x444).value_or(0),
                                m.Read(box + 0x3f4).value_or(0), phase);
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
template <class M, class Axis>
void Movement(M& m, U& pad, Axis& x, Axis& y, T now) {
    if (!enabled)
        return;
    const auto token = motionWindow.load();
    if (!token)
        return;
    const auto seen = motionSeen.load();
    if (seen < 0 || now < seen || now - seen > 250000)
        return;
    const U box = U(token >> 32), id = U(token);
    if (!box || !id || m.Read32OrNullopt(NpcClose::Window) != box ||
        m.Read32OrNullopt(box + 0x3f4) != id)
        return;
    const auto phase = m.Read32OrNullopt(box + 0x3dc).value_or(0);
    if (!phase || phase > 16)
        return;
    x = y = 0;
    pad &= ~0xf0000000u; // also clear the precomputed Circle Pad bits on Artic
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
template <typename M>
void Input(M& m, U& pad, T now) {
    if (!enabled)
        return;
    constexpr U buttons = 0x00000c0f;
    const T until = gate.load();
    held &= pad;
    if (until) {
        const T t = started.load();
        bool wait = now < until;
        if (t && now >= t && now - t < 4000000) {
            U h = handle.load();
            U voice = (h >= 0x100000 && h < 0x40000000 && !(h & 3))
                          ? m.Read32OrNullopt(h).value_or(0)
                          : 0;
            const U sound = expectedCue.load();
            const bool playing = voice >= 0x100000 && voice < 0x3fffff00 && !(voice & 3) &&
                                 m.Read32OrNullopt(voice + 0xac) == sound;
            heard |= playing;
            // The descending failure cue ends sooner than the schedule jingle.
            const T minimum =
                sound == failureCue ? (heard ? 0 : 900000) : (heard ? 1250000 : 1460000);
            wait = playing || now - t < minimum;
        }
        if (wait && now + 2000000 >= until)
            held |= pad & buttons;
        else
            gate = 0;
    }
    pad &= ~held;
}
template <class M, class R>
void Handle(M& m, R& r, U site, T now) {
    if (site == QueueEvent) {
        r[3] &= r[12]; // displaced AND, preserving the native ownership test's flags
        // Some rewards queue quest updates without a message ID, then attach
        // the receipt to the NPC record. A duplicate NPC skips the native
        // owner store. Keep its receipt so MM3D waits for that textbox to close.
        const U ctx = r[0], event = r[1], receipt = r[2];
        if (!r[3] || !(r[4] & owned) || !event || event > 29 || !receipt || receipt > 0xff ||
            !ctx || m.Read16(ctx + 0x3e2) != 0xffff)
            return;
        const U count = m.Read8(ctx + 0x3cd);
        if (!count || count > 10) return;
        for (U i = 0; i < count; ++i) {
            const U pending = m.Read16(ctx + 0x3ce + 2 * i);
            if (pending > 29 && pending < std::size(notices) && notices[pending]) {
                m.Write16(ctx + 0x3e2, receipt);
                break;
            }
        }
        return;
    }
    if (site == ActorAdvance) {
        NpcClose::Observe(m, r, now);
        return;
    }
    if (site == ActorClose) {
        const auto press = NpcClose::last;
        NpcClose::last = {};
        if (!q.count && !q.current && NpcClose::Eligible(m, r, press, now, notices)) {
            r[0] = m.Read32(r[4] + 0x444);
            r[5] = NpcClose::Early;
            r[15] = NpcClose::Dispatch;
        } else
            r[0] = m.Read32(r[4] + 0x314); // displaced LDR
        return;
    }
    if (site == ProcessedA && r[5] == NpcClose::Early) {
        // A skipped, stale or unsupported record must still close normally.
        // Never wait for a future event.
        const U box = r[4];
        if (r[0] || q.count != 1 || q.next || q.current || q.box != box ||
            q.play != m.Read32(box + 0x444)) {
            r[0] = m.Read32(box + 0x314);
            r[15] = NpcClose::AfterLoad;
            return;
        }
        // The normal site 3 path below continues immediately with the same box.
    }
    if (site == SoundPriority) {
        // Read the original priority before MM3D applies any explicit start options.
        // Only the compact popup calls PlayEffect with return address 0x1cd094.
        // Check the saved LR at each step through StartSound, leaving the sound
        // archive and every other caller (including the full notebook) alone.
        const U sp = r[13];
        r[0] = m.Read32(sp + 0x6c);
        if (r[0] == 80 && gate.load() && expectedCue.load() == failureCue &&
            m.Read32(sp + 0xac) == failureCue && m.Read32(sp + 0xd4) == 0x5d1cec &&
            m.Read32OrNullopt(sp + 0xec) == 0x17c0e0 && m.Read32OrNullopt(sp + 0xfc) == 0x19826c &&
            m.Read32OrNullopt(sp + 0x13c) == 0x1cd094)
            r[0] = 110; // same priority as NA_SE_SY_SCHEDULE_WRITE
        return;
    }
    if (site == Rumor) {
        const U actor = r[7], play = r[9];
        r[0] = play; // displaced mov
        if (!actor || !play || r[4] != actor + 0xb00 || !m.Read8(actor + 0xb9b))
            return;
        const U record = m.Read32(actor + 0x974), box = m.Read32(0x6b3724);
        if (!record || !box || m.Read32(box + 0x444) != play)
            return;
        const U id = m.Read32(record + 12), current = m.Read16(box + 0x3f4);
        if (!IsRumor(id))
            return;
        if (q.current == id && q.play == play && q.box == box && current == id) {
            // 30a190 already recorded this rumor. Consume the actor's pending
            // presentation as 30a050 does, then let the Bomber finish normally.
            m.Write32(actor + 0x974, 0);
            Reset();
            return;
        }
        if (q.count || !current || current != m.Read16(record + 8) ||
            !(m.Read32(0x7751d8 + 0x1f8) & owned))
            return;
        // The skipped notebook animation normally calls 1c1158 at 5b17fc.
        // Flag 0x80 alone lists the rumor. The detail card also requires 0x02.
        const U event = m.Read8(record + 1);
        if (event >= 122)
            return;
        if ((m.Read16(0x7751d8 + 0x18ac + 2 * event) & 0x82) == 0x80) {
            r[1] = event;
            r[14] = 0x5683c8;
            r[15] = 0x1c1158;
            return;
        }
        // Continue the conversation in place. Its scripted end code (0x2b)
        // hands the next advance back to this same Bomber, including follow-ups.
        q = Queue{play, box};
        q.add(id);
        q.next = 1;
        q.current = id;
        BeginNotice(now);
        r[1] = id;
        r[14] = 0x56848c;
        r[15] = 0x1cee24;
        return;
    }
    if (site == Record) {
        U id = r[0], sp = r[13], caller = m.Read32(sp + 0x74);

        if (!(r[1] & owned) || id >= std::size(notices) || !notices[id] ||
            (caller != 0x1d7874 && caller != 0x1d7e6c && caller != 0x1cd040))
            return;
        const U play = r[8] - 0x8020, box = m.Read32(sp + 0x54);
        if (!box || m.Read32(box + 0x444) != play || m.Read16(r[5] + 2 * id) != notices[id] ||
            !NpcClose::CanNotify(m, id, m.Read16(0x6894d4 + 2 * id), notices[id]))
            return;
        if (q.play != play || q.box != box)
            q = Queue{play, box};
        // This one read selects MM3D's silent record path. Never write the quest field.
        if (q.add(notices[id]))
            r[1] &= ~owned;
        return;
    }
    if (site == StartMessage) {
        NpcClose::last = {};
        if (r[4] == displayed.box && r[6] != displayed.id) {
            displayed = {};
            motionWindow = 0;
        }
        if (IsRumor(q.current) && q.box == r[4] && q.current != r[6])
            Reset();
        if (q.current && r[4] == q.box && r[6] == q.current && !sent) {
            displayed = {q.box, q.play, q.current};
            ObserveWindow(now);
            sent = true;
            // MM3D's schedule write (5aef2c) or failed event (5b1640).
            r[0] = CueFor(q.current);
            r[14] = 0x1cd094;
            r[15] = 0x2006e4;
        } else
            r[0] = m.Read32(r[4] + 0x35c);
        return;
    }
    const bool direct = site == NextMessage, closing = site == CloseA || site == CloseB;
    const U box = r[4], play = m.Read32(box + 0x444);
    if (direct)
        r[0] = 0;

    if (!play || (!direct && !closing && r[0] != 0))
        return;
    const U current = m.Read16(box + 0x3f4);
    if (!q.count || q.play != play || q.box != box)
        return;
    if (closing && q.current && q.current != current) {
        Reset();
        return;
    }
    if (direct) {
        // ContinueTextbox itself calls the direct handler. Do not discard its siblings.
        if (q.current && r[6] == q.current)
            return;
        if (q.current || !r[6] || r[6] >= 65535 || r[5]) {
            Reset();
            return;
        }
        q.deferred = r[6];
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
        r[6] = message;
        return;
    }
    // Enter the same tail as a scripted next message. Both call 0x1cee24.
    if (site == CloseA || site == ProcessedA) {
        r[1] = message;
        r[15] = 0x1d7840;
    } else {
        r[0] = message;
        r[15] = 0x1d7cf4;
    }
}
} // namespace MM3D::NotebookPopups
