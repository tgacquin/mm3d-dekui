// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>
#include "common/string_util.h"
#include "mm3d/classic_bomber_locales.h"

namespace MM3D::ClassicBombers {
using Bytes = std::vector<std::uint8_t>;
using U32 = std::uint32_t;
inline constexpr U32 JimRules = 0x716, NotebookRules = 0x737;
namespace Dialogue {
// Private messages use US N64 wording. Square brackets select red text,
// \f starts a page, and {name} and {code} are filled in by MM3D.
// A source ID copies a complete MM3D message from the selected language.
struct Line {
    U32 id;
    std::string_view text;
    bool last = false;
    U32 source = 0;
};
inline constexpr Line Lines[]{
    {0x710, "{voice3}You did it!\nSo what's your name, guy?\f"
            "{pause}[{name}], huh?\f"
            "All right! That Skull Kid broke\n"
            "our rules and he's been doing\nall kinds of bad things lately.\f"
            "Starting today, he's out! I'm\nmaking [{name}] a [Bomber]!\nYou guys don't mind, right?"},
    {0x711, "Right!"},
    {0x715, "This is the [Bombers' Notebook].\nIt contains the words we live by!\nRead it over!"},
    {JimRules, {}, false, NotebookRules},
    {0x717, "{voice3}All right, then. I'll teach you\nour [secret code]. Ready?"},
    {0x718, "{voice1}The code is [{code}]!\nWrite it down!", true},
    {0x71c, {}, true, 0x2053},
    {0x71d,
     "{voice2}What do you want, guy?\n"
     "I'm busy practicing with my blowgun!\n"
     "Don't mess with me!", true},
    {0x71e, "{voice1}Hey, [{name}].\nAre you writing in your notebook?"},
    {0x72f, "Hey, guy!\nYou haven't passed my test, so\nhow do you know my [secret code]?"},
    {0x730, "Hey, guy!\nHow do you know our [secret code]?"},
    {0x731, "Nobody but Bombers know that\n[code]! So why do you know it?"},
    {0x732, "Listen, guy!"},
    {0x733, "{pause}{voice3}You're pretty good!\f"
            "You managed to figure out a [code]\nthat only we know!\nNow that's something! I like you!"},
    {0x734, "What's your name, guy?\f"
            "{pause}{name}, huh?\nAll right... That Skull Kid\n"
            "broke our rules and is doing\nall kinds of stuff...\f"
            "I'm making [{name}] a new\nmember of the [Bombers] instead!"},
    {0x735, "Tatl, you tell that Skull Kid he's\noutta here! He's been actin' like\na real jerk lately!", true},
    {0x73d, "How old are you? You're not\nfrom around here, are you?\n"
            "Why are you dressed like that?\nWhy? Huh? Why?\f"
            "Do you have any problems? Any?\nIf you do, tell it to us Bombers!\nTell us!"},
    {0x753, "{voice3}Are you the guy who just\npopped that up there? Whoa!"},
    {0x754, "Hey, just for you, guy,\nI can make you a member\nof our gang, the [Bombers]!"},
    {0x755, "But there is a test for\nbecoming a [Bombers] member.\nC'mon! Give it a try!"},
    {0x756, {}, false, 0x70c},
    {0x757, "If you can find all [five] of us by\n"
            "[tomorrow morning], I'll teach\nyou our secret code. Ready?", true},
    {0x758, "{voice0}What's the deal, guy? You dress\n"
            "like you think you're all cool,\nbut you're nothing special!", true},
    {0x759, "What? Whaddya mean?! Don't you\nwant to join the [Bombers]?"},
};

inline Bytes Encode(const Line& line, bool japanese = false) {
    Bytes out;
    auto command = [&](std::uint8_t id, std::initializer_list<std::uint16_t> args = {}) {
        out.push_back(0x7f);
        if (out.size() % 2)
            out.push_back(0);
        out.insert(out.end(), {id, 0});
        // MM3D reads a voice cue as a single 32-bit value. After a pause,
        // skipping this padding would consume the first two letters instead.
        if (id == 0x32 && out.size() % 4)
            out.insert(out.end(), {0, 0});
        for (auto value : args) {
            out.push_back(value & 0xff);
            out.push_back(value >> 8);
        }
    };
    constexpr std::uint16_t red = 1, normal = 11;
    auto text = line.text;
    while (!text.empty()) {
        const char c = text.front();
        text.remove_prefix(1);
        if (c == '\n') {
            command(1);
        } else if (c == '\f') {
            command(0x31, {0});
            command(2);
            command(0x3a, {normal});
        } else if (c == '[' || c == ']') {
            command(0x3a, {c == '[' ? red : normal});
        } else if (c == '{') {
            const auto end = text.find('}');
            if (end == text.npos)
                return {};
            const auto token = text.substr(0, end);
            text.remove_prefix(end + 1);
            if (token == "name")
                command(3);
            else if (token == "code")
                command(0x14);
            else if (token == "pause")
                command(0x29, {10});
            else if (token.size() == 6 && token.starts_with("voice") &&
                     token[5] >= '0' && token[5] <= '3') {
                // The four Bomber voice cues are consecutive in both games.
                const auto cue = static_cast<std::uint16_t>(0x8f9 + token[5] - '0');
                command(0x32, {cue, 0x100});
            } else {
                return {};
            }
        } else if (japanese) {
            // Convert literal runs only. Commands are already little-endian.
            const auto run = line.text.substr(line.text.size() - text.size() - 1);
            const auto literal = run.substr(0, run.find_first_of("\n\f[]{"));
            for (char16_t value : Common::UTF8ToUTF16(literal)) {
                out.push_back(value & 0xff);
                out.push_back(value >> 8);
            }
            text.remove_prefix(literal.size() - 1);
        } else {
            out.push_back(c);
        }
    }
    command(0x2b, {static_cast<std::uint16_t>(!line.last)});
    command(0);
    return out;
}
} // namespace Dialogue

inline U32 Read(const Bytes& data, size_t off, unsigned width = 4) {
    U32 value = 0;
    for (unsigned i = 0; i < width; ++i)
        value |= U32(data[off + i]) << (8 * i);
    return value;
}
inline void Put(Bytes& data, size_t off, U32 value, unsigned width = 4) {
    for (unsigned i = 0; i < width; ++i)
        data[off + i] = value >> (8 * i);
}
inline std::uint64_t Hash(const Bytes& data, size_t begin, size_t end) {
    std::uint64_t result = 14695981039346656037ULL;
    for (size_t i = begin; i < end; ++i)
        result = (result ^ data[i]) * 1099511628211ULL;
    return result;
}

inline constexpr U32 OriginalCount = 6152;
inline constexpr U32 Count = OriginalCount + std::size(Dialogue::Lines);
inline constexpr U32 Header = 16, Stride = 20;
struct Archive {
    U32 language;
    std::uint64_t hash;
};
inline constexpr Archive Archives[]{
    {2, 0x9fb460c31d854635ULL},   // US English
    {4, 0xeb154da05c738d87ULL},   // US French
    {8, 0x45e78029130a05a5ULL},   // US Spanish
    {16, 0xcf3db12f72d6fe2dULL},  // European English
    {32, 0x29da28211e7d1d04ULL},  // German
    {64, 0xc6d53b70fc484414ULL},  // European French
    {128, 0x4b5f75d7f7f90c84ULL}, // European Spanish
    {256, 0x684eef9a14ff8ec4ULL}, // Italian
    {1, 0x1278b008b97d2290ULL},   // Japanese
};

inline const Archive* FindArchive(U32 language) {
    for (const auto& archive : Archives)
        if (archive.language == language)
            return &archive;
    return nullptr;
}

inline Dialogue::Line Localize(Dialogue::Line line, U32 language) {
    if (line.source || Region::TextLanguage(language) == 2)
        return line;
    // Keep the native voice, formatting and regional terms for both greetings.
    if (line.id == 0x71d)
        return {line.id, {}, true, 0x719};
    if (line.id == 0x71e)
        return {line.id, {}, false, 0x736};
    line.text = Dialogue::LocalText(language, line.id);
    return line;
}

inline Bytes Payload(const Bytes& original, U32 row, Dialogue::Line line, U32 language) {
    if (!line.source)
        return line.text.empty() ? Bytes{} : Dialogue::Encode(line, language == 1);

    const auto offset = Read(original, row + 12);
    const auto begin = original.begin() + offset;
    Bytes copy(begin, begin + Read(original, row + 16));
    if (line.source == 0x719) {
        // End the blowgun greeting at its first page, before Jim notices the Notebook.
        constexpr std::uint8_t page[]{0x31, 0, 1, 0, 0x7f, 0, 2, 0};
        const auto end = std::search(copy.begin(), copy.end(), std::begin(page), std::end(page));
        if (end == copy.end())
            return {};
        copy.erase(end, copy.end());
        copy.insert(copy.end(), {0x2b, 0, 0, 0, 0x7f, 0, 0, 0});
    }
    return copy;
}

// Jim's instructions have one page per rule. Keep the native formatting,
// closing commands and allocated size (including space for a swapped button).
inline bool OmitRumorRule(std::span<std::uint8_t> text, bool japanese) {
    constexpr std::uint8_t page[]{0x7f, 0, 2, 0};
    const auto next = [&](auto start) {
        return std::search(start, text.end(), std::begin(page), std::end(page));
    };
    const auto first = next(text.begin());
    if (first == text.end())
        return false;
    const auto middle = first + sizeof(page);
    const auto second = next(middle);
    if (second == text.end())
        return false;
    const auto last = second + sizeof(page);
    if (next(last) != text.end() || last == text.end() || middle == second)
        return false;

    // Japanese uses full-width digits. Arabic places the number at the end
    // of the first line. Italian has no numbers at all.
    const auto number = [japanese](auto begin, auto end, int digit) {
        // Skip the color reset and optional alignment command.
        if (end - begin >= 6 && begin[0] == 0x7f && begin[2] == 0x3a)
            begin += 6;
        if (end - begin >= 4 && begin[0] == 0x7f && (begin[2] == 0x37 || begin[2] == 0x27))
            begin += 4;
        const auto stop = std::find(begin, end, 0x7f);
        if (japanese)
            return end - begin >= 2 && begin[0] == 0x10 + digit && begin[1] == 0xff
                       ? begin : end;
        const auto found = std::find(begin, stop, '0' + digit);
        return found == stop ? end : found;
    };
    const auto two = number(middle, second, 2);
    const auto three = number(last, text.end(), 3);
    if ((two == second) != (three == text.end()))
        return false;
    if (three != text.end())
        *three = *two;
    const auto end = std::copy(last, text.end(), middle);
    std::fill(end, text.end(), 0);
    return true;
}

// Setup appends a PAL1 directory to European non-English and Japanese archives.
// Each entry references both an index row and a table of alternative messages.
inline void RelocateVariants(Bytes& data, U32 shift, const std::vector<U32>& rows,
                             std::vector<U32>& rules) {
    const auto footer = data.size() - 16;
    if (Read(data, footer + 12) != 0x314c4150)
        return;
    const U32 directory = Read(data, footer) + shift;
    Put(data, footer, directory);
    for (U32 entry = directory; entry < footer; entry += 16) {
        const U32 index = (Read(data, entry + 4) - Header) / Stride;
        Put(data, entry + 4, rows[index]);
        const U32 table = Read(data, entry + 8) + shift;
        Put(data, entry + 8, table);
        for (U32 i = 0; i < Read(data, entry + 12); ++i) {
            const auto offset = table + i * 16 + 8;
            Put(data, offset, Read(data, offset) + shift);
            if (Read(data, entry) == NotebookRules)
                rules.push_back(offset);
        }
    }
}

// Only merge an authenticated regional archive or a parsed USA translation.
// The PAL1 directory is specific to the verified setup assets.
template <class Localizer>
inline Bytes MergeDialogue(const Bytes& original, Localizer localize, bool relocate_variants,
                           bool no_rumors) {
    constexpr U32 oldEnd = Header + Stride * OriginalCount;
    if (original.size() < oldEnd || Read(original, 8) != OriginalCount)
        return {};
    const auto language = Read(original, 12);
    // Merge the sorted IDs. Place independent copies of Jim's messages before
    // the original data so every existing payload moves by the same distance.
    Bytes out(original.begin(), original.begin() + Header);
    out.resize(Header + Stride * Count);
    Put(out, 8, Count);
    std::vector<U32> rows;
    rows.reserve(OriginalCount);
    U32 next = Header, added = 0, handoff = 0;
    for (U32 i = 0; i < Count; ++i) {
        const auto row = Header + Stride * i;
        const auto id = next < oldEnd ? Read(original, next, 2) : 0x10000;
        if (added == std::size(Dialogue::Lines) || id < Dialogue::Lines[added].id) {
            std::copy_n(original.begin() + next, Stride, out.begin() + row);
            rows.push_back(row);
            next += Stride;
            continue;
        }
        const auto line = localize(Dialogue::Lines[added++]);
        if (line.id == JimRules)
            handoff = row + 12;
        U32 src = Header;
        while (src < oldEnd && Read(original, src, 2) != (line.source ? line.source : 0x70d))
            src += Stride;
        if (src == oldEnd || id == line.id)
            return {};
        const auto text = Payload(original, src, line, language);
        if (text.empty())
            return {};
        std::copy_n(original.begin() + src, Stride, out.begin() + row);
        Put(out, row, line.id, 2);
        Put(out, row + 12, out.size());
        Put(out, row + 16, text.size());
        out.insert(out.end(), text.begin(), text.end());
        out.resize((out.size() + 3) & ~size_t(3));
    }
    const U32 shift = out.size() - oldEnd;
    std::vector<U32> rules{handoff};
    for (U32 row : rows) {
        if (const auto offset = Read(out, row + 12))
            Put(out, row + 12, offset + shift);
        if (Read(out, row, 2) == NotebookRules) {
            // Imported archives can share payloads with unrelated messages.
            if (!relocate_variants && no_rumors)
                Put(out, row + 12, Read(out, handoff));
            rules.push_back(row + 12);
        }
    }
    out.insert(out.end(), original.begin() + oldEnd, original.end());
    if (relocate_variants)
        RelocateVariants(out, shift, rows, rules);
    if (no_rumors) {
        // Multiple PAL1 layouts can reference the same message.
        std::vector<U32> edited;
        for (const auto field : rules) {
            const auto offset = Read(out, field);
            if (std::find(edited.begin(), edited.end(), offset) != edited.end())
                continue;
            if (!OmitRumorRule(std::span(out).subspan(offset, Read(out, field + 4)), language == 1))
                return {};
            edited.push_back(offset);
        }
    }
    return out;
}

inline Bytes ExpandDialogue(const Bytes& original, bool no_rumors = false) {
    constexpr U32 oldEnd = Header + Stride * OriginalCount;
    if (original.size() < oldEnd || Read(original, 8) != OriginalCount)
        return {};
    const U32 language = Read(original, 12);
    const auto* archive = FindArchive(language);
    if (!archive || Hash(original, 0, original.size()) != archive->hash)
        return {};
    return MergeDialogue(original, [language](Dialogue::Line line) { return Localize(line, language); },
                         true, no_rumors);
}
} // namespace MM3D::ClassicBombers
