// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace MM3D::ClassicFairies {

using U32 = std::uint32_t;

inline bool Pointer(U32 p, U32 size = 4) {
    return p >= 0x100000 && !(p & 3) && size <= 0x1000000 && p <= 0x40000000 - size;
}

// Byte boundaries in the original GMSG rows, checked against all six texts.
// The first two cuts follow the second page break. The last two separate the
// completed quest from its reward. Keep the fairy's identity and temple intact.
enum class ClauseStyle { Standard, FrenchUS, FrenchEU, German, Japanese };

struct Recipe {
    std::uint64_t hash;
    unsigned power, wisdom, swamp, mountain;
    ClauseStyle style = ClauseStyle::Standard;
};

inline constexpr Recipe Recipes[]{
    {0x5e3d26a0ea638591ULL, 154, 152, 108, 108},                        // English
    {0x9f73a0e264850e08ULL, 170, 192, 95, 90, ClauseStyle::FrenchUS},   // US French
    {0x1132fa6525ef2d02ULL, 140, 146, 100, 99},                         // US Spanish
    {0x6cef1de89defe106ULL, 176, 196, 72, 74, ClauseStyle::FrenchEU},   // European French
    {0x961986473d235d84ULL, 136, 142, 102, 103, ClauseStyle::German},   // German
    {0xa1e28c0297fc0018ULL, 156, 164, 105, 102},                        // Italian
    {0x26654b42629dd514ULL, 140, 146, 99, 95},                          // European Spanish
    {0x055504750428e8d7ULL, 246, 244, 188, 186, ClauseStyle::Japanese}, // Japanese
};

// Moving a UTF-8 clause can change the padding before its first control.
// Subsequent operands and the rest of the message retain their alignment.
inline std::string Join(std::string head, const std::string& other, unsigned cut) {
    auto control = other.find('\x7f', cut);
    if (control == std::string::npos)
        return {};
    head.append(other, cut, control - cut + 1);
    if (head.size() & 1)
        head.push_back(0);
    return head + other.substr((control + 2) & ~size_t(1));
}

inline void SwapClauses(std::string& swamp, std::string& mountain, const Recipe& recipe) {
    const auto swampCut = recipe.swamp, mountainCut = recipe.mountain;
    auto newSwamp = swamp.substr(0, swampCut), newMountain = mountain.substr(0, mountainCut);
    if (recipe.style == ClauseStyle::FrenchUS) {
        // Keep the verb with its object across the US French line break.
        newSwamp += mountain.substr(mountainCut, 102 - mountainCut);
        newSwamp += "\x7f";
        if (newSwamp.size() & 1)
            newSwamp.push_back(0);
        newSwamp.append("\1\0", 2);
        newSwamp += mountain.substr(103, 5) + " " + mountain.substr(112);
        newMountain = Join(newMountain, swamp, swampCut);
    } else if (recipe.style == ClauseStyle::FrenchEU) {
        // Both accounts already say which temple. Reuse the shorter fairy
        // title in both to keep the longer reward inside four lines.
        newSwamp += mountain.substr(mountainCut);
        newMountain =
            Join(newMountain + mountain.substr(mountainCut, 95 - mountainCut), swamp, 107);
    } else if (recipe.style == ClauseStyle::German) {
        // The conjunction moves with the final clause.
        newSwamp = Join(newSwamp, mountain, mountainCut);
        newMountain = Join(Join(mountain.substr(0, 62) + ",", newMountain, 66), swamp, swampCut);
    } else if (recipe.style == ClauseStyle::Japanese) {
        // Native UTF-16. Move the last line together with all ruby annotations.
        newSwamp += mountain.substr(mountainCut);
        newMountain += swamp.substr(swampCut);
    } else {
        newSwamp = Join(newSwamp, mountain, mountainCut);
        newMountain = Join(newMountain, swamp, swampCut);
    }
    swamp = std::move(newSwamp);
    mountain = std::move(newMountain);
}

// A reversible set of word edits to the loaded message archive. Prepare all
// changes before touching the guest, and recheck ownership before switching.
struct Text {
    struct Edit {
        U32 address, original, swapped;
    };

    struct Row {
        U32 entry, offset, size;
        std::string bytes;
    };

    U32 base = 0, self = 0;
    std::vector<Edit> edits;
    bool swapped = false;

    template <class Memory>
    bool Select(Memory& memory, bool on) {
        if (edits.empty() || memory.Read(self + 4) != base)
            return false;
        if (swapped == on)
            return true;
        for (const auto& e : edits)
            if (memory.Read(e.address) != (swapped ? e.swapped : e.original))
                return false;
        for (const auto& e : edits)
            memory.Write(e.address, on ? e.swapped : e.original);
        swapped = on;
        return true;
    }

    template <class Memory>
    static std::optional<Row> ReadRow(Memory& memory, U32 start, U32 size, U32 count, U32 id,
                                      bool allow_halfword = false) {
        U32 lo = 0, hi = count;
        while (lo < hi) {
            const U32 mid = (lo + hi) / 2, entry = start + 16 + mid * 20;
            auto key = memory.Read(entry);
            if (!key)
                return {};
            if ((*key & 65535) < id) {
                lo = mid + 1;
                continue;
            }
            if ((*key & 65535) > id) {
                hi = mid;
                continue;
            }
            const auto off = memory.Read(entry + 12).value_or(0),
                       n = memory.Read(entry + 16).value_or(0);
            if (off % (allow_halfword ? 2 : 4) || off < 16 + 20 * count || off >= size ||
                !n || n % 2 || n > 2048 || n > size - off)
                return {};
            std::string bytes;
            for (U32 j = off & ~3u; j < off + n; j += 4) {
                auto w = memory.Read(start + j);
                if (!w)
                    return {};
                for (U32 b = std::max(j, off) - j; b < 4 && j + b < off + n; ++b)
                    bytes.push_back(char(*w >> (8 * b)));
            }
            return Row{entry, off, n, std::move(bytes)};
        }
        return {};
    }

    // Reuse the original contiguous storage. The seven intervening
    // greetings are relocated byte-for-byte, with their row offsets.
    template <class Memory>
    static bool StageRows(Memory& memory, U32 start, const std::vector<Row>& rows,
                          std::vector<Edit>& changes) {
        U32 begin = rows.front().offset, cursor = begin;
        for (const auto& item : rows) {
            if (item.offset != cursor)
                return false;
            cursor += (item.size + 3) & ~3u;
        }
        const U32 limit = rows.back().offset + rows.back().size;
        cursor = begin;
        std::string output;
        for (const auto& item : rows) {
            const U32 n = U32(item.bytes.size());
            if (!n || n % 2 || cursor > limit || n > limit - cursor)
                return false;
            if (item.offset != cursor)
                changes.push_back({item.entry + 12, item.offset, cursor});
            if (item.size != n)
                changes.push_back({item.entry + 16, item.size, n});
            output += item.bytes;
            cursor += n;
        }
        for (U32 i = 0; i < output.size(); i += 4) {
            auto old = memory.Read(start + begin + i);
            if (!old)
                return false;
            U32 next = *old;
            for (U32 j = 0; j < 4 && i + j < output.size(); ++j)
                next = (next & ~(255u << (8 * j))) | (U32(std::uint8_t(output[i + j])) << (8 * j));
            if (next != *old)
                changes.push_back({start + begin + i, *old, next});
        }
        return true;
    }

    template <class Memory>
    bool Bind(Memory& memory, U32 owner) {
        if (!Pointer(owner, 20))
            return false;
        const auto start = memory.Read(owner + 4).value_or(0);
        const auto size = memory.Read(owner + 12).value_or(0);
        if (size < 16 || !Pointer(start, size) || memory.Read(owner + 8) != start + 16 ||
            memory.Read(owner + 16) != 20 || memory.Read(start) != 0x47534d47 ||
            memory.Read(start + 4) != 1)
            return false;
        const auto count = memory.Read(start + 8).value_or(0);
        if (!count || count > 20000 || 16 + 20 * count > size)
            return false;
        auto row = [&](U32 id) { return ReadRow(memory, start, size, count, id); };
        auto power = row(0x595), wisdom = row(0x5a3), swamp = row(0x5162), mountain = row(0x5163);
        auto spin = row(0xca), magic = row(0xcc);
        if (!power || !wisdom || !swamp || !mountain || !spin || !magic)
            return false;
        std::uint64_t hash = 0xcbf29ce484222325ULL;
        for (const auto* item : {&*power, &*wisdom, &*swamp, &*mountain, &*spin, &*magic})
            for (unsigned char c : item->bytes)
                hash = (hash ^ c) * 0x100000001b3ULL;
        const auto recipe = std::find_if(std::begin(Recipes), std::end(Recipes),
                                         [hash](auto r) { return r.hash == hash; });
        if (recipe == std::end(Recipes) || recipe->power >= power->size ||
            recipe->wisdom >= wisdom->size || recipe->swamp >= swamp->size ||
            recipe->mountain >= mountain->size)
            return false;

        std::vector<Edit> changes;
        // Exchange just the reward page of the two fountain speeches.
        auto powerReward = power->bytes.substr(recipe->power);
        power->bytes.replace(recipe->power, std::string::npos,
                             wisdom->bytes.substr(recipe->wisdom));
        wisdom->bytes.replace(recipe->wisdom, std::string::npos, powerReward);
        std::vector<Row> greetings{*power};
        for (U32 id = 0x59c; id <= 0x5a2; ++id) {
            auto extra = row(id);
            if (!extra)
                return false;
            greetings.push_back(*extra);
        }
        greetings.push_back(*wisdom);
        SwapClauses(swamp->bytes, mountain->bytes, *recipe);
        if (!StageRows(memory, start, greetings, changes) ||
            !StageRows(memory, start, {*swamp, *mountain}, changes))
            return false;
        // The two item notices have matching display attributes. Leave the
        // original cutscene IDs in place so message completion still fires.
        for (U32 off : {4u, 8u})
            if (!memory.Read(spin->entry + off) ||
                memory.Read(spin->entry + off) != memory.Read(magic->entry + off))
                return false;
        changes.push_back({spin->entry + 12, spin->offset, magic->offset});
        changes.push_back({spin->entry + 16, spin->size, magic->size});
        changes.push_back({magic->entry + 12, magic->offset, spin->offset});
        changes.push_back({magic->entry + 16, magic->size, spin->size});
        self = owner;
        base = start;
        edits = std::move(changes);
        swapped = false;
        return true;
    }
};
} // namespace MM3D::ClassicFairies
