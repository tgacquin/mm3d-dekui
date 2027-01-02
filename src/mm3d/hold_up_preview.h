// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <iterator>
#include "mm3d/guest_layout.h"

namespace MM3D::HoldUpPreview {
using U32 = std::uint32_t;
using Frame = std::uint64_t;

struct Item {
    const char* name;
    U32 id, entry, message_object;
};

constexpr U32 Table = 0x68f218; // Get-item IDs are one-based, eight bytes per row.
constexpr U32 ItemRowBytes = 8;
constexpr U32 StartHandoff = 0x22f240;
constexpr U32 AfterItemGive = 0x231110;
constexpr U32 ResumeCleanup = 0x21cc68;
constexpr U32 MoonsTear = 150;

inline constexpr Item Items[]{
    {"Bremen Mask", 140, 0x0010a046, 0x025a008c},
    {"Blast Mask", 141, 0x003ba047, 0x026d008d},
    {"Kamaro's Mask", 137, 0x0003a043, 0x027d0089},
    {"Deku Mask", 120, 0x005ca032, 0x01bd0078},
    {"Boss Key", 61, 0x000aa074, 0x0092003d},
    {"Odolwa's Remains", 85, 0x005d805d, 0x00000055},
    {"Heart Container", 13, 0x0013a06f, 0x0096000d},
    {"Captain's Hat", 124, 0x003ea044, 0x0102007c},
    {"Keaton Mask", 128, 0x002da03a, 0x01000080},
    {"Troupe Leader's Mask", 131, 0x000fa03d, 0x02590083},
    {"Couple's Mask", 133, 0x0004a03f, 0x02820085},
    {"Gibdo Mask", 135, 0x006ca041, 0x020b0087},
    {"Don Gero's Mask", 136, 0x0023a042, 0x02660088},
    {"Mask of Truth", 138, 0x0040a036, 0x0104008a},
    {"Fire Arrow", 37, 0x0048a002, 0x01210025},
    {"Ice Arrow", 38, 0x0049a003, 0x01210026},
    {"Light Arrow", 39, 0x004aa004, 0x01210027},
    {"Dungeon Map", 62, 0x001ca076, 0x00a0003e},
    {"Hookshot", 65, 0x0029a00f, 0x00b40041},
    {"Moon's Tear", 150, 0x005a8028, 0x01b10096},
    {"Bottle of Red Potion", 89, 0x00588011, 0x01960059},
    {"Bottled Fish", 98, 0x0036801a, 0x00c70062},
    {"Bottled Bug", 99, 0x004c801b, 0x01370063},
    {"Bottled Zora Egg", 105, 0x00598021, 0x01ae0069},
    {"Seahorse", 149, 0x006380a3, 0x01f00095},
    {"Seahorse (trade)", 110, 0x00608024, 0x01e9006e},
    {"Bottled Gold Dust", 106, 0x00608022, 0x01e9006a},
    {"Magic Mushroom", 107, 0x00708023, 0x021d006b},
    {"Chateau Romani", 111, 0x00748025, 0x0227006f},
    {"Chateau Romani (refill)", 145, 0x0074809f, 0x02270091},
};

enum Site { Offer, Message, Grant, Draw, Lower };
constexpr U32 FirstSVC = 0xfff880;
constexpr std::array<std::array<U32, 2>, 5> Sites{{
    {0x22f1a0, 0xe1d003bc},
    {0x231048, 0xe1d601fc},
    {0x231104, 0xe5d41000},
    {0x20e0dc, 0xe1a04001},
    {0x21cbc0, 0xe1d709f2},
}};

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < Sites.size(); ++i)
        if (pc == Sites[i][0] && word == Sites[i][1])
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    // Validate the complete player action, including the model loader, item
    // grant call, remains branch and normal return, before enabling any site.
    constexpr U32 guards[][2]{
        {0x22f188, 0xe92d4ff0},           {0x22f194, 0xe59f03bc}, {0x22f558, 0x7752d8},
        {0x22f55c, 0x3f2aaaab},           {0x22f560, 0},          {0x22f564, Table + ItemRowBytes},
        {0x22f240, 0xe1a01004},           {0x22f24c, 0xe1d700f2}, {0x22f260, 0xeb000a95},
        {0x22f26c, 0xebffd58f},           {0x22f2c8, 0xebfe8f8a}, {0x22f30c, 0xebffe7b2},
        {0x22f2b8, 0xe5891058},           {0x22f578, 0x235130},   {0x22f57c, 0x21d510},
        {0x21d510, 0xe92d41f0},           {0x21d51c, 0xe2806a12}, {0x21d524, 0xe1a07001},
        {0x21d554, 0xe12fff32},           {0x21d568, 0xebff07cd}, {0x21d598, 0xe5962058},
        {0x21d59c, 0xe1a01004},           {0x21d5a0, 0xe1a00007}, {0x21d5a4, 0xe8bd41f0},
        {0x21d5a8, 0xe12fff12},           {0x23513c, 0xe59f205c}, {0x23514c, 0xebfe77e9},
        {0x235198, 0xe1c014be},           {0x2351a0, 0x21cb10},   {0x21d118, 0xe1da01fc},
        {0x21d11c, 0xe59f1040},           {0x21d130, 0xe1c709b2}, {0x21d164, Table + ItemRowBytes},
        {0x21d120, 0xe0810180},           {0x21d124, 0xe15000f6}, {0x21d134, 0xe28dd04c},
        {0x1ff1d0, 0xe1da39f2},           {0x1ff154, 0xe5d40324}, {0x1ff15c, 0x1a000022},
        {0x20e464, 0xe5990314},           {0x21cb8c, 0xeb005129}, {0x21cb94, 0x0a000071},
        {0x21cba4, 0xe59f028c},           {0x23104c, 0xe3500000}, {0x23120c, 0x11e4c},
        {0x231210, Table + ItemRowBytes}, {0x231074, 0xebfe4fe7}, {0x23108c, 0xe5c41e4c},
        {0x2310f4, 0xe5d41004},           {0x231100, 0xebffaa7d}, {0x231108, 0xe1a00007},
        {0x23110c, 0xeb000ab6},           {0x231110, 0xe1d601fc}, {0x231200, 0xe1c651bc},
        {0x1ff1e8, 0xeb003bba},           {0x21cbd8, 0x0a00000b}, {0x21cc68, 0xe1d80cde},
        {0x21cd60, 0xe28dd04c},           {0x22f93c, 0x11e92},    {0x22f940, 0x91c},
        {0x21cc7c, 0xe1d709b2},           {0x21cc84, 0xe350005a}, {0x1f9db4, 0xe1d019f2},
        {0x1f9dcc, 0x1a000005},           {0x1f9dd0, 0xe59f10a4}, {0x1f9dd8, 0xe3510000},
        {0x1f9ddc, 0x15d0004c},           {0x1f9de0, 0x13500000}, {0x1f9de4, 0x0a000002},
        {0x1f9de8, 0xe1a01004},           {0x1f9dec, 0xe1a00007}, {0x1f9dd4, 0xe19110b4},
        {0x1f9df0, 0xeb00147b},           {0x1f9e78, 0x21cb10},   {0x1f9e7c, 0x91c},
    };
    for (const auto& [pc, word] : Sites)
        if (memory.Read32OrNullopt(pc) != word)
            return false;
    for (const auto& [pc, word] : guards)
        if (memory.Read32OrNullopt(pc) != word)
            return false;
    for (const auto& item : Items) {
        const U32 row = Table + ItemRowBytes * item.id;
        if (memory.Read32OrNullopt(row) != item.entry ||
            memory.Read32OrNullopt(row + 4) != item.message_object)
            return false;
    }
    return true;
}

enum class Phase { Idle, Pending, Playing, Stopping, Finished, Blocked, NoModel };
inline std::atomic<Phase> phase{Phase::Idle};
inline std::atomic<unsigned> selection{};
inline std::atomic<bool> repeat{};
inline std::atomic<Frame> requested_at{};

inline void Request(unsigned index, bool loop, Frame frame) {
    selection = index;
    repeat = loop;
    requested_at = frame;
    phase = Phase::Pending;
}

inline void Stop() {
    repeat = false;
    auto expected = Phase::Pending;
    if (!phase.compare_exchange_strong(expected, Phase::Finished)) {
        expected = Phase::Playing;
        phase.compare_exchange_strong(expected, Phase::Stopping);
    }
}

inline void Poll(Frame frame) {
    auto expected = phase.load();
    if (expected != Phase::Pending && expected != Phase::Playing && expected != Phase::Stopping)
        return;
    const Frame start = requested_at.load();
    if (frame >= start && frame - start > (expected == Phase::Pending ? 90u : 600u))
        phase.compare_exchange_strong(expected, Phase::Blocked);
}

struct Hook {
    U32 player{}, game{};
    const Item* item{};
    Frame started{};
    bool textbox{}, drawable{};

    template <class Memory>
    static bool Ready(Memory& memory, U32 link, U32 play) {
        // An idle pose alone is insufficient. A nearby actor can already
        // own the next handoff before Link begins the pickup animation.
        constexpr U32 BlockedStates1 = 0x32b20c81, BlockedStates2 = 0x400;
        return link && play && memory.Read32(play + PlayField::Player) == link &&
               memory.Read16(play + PlayField::StateWord) == GameplayState &&
               !memory.Read16(play + PlayField::ActiveCameraIndex) &&
               !(memory.Read16(play + PlayField::PauseWord) & 3) &&
               (memory.Read32(link) & ActorIdAndCategory) == PlayerActor &&
               memory.Read8(link + LinkField::FormByte) == LinkForm::Human &&
               memory.Read32(link + LinkField::Action) == LinkAction::Idle &&
               (memory.Read32(link + LinkField::GroundFlags) & 1) &&
               !(memory.Read32(link + LinkField::Flags1) & BlockedStates1) &&
               !(memory.Read32(link + LinkField::Flags2) & BlockedStates2) &&
               !memory.Read32(link + LinkField::HeldActor) &&
               !memory.Read16(link + LinkField::GetItemId) &&
               !memory.Read32(link + LinkField::GetItemActor) &&
               !memory.Read16(link + LinkField::GetItemMessage) && !memory.Read8(play + 0xc529);
    }

    template <class Memory, class Registers, class Floats>
    void Handle(Memory& memory, Registers& regs, Floats& fp, U32 site, Frame frame) {
        if (site == Offer) {
            const U32 link = regs[4], play = regs[6];
            regs[0] = memory.Read16(regs[0] + 60);
            if (item && link == player && play == game &&
                memory.Read32(link + LinkField::Action) == LinkAction::Idle) {
                // An interruption can bypass the normal pickup cleanup. Leave a
                // real actor's offer alone, even if it happens to be the same item.
                if (!memory.Read32(link + LinkField::GetItemActor) &&
                    memory.Read16(link + LinkField::GetItemId) == item->id)
                    memory.Write16(link + LinkField::GetItemId, 0);
                *this = {};
                if (phase != Phase::Pending)
                    phase = Phase::Blocked;
            }
            if (phase != Phase::Pending || frame - requested_at.load() > 90 || !regs[0] ||
                !Ready(memory, link, play))
                return;
            const unsigned index = selection.load();
            auto expected = Phase::Pending;
            if (index >= std::size(Items) || !phase.compare_exchange_strong(expected, Phase::Playing))
                return;
            *this = {link, play, &Items[index], frame};
            // A positive ID drives the game's own handoff, raise cue, textbox
            // and draw checks. Enter just past the giver and duplicate checks.
            memory.Write16(link + LinkField::GetItemId, item->id);
            // We enter mid-function. Restore the player-relative base
            // registers normally set by the skipped prologue.
            regs[5] = link + 0x11000;
            regs[7] = Table + ItemRowBytes * item->id;
            regs[9] = link + 0x12000;
            regs[10] = link + 0x11c00;
            regs[11] = link + LinkField::GetItemBlock;
            fp[16] = 0;
            fp[17] = 0x3f2aaaab;
            regs[15] = StartHandoff;
            return;
        }

        if (site == Draw) {
            regs[4] = regs[1];
            // Observe the native draw call after the asynchronous loader.
            if (item && textbox && regs[1] == player && regs[0] == game &&
                regs[3] == (item->entry >> 16))
                drawable |= memory.Read32(player + 0x314) || memory.Read32(player + 0x318) ||
                            memory.Read32(player + 0x31c);
            return;
        }

        // The message helper keeps Link in r5 and PlayState in r7.
        // The enclosing animation routine uses r4 and r6.
        const bool message = site == Message || site == Grant;
        const U32 link = message ? regs[5] : regs[4];
        const U32 play = message ? regs[7] : regs[6];
        const bool owns =
            item && player == link && game == play && memory.Read32(play + PlayField::Player) == link;
        if (site == Message) {
            constexpr U32 IdOffset = LinkField::GetItemId - LinkField::GetItemBlock;
            regs[0] = U32(std::int16_t(memory.Read16(regs[6] + IdOffset)));
            if (!owns || regs[0] != item->id || regs[6] != link + LinkField::GetItemBlock)
                return;
            // The animation may have passed its model cue during the handoff.
            // The resource is already queued. Supply the same model at the
            // final pose so the native draw path can finish loading it.
            if (!memory.Read16(link + LinkField::GetItemMessage))
                memory.Write16(link + LinkField::GetItemMessage, item->entry >> 16);
            // Leave the textbox open for as long as the player wants.
            requested_at = frame;
        } else if (site == Grant) {
            regs[1] = memory.Read8(regs[4]);
            if (owns && regs[4] == Table + ItemRowBytes * item->id &&
                regs[6] == link + LinkField::GetItemBlock &&
                memory.Read16(link + LinkField::GetItemId) == item->id) {
                // Message_StartTextbox has returned. Skip only Item_Give,
                // then resume the normal fanfare and wait for dismissal.
                textbox = true;
                regs[15] = AfterItemGive;
            }
        } else if (site == Lower) {
            constexpr U32 MessageOffset = LinkField::GetItemMessage - LinkField::ActionBlock;
            regs[0] = U32(std::int16_t(memory.Read16(regs[7] + MessageOffset)));
            if (!owns || regs[7] != link + LinkField::ActionBlock ||
                memory.Read16(link + LinkField::GetItemId) ||
                (regs[0] && regs[0] != (item->entry >> 16)))
                return;
            // The message helper has cleared the ID. Use ordinary cleanup
            // even for Odolwa, which would otherwise trigger a boss exit.
            const bool shown = textbox && drawable && regs[0] == (item->entry >> 16);
            // Clear the model before the Moon's Tear-specific scene effect at
            // 0x21cc84. Ordinary cleanup still releases all loaded meshes.
            if (item->id == MoonsTear)
                memory.Write16(link + LinkField::GetItemMessage, 0);
            regs[10] = regs[11] = 0;
            regs[15] = ResumeCleanup;
            *this = {};
            if (shown && repeat) {
                requested_at = frame;
                auto expected = Phase::Playing;
                if (phase.compare_exchange_strong(expected, Phase::Pending))
                    return;
            }
            phase = shown ? Phase::Finished : Phase::NoModel;
        }
    }
};
} // namespace MM3D::HoldUpPreview
