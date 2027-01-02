// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <iomanip>
#include <ostream>
#include <string>
#include "mm3d/beaver_race.h"

namespace MM3D::BeaverRace::Timing {

// Developer preview only. Both paths read the beaver's flags immediately
// after stopping the clock. At the finish, r0 still holds the result bit.
constexpr U32 FinishSVC = 0xfff95c, TimeoutSVC = 0xfff95d;
constexpr U32 LoadFlags = 0xe1d50eb8; // LDRH r0, [r5, #232]
constexpr U32 FinishPC[]{0x2a7730, 0x2a75e4};
constexpr U32 TimeoutOffset = 0x9c;

constexpr U32 Instruction(U32 pc, U32 word) {
    if (word == LoadFlags) {
        for (auto finish : FinishPC) {
            if (pc == finish)
                return 0xef000000 | FinishSVC;
            if (pc == finish + TimeoutOffset)
                return 0xef000000 | TimeoutSVC;
        }
    }
    return word;
}

template <class Memory>
bool Matches(Memory& m, U32 pc) {
    for (unsigned i = 0; i < 2; ++i) {
        const U32 finish = FinishPC[i], first = Layouts[i].first_start;
        if (pc != finish && pc != finish + TimeoutOffset)
            continue;
        return CodeMatches(m, first) &&
               m.Read(finish + 0x244) == State - 0x544 && m.Read(finish + 0x25c) == Remaining &&
               m.Read(finish - 0xc) == 0xe3800001 && m.Read(finish + 0x70) == 0xe20000fe &&
               m.Read(finish - 8) == 0xe5c60268 && m.Read(finish - 4) == 0xe5c9a544 &&
               m.Read(finish) == LoadFlags && m.Read(finish + 4) == 0xe3c00010 &&
               m.Read(finish + TimeoutOffset - 4) == 0xe5c9a544 &&
               m.Read(finish + TimeoutOffset) == LoadFlags &&
               m.Read(finish + TimeoutOffset + 8) == 0xe3800901;
    }
    return false;
}

struct Run {
    U32 target{}, start{}, bonus{}, rings{}, elapsed{}, tightest{};
    std::string checkpoint;

    void Begin(std::ostream& out, U32 count, U32 standard, bool harder) {
        *this = {};
        if (count != 20 && count != 25)
            return;
        target = count;
        start = (harder ? StartSeconds(count, standard != 120) : standard) * 100;
        bonus = harder ? BonusSeconds * 100 : 0;
        out << "\n" << (count == 20 ? "Younger" : "Older") << " brother | " << count
            << " rings | " << (standard == 120 ? "initial" : standard == 110 ? "rematch" : "repeat")
            << " | " << (harder ? "harder" : "standard") << " | " << start / 100
            << "s start, +" << bonus / 100 << "s per ring\n"
            << "Checkpoint     Split   Elapsed   Left before   Left after  (seconds)\n" << std::flush;
    }

    // The race clock excludes pauses. Measure before adding this ring's bonus:
    // the player has to reach the ring before those seconds become available.
    void Record(std::ostream& out, U32 limit, U32 left, U32 event = RingSVC, bool won = false) {
        if (!target)
            return;
        const bool ring = event == RingSVC;
        if (limit != start + rings * bonus || left > limit || limit - left < elapsed ||
            (ring && (!left || rings >= target))) {
            out << "Timing interrupted. No estimate.\n" << std::flush;
            target = 0;
            return;
        }
        const auto label = ring ? "Ring " + std::to_string(rings + 1)
                                : std::string(event == TimeoutSVC ? "Timeout" : "Finish");
        const U32 now = limit - left;
        out << std::fixed << std::setprecision(2) << std::left << std::setw(11) << label
            << std::right << std::setw(9) << (now - elapsed) / 100.0 << std::setw(10) << now / 100.0
            << std::setw(14) << left / 100.0 << std::setw(13) << (left + (ring ? bonus : 0)) / 100.0
            << std::endl;
        elapsed = now;
        // Also model the harder rules when the player records a standard run.
        const U32 earned = rings * BonusSeconds * 100;
        if (checkpoint.empty() || now > earned + tightest) {
            tightest = now > earned ? now - earned : 0;
            checkpoint = label;
        }
        if (ring) {
            ++rings;
            return;
        }
        const bool complete = event == FinishSVC && won && rings == target;
        target = 0;
        if (!complete) {
            out << "Incomplete run. No estimate.\n" << std::flush;
            return;
        }
        // At zero remaining the race is already over. Round the minimum up
        // strictly, even when a checkpoint lands on an exact second.
        out << "Completed in " << elapsed / 100.0 << "s. Tightest point with +" << BonusSeconds
            << "s per ring: " << checkpoint << ".\nMinimum whole-second start: "
            << tightest / 100 + 1 << "s. Suggested start for a 4s margin: "
            << (tightest + 99) / 100 + 4 << "s.\n" << std::flush;
    }
};

} // namespace MM3D::BeaverRace::Timing
