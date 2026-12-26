// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include "mm3d/reward_history.h"

namespace MM3D::ClassicSpiderHouse {
using U32 = std::uint32_t;
inline std::atomic_bool enabled{false}, dialogue_ready{false};
// The unused silver Rupee response also ends the conversation normally.
constexpr U32 RepeatRed = 0x1138;

constexpr U32 Select = 0x3bf1d4, Paid = 0x3424d8, Detail = 0x5ac944, Description = 0x5ac888;
constexpr U32 SelectSVC = 0xfff960, PaidSVC = 0xfff961, DetailSVC = 0xfff962, DescriptionSVC = 0xfff963;
constexpr U32 Notice = 0x1d2854, ListIcon = 0x5ab7a0, DetailIcon = 0x5ac2dc;
constexpr U32 NoticeSVC = 0xfff964, ListIconSVC = 0xfff965, DetailIconSVC = 0xfff966;
constexpr U32 Save = 0x7751d8, Claim = Save + 0x125d;
constexpr U32 Quest = Save + 0x14ee + 28 * 12, Event = Save + 0x18ac + 45 * 2;
constexpr U32 Notebook = 0x40000, WeekEvents = Save + 0x12ba;
constexpr U32 Guards[][2]{
    {Select, 0xe59f1150}, {0x3bf1d8, 0xe5d1025d}, {0x3bf234, 0xe1a00005},
    {0x3bf32c, Save + 0x1000}, {0x3424cc, 0xe3a01068}, {Paid, 0xebfb7803},
    {0x3424e0, 0xe3a01069}, {0x3424e8, 0xebfb77ff}, {0x3424ec, 0xe1a02005},
    {0x5ac840, 0xe3100044}, {0x5ac844, 0x0a00003e}, {0x5ac848, 0xe5940260},
    {Detail, 0xe1d700b0}, {Description, 0xe5952028},
    {ListIcon, 0xe5d00000}, {ListIcon + 4, 0xe310004c}, {ListIcon + 8, 0x15d80000},
    {DetailIcon, 0xe5d90000}, {DetailIcon + 4, 0xe310004c}, {DetailIcon + 8, 0x15db0000},
    {0x689340, 0x217e}, {0x6895a4, 0x6a046a02}, {0x1d2824, 0xe5cc0250},
    {Notice, 0xe0820080}, {0x1d2918, 0xebffba26}, {0x1c11b8, 0xe92d41f0},
    {0x1d2bb4, 0xe5d803cd},
};

template <class M>
bool CodeMatches(M& code) {
    for (const auto& guard : Guards)
        if (code.Read(guard[0]) != guard[1])
            return false;
    return true;
}

constexpr U32 Instruction(U32 pc, U32 word) {
    if (pc == Select && word == 0xe59f1150) return 0xef000000 | SelectSVC;
    if (pc == Paid && word == 0xebfb7803) return 0xef000000 | PaidSVC;
    if (pc == Detail && word == 0xe1d700b0) return 0xef000000 | DetailSVC;
    if (pc == Description && word == 0xe5952028) return 0xef000000 | DescriptionSVC;
    if (pc == Notice && word == 0xe0820080) return 0xef000000 | NoticeSVC;
    if (pc == ListIcon && word == 0xe5d00000) return 0xef000000 | ListIconSVC;
    if (pc == DetailIcon && word == 0xe5d90000) return 0xef000000 | DetailIconSVC;
    return word;
}

template <class M>
bool Complete(M& m) {
    return (m.Read8(Claim) & 0x40) || (m.Read16(Event) & 0x44) || (m.Read16(Quest) & 0x500);
}

template <class M, class R>
void Handle(M& m, R& r, U32 svc, RewardHistory& history) {
    if (svc == SelectSVC) {
        r[1] = Save + 0x1000; // displaced literal load
        const U32 day = m.Read32(Save + 0x14);
        if (day == 2 || day == 3) {
            // Mark today's payment only. The native Day 1 path owns the wallet bit.
            m.Write8(Claim, m.Read8(Claim) | 0x80);
            m.Write16(r[4] + 24, day == 2 ? 5 : 4);
            r[15] = 0x3bf234; // common item offer
        }
        return;
    }

    const U32 slot = m.Read16(0x7887f0);
    if (svc == PaidSVC) {
        // At this point the item has been accepted. Use the actual item even
        // if midnight has passed since the offer.
        const U32 item = m.Read16(r[5] + 24);
        if (item != 4 && item != 5) {
            if (slot < 3 && history.slot == slot)
                history.spider_house_day = 0;
            r[14] = r[15];
            r[15] = 0x2204ec; // original BL for 104, followed by 105
            return;
        }
        // MM3D also uses 0x1142 for a Day 1 Fishing Hole Pass. Only
        // redirect a repeat red Rupee here, after the reward is known.
        const U32 lastLine = item == 5 ? 0x113b : 0x1140;
        if (dialogue_ready) {
            if (item == 4 && r[4] == 0x1142)
                r[4] = RepeatRed;
        } else {
            // Imported or unrecognized dialogue: use the existing missed-wallet
            // line directly, or the owner's general thanks on a repeat.
            r[4] = (m.Read8(Claim) & 0x40) ? 0x1137 : lastLine;
        }
        r[15] = 0x3424ec; // skip the normal pair for late payouts
        if (slot >= 3 || Complete(m))
            return;

        history.SelectSlot(slot);
        history.spider_house_day = item == 5 ? 2 : 3;
        // Mirror the single-stage reveal at 1ca7c8 and known flag at 1c1158.
        // Replace a rumor with an open quest, without an earned item or stamp.
        const U32 flags = m.Read16(Quest) & ~0x80u;
        m.Write16(Quest, (flags & 3) ? (flags & ~12u) | 4 : flags | 1);
        m.Write16(Event, (m.Read16(Event) & ~0x80u) | 3);
        // Queue only 104 (spider-clearing notice), owned by the actual closing
        // line. The silent 105 is reserved for the wallet.
        if (m.Read32(Save + 0x1f8) & Notebook) {
            r[2] = lastLine;
            r[14] = r[15];
            r[15] = 0x2204ec;
        }
        return;
    }

    const auto late = [&] {
        return slot < 3 && history.slot == slot &&
               (history.spider_house_day == 2 || history.spider_house_day == 3) && !Complete(m);
    };
    if (svc == NoticeSVC) {
        if (r[0] != 104 || !late()) {
            r[0] = r[2] + 2 * r[0]; // displaced ADD
            return;
        }
        // The queue just set 0x6a02 after checking it was clear. Keep the
        // Day 1 notice available. Classic pop-ups already captured the line
        // at 1d2850 if they masked the Notebook bit in this register.
        m.Write8(WeekEvents, m.Read8(WeekEvents) & ~2u);
        r[15] = 0x1d2bb4; // next queued record
        if (r[1] & Notebook) {
            // Native UI takes an event reveal (0) instead of completion (3).
            m.Write32(r[13], 0x217e);
            r[0] = m.Read32(r[13] + 8);
            r[1] = 0;
            r[2] = 0;
            r[3] = 45;
            r[14] = r[15];
            r[15] = 0x1c11b8;
        }
        return;
    }
    if (svc == ListIconSVC || svc == DetailIconSVC) {
        // Reveal the assigned portrait in both views without saving a stamp.
        const U32 event = svc == ListIconSVC ? r[0] : r[9];
        r[0] = m.Read8(event);
        if (event == Event && late())
            r[0] |= 8;
        return;
    }
    const bool pending = late() && m.Read32(r[5] + 4) == 0x4fde && m.Read32(r[5] + 40) == 0x516e;
    if (svc == DetailSVC) {
        r[0] = m.Read16(r[7]);
        if (pending && r[7] == Event)
            r[15] = 0x5ac848; // draw title and location after the reward icon loop
    } else if (svc == DescriptionSVC) {
        r[2] = pending ? (history.spider_house_day == 2 ? 0x51b0 : 0x51b1) : m.Read32(r[5] + 40);
    }
}
} // namespace MM3D::ClassicSpiderHouse
