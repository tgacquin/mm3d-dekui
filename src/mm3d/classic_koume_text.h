// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_fairy_text.h"
#include "mm3d/classic_fan_dialogue.h"
#include "mm3d/classic_koume.h"
#include "mm3d/koume_targets.h"

namespace MM3D::ClassicKoume {

// The win dialogue never names the item. Exchange the reward clauses in
// the two completed Event Notes only, after recognizing both original rows.
inline bool SwapNotes(std::string& cruise, std::string& grave) {
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (const auto* row : {&cruise, &grave})
        for (unsigned char c : *row)
            hash = (hash ^ c) * 0x100000001b3ULL;
    using ClassicFairies::Join;
    const auto exchange = [&](unsigned a, unsigned b) {
        auto heart = Join(cruise.substr(0, a), grave, b);
        grave = Join(grave.substr(0, b), cruise, a);
        cruise = std::move(heart);
    };
    switch (hash) {
    case 0x426e88195d3894ebULL: // English, include a/an
        exchange(75, 102);
        break;
    case 0xd65d9d0c5e496d27ULL: // US French
        exchange(109, 118);
        break;
    case 0x07738765dd03ad41ULL: // European French
        exchange(109, 110);
        break;
    case 0x478eff5d7392f6c1ULL: { // Spanish, keep the bottle on line four
        auto heart = Join(cruise.substr(0, 84), grave, 100);
        auto bottle = grave.substr(0, 99) + std::string("\x7f\1\0", 3) + cruise.substr(84, 20);
        grave = Join(bottle, grave, 125);
        cruise = std::move(heart);
        break;
    }
    case 0x44cd9630033dda0dULL: { // Italian, un / un'
        auto heart = Join(cruise.substr(0, 89) + std::string("\x7f\1\0", 3), grave, 120);
        grave = Join(grave.substr(0, 117), cruise, 87);
        cruise = std::move(heart);
        break;
    }
    case 0x1b6cf1e7c0e79e85ULL: { // German, ein / eine and final verb
        auto heart = Join(cruise.substr(0, 86) + " ", grave, 108);
        heart = Join(heart.substr(0, heart.find("Herzteil") + 8), cruise, 107);
        auto bottle = grave.substr(0, 105) + "e" + std::string("\x7f\0\1\0", 4);
        bottle = Join(bottle, cruise, 88);
        grave = Join(bottle.substr(0, bottle.find('!')) + " ", grave, 128);
        cruise = std::move(heart);
        break;
    }
    case 0x9e2ca30a6cb572d1ULL: { // Japanese UTF-16, preserve ruby controls
        auto bottle = cruise.substr(184, 8);
        cruise.replace(184, 8, grave, 158, 14);
        grave.replace(158, 14, bottle);
        break;
    }
    default:
        return false;
    }
    return true;
}

// Popup GMSG item IDs differ from the Event Notes reward icons.
constexpr U32 CruiseNotice = 0x219a, GraveNotice = 0x21bb;

// The completed note spells out the score. Change only its digits after
// recognizing the reward clauses so row lengths and ruby controls stay intact.
inline void SetHardCruiseScore(std::string& note) {
    static_assert(KoumeTargets::MinimumHits == 30);
    constexpr auto japanese = "\x12\xff\x10\xff"; // UTF-16LE ２０
    if (const auto at = note.find(japanese); at != std::string::npos) {
        note[at] = '\x13'; // ３０
        return;
    }
    const auto at = note.find("20");
    if (at == std::string::npos || at != note.rfind("20"))
        return;
    // These translations say "more than", so use the score to beat.
    const bool exclusive = note.find("più di 20") != std::string::npos ||
                           note.find("более 20") != std::string::npos ||
                           note.find("ponad 20") != std::string::npos;
    note.replace(at, 2, exclusive ? "29" : "30");
}

struct Text {
    using Archive = ClassicFairies::Text;
    Archive archive, notices;
    bool hardNote = false, swappedRewards = false;

    template <class Memory>
    void Message(Memory& memory, U32 owner, U32 id, const RewardHistory& history,
                 FanText::Language fan = FanText::Off) {
        const bool notice = id == CruiseNotice || id == GraveNotice;
        if ((!notice && id != CruiseText && id != GraveText) || !ClassicFairies::Pointer(owner, 20))
            return;
        auto& current = notice ? notices : archive;
        const U32 start = memory.Read(owner + 4).value_or(0);
        const bool on = Swapped(history, memory.Read(Slot).value_or(3) & 0xffff);
        // An older win below 30 still qualifies only for the original wording.
        const bool hard = !notice && KoumeTargets::enabled.load() &&
                          (memory.Read(GuestAddress::KoumeRecordWord).value_or(0) >> 16) >=
                              KoumeTargets::MinimumHits;
        if (current.self == owner && current.base == start && !current.edits.empty()) {
            const auto& first = current.edits.front();
            if (memory.Read(first.address) == (current.swapped ? first.swapped : first.original)) {
                if (notice || (hard == hardNote && on == swappedRewards)) {
                    if (current.Select(memory, on || hard))
                        return;
                } else if (!current.Select(memory, false)) {
                    return;
                }
            }
        }
        current = {};
        if (!on && !hard)
            return;
        const auto size = memory.Read(owner + 12).value_or(0);
        if (size < 16 || !ClassicFairies::Pointer(start, size) ||
            memory.Read(owner + 8) != start + 16 || memory.Read(owner + 16) != 20 ||
            memory.Read(start) != 0x47534d47 || memory.Read(start + 4) != 1)
            return;
        const auto count = memory.Read(start + 8).value_or(0);
        if (!count || count > 20000 || 16 + 20 * count > size)
            return;
        Archive next;
        if (notice) {
            const auto cruise = Archive::ReadRow(memory, start, size, count, CruiseNotice);
            const auto grave = Archive::ReadRow(memory, start, size, count, GraveNotice);
            if (!cruise || !grave)
                return;
            // The classic popup patch clears the native 0x60 style. Preserve
            // the style and exchange only the bottle and heart item bytes.
            const U32 bottle = memory.Read(cruise->entry + 8).value_or(~0u);
            const U32 heart = memory.Read(grave->entry + 8).value_or(~0u);
            if ((bottle != 0x120060 && bottle != 0x120000) ||
                heart != (0x700000 | (bottle & 0xffff)))
                return;
            next.edits = {{cruise->entry + 8, bottle, heart}, {grave->entry + 8, heart, bottle}};
        } else if (!on) {
            auto cruise = Archive::ReadRow(memory, start, size, count, CruiseText);
            if (!cruise)
                return;
            SetHardCruiseScore(cruise->bytes);
            if (!Archive::StageRows(memory, start, {*cruise}, next.edits))
                return;
        } else if (fan) {
            // Imports can leave gaps between notes. Stage each separately and
            // apply both together, retaining the originals for other save slots.
            for (const auto key : {CruiseText, GraveText}) {
                auto row = Archive::ReadRow(memory, start, size, count, key);
                const auto note = ClassicFan::Note(key, fan);
                if (!row || note.empty())
                    return;
                row->bytes.assign(note.begin(), note.end());
                if (hard && key == CruiseText)
                    SetHardCruiseScore(row->bytes);
                if (!Archive::StageRows(memory, start, {*row}, next.edits))
                    return;
            }
        } else {
            // Pool alignment padding between these rows. StageRows rejects gaps
            // and keeps all intervening notes byte-for-byte intact.
            std::vector<Archive::Row> rows;
            for (U32 key = CruiseText; key <= GraveText; ++key) {
                auto row = Archive::ReadRow(memory, start, size, count, key);
                if (!row)
                    return;
                rows.push_back(std::move(*row));
            }
            if (!SwapNotes(rows.front().bytes, rows.back().bytes))
                return;
            if (hard)
                SetHardCruiseScore(rows.front().bytes);
            if (!Archive::StageRows(memory, start, rows, next.edits))
                return;
        }
        next.base = start;
        next.self = owner;
        if (next.Select(memory, true)) {
            current = std::move(next);
            if (!notice) {
                hardNote = hard;
                swappedRewards = on;
            }
        }
    }
};
} // namespace MM3D::ClassicKoume
