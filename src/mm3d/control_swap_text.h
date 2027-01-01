// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include "mm3d/control_swap.h"

namespace MM3D::ControlSwap {

inline unsigned TextMode() {
    return unsigned(start_select.load()) | (unsigned(shoulders.load()) << 1);
}

inline std::uint64_t Hash(std::string_view s, size_t capacity) {
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < capacity; ++i)
        hash = (hash ^ (i < s.size() ? static_cast<unsigned char>(s[i]) : 0)) * 0x100000001b3ULL;
    return hash;
}

// Native pictograms follow the swapped atlas. Only printed button names need
// editing here. Preserve command operands and recompute their halfword alignment.
inline std::string PhysicalText(std::string_view source, unsigned mode, size_t capacity) {
    if (!mode || source.find_first_of("SZLR") == source.npos)
        return std::string(source);
    const auto letter = [](unsigned char c) {
        return c >= 128 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
               (c >= '0' && c <= '9') || c == '_';
    };
    const auto encode = [&](bool compact, bool icons) -> std::optional<std::string> {
        std::string out;
        for (size_t i = 0; i < source.size();) {
            if (source[i] == 0x7f) {
                const size_t arg = (i + 2) & ~size_t(1);
                if (arg + 2 > source.size() || (arg != i + 1 && source[i + 1] != 0) ||
                    source[arg + 1] != 0)
                    return {};
                const unsigned cmd = static_cast<unsigned char>(source[arg]);
                unsigned words = 0;
                switch (cmd) {
                case 0:
                case 1:
                case 2:
                case 0x27:
                case 0x28:
                case 0x2c:
                case 0x37:
                    break;
                case 0x25:
                case 0x26:
                case 0x29:
                case 0x2b:
                case 0x31:
                case 0x3a:
                    words = 1;
                    break;
                case 0x32:
                    words = 2;
                    break;
                default:
                    return {};
                }
                const size_t end = arg + 2 + 2 * words;
                if (end > source.size())
                    return {};
                // In a full native slot SELECT can take two more aligned bytes.
                // Keep the notebook instruction in its surrounding text color.
                if (!(compact && cmd == 0x3a && source[arg + 2] == 1 && source[arg + 3] == 0 &&
                      source.substr(end, 5) == "START")) {
                    out.push_back(0x7f);
                    if (out.size() & 1)
                        out.push_back(0);
                    out.append(source.substr(arg, end - arg));
                }
                i = end;
                if (!cmd) {
                    if (source.find_first_not_of('\0', i) != source.npos)
                        return {};
                    return out;
                }
                continue;
            }
            const auto begin = i;
            while (i < source.size() && source[i] != 0x7f)
                ++i;
            const auto text = source.substr(begin, i - begin);
            for (size_t j = 0; j < text.size();) {
                const size_t pos = j;
                while (j < text.size() && letter(text[j]))
                    ++j;
                if (pos == j) {
                    out.push_back(text[j++]);
                    continue;
                }
                auto word = text.substr(pos, j - pos);
                if (mode & 1) {
                    if (word == "START")
                        word = "SELECT";
                    else if (word == "SELECT")
                        word = "START";
                }
                if ((mode & 2) && icons &&
                    (word == "R" || (word == "L" && (j == text.size() || text[j] != '\'')))) {
                    // The atlas swaps these logical L/R cells for physical ZL/ZR.
                    out.push_back(0x7f);
                    if (out.size() & 1)
                        out.push_back(0);
                    out.append("\x25\0", 2);
                    out.push_back(word == "R" ? 6 : 5);
                    out.push_back(0);
                    continue;
                }
                if (mode & 2) {
                    if (word == "ZR")
                        word = "R";
                    else if (word == "ZL")
                        word = "L";
                    else if (word == "R")
                        word = "ZR";
                    else if (word == "L" && (j == text.size() || text[j] != '\''))
                        word = "ZL";
                }
                out.append(word);
            }
        }
        return {};
    };

    auto out = encode(false, true);
    if (out && out->size() > capacity)
        out = encode(true, true);
    if (out && out->size() > capacity)
        out = encode(true, false);
    return out && out->size() <= capacity ? std::move(*out) : std::string(source);
}

// Gear message 0x170d and Ocarina pickup 0x004c.
struct MessageButton {
    unsigned archive, size, offset;
    std::uint64_t hash;
};

inline constexpr MessageButton CameraButtons[]{
    {2, 134, 46, 0x2e1db90a1fe92934ULL},  {16, 134, 46, 0x2e1db90a1fe92934ULL},
    {4, 144, 45, 0xe220122c16c0fbf8ULL},  {64, 144, 45, 0xd78b8f9d0682d6d7ULL},
    {8, 146, 49, 0xc266ebe0daab837aULL},  {128, 146, 49, 0xc266ebe0daab837aULL},
    {32, 138, 34, 0x9ee7de1c2e6d44a9ULL}, {256, 124, 42, 0x06fa27846fa8d24eULL}};

inline std::optional<std::string> CameraText(const MessageButton& recipe,
                                             const std::string& current, bool active, bool click) {
    // Rebuild only the first instruction line. The shutter glyph and the
    // storage limit on the following lines stay in the original language.
    struct Line {
        std::string_view before, after, click_before, click_after;
    };
    Line line;
    switch (recipe.archive) {
    case 2:
    case 16:
        line = {"Use it with ", " and snap pictographs", "Press the right ", ", then shoot"};
        break;
    case 4:
    case 64:
        line = {"Sortez-la avec ", " et appuyez sur", "Pressez le ", " droit, puis"};
        break;
    case 8:
    case 128:
        line = {"Úsala con ", " y toma luminografías", "Pulsa el ", " derecho y dispara"};
        break;
    case 32:
        line = {"Drücke ", ", um sie zu zücken.", "Drücke den rechten ", "."};
        break;
    case 256:
        line = {"Usalo con ", " e scatta immagini", "Premi ", " destro e scatta"};
        break;
    default:
        return {};
    }
    if (current.size() != recipe.size || recipe.offset < line.before.size())
        return {};
    const auto start = recipe.offset - line.before.size();
    const auto instruction = [&](unsigned glyph, std::string_view legacy = {}) {
        std::string result(glyph == 17 ? line.click_before : line.before);
        const auto command = [&](char op) {
            result.push_back(0x7f);
            if ((start + result.size()) & 1)
                result.push_back(0);
            result.push_back(op);
            result.push_back(0);
        };
        if (glyph) {
            command(0x25);
            result.push_back(char(glyph));
            result.push_back(0);
        } else {
            result.append(legacy);
        }
        result.append(glyph == 17 ? line.click_after : line.after);
        command(1);
        return result;
    };
    // ZL follows the shoulder atlas swap. Accept old printed prompts from
    // save states, but require the reconstructed native message to match.
    const auto native = instruction(32), shoulder = instruction(52), stick = instruction(17);
    const auto& desired = !active ? native : click ? stick : shoulder;
    if (desired.size() > native.size())
        return {};
    for (const auto& from : {native, shoulder, stick, instruction(0, "R3"), instruction(0, "ZL"),
                             instruction(0, "L")}) {
        if (current.compare(start, from.size(), from) != 0)
            continue;
        auto restored = current;
        restored.replace(start, from.size(), native);
        if (restored.find_last_not_of('\0') >= recipe.size)
            return {};
        restored.resize(recipe.size);
        if (Hash(restored, recipe.size) != recipe.hash)
            return {};
        restored.replace(start, native.size(), desired);
        restored.resize(recipe.size);
        return restored;
    }
    return {};
}

// Pickup 004c, command 0x25. In Pictogram.mfl operand 12 highlights the
// right arm of the D-pad. Offsets point to the command, after its alignment byte.
inline constexpr MessageButton OcarinaPickupButtons[]{
    {2, 358, 160, 0xb0562abd377b9351ULL},  {16, 358, 160, 0xb0562abd377b9351ULL},
    {4, 416, 176, 0x838baac15a6b6592ULL},  {64, 418, 178, 0x73a316247147f150ULL},
    {8, 388, 168, 0x8ea767acd4b6ed39ULL},  {128, 388, 160, 0x8c0ee3be729fcbd8ULL},
    {32, 470, 186, 0xafdce41f53df54e9ULL}, {256, 446, 182, 0xb392aafe875d8af2ULL}};

inline std::optional<std::string> OcarinaPickupText(const MessageButton& recipe,
                                                    std::string current, bool active) {
    const size_t command = recipe.offset;
    if (current.size() != recipe.size || command < 10 || command + 4 > current.size() ||
        current.compare(command, 2, "\x25\0", 2) != 0)
        return {};
    std::string_view native, edited;
    if (recipe.archive == 4 || recipe.archive == 64) {
        native = "Touchez";
        edited = "Pressez";
    } else if (recipe.archive == 32) {
        // The shorter German verb moves the marker one byte earlier. Its
        // alignment byte keeps the command and the rest of the page in place.
        native = "Berühre \x7f";
        edited = std::string_view("Drücke \x7f\0", 10);
    }
    const size_t start = command - 10;
    constexpr char ocarina = 31, dpad_right = 12;
    if (current[command + 2] == dpad_right) {
        if (current.compare(start, edited.size(), edited) != 0)
            return {};
        current.replace(start, edited.size(), native);
        current[command + 2] = ocarina;
    }
    if (Hash(current, recipe.size) != recipe.hash)
        return {};
    if (active) {
        current.replace(start, native.size(), edited);
        current[command + 2] = dpad_right;
    }
    return current;
}

// These three stock notebook messages sit outside the single-screen rewrites.
// Keep only the offset and signature. Reconstruct the small colored button span
// from the user's archive so a save state can be restored under either mapping.
struct NotebookButton {
    unsigned language, id, size, offset;
    bool space;
    std::uint64_t hash;
};

inline constexpr NotebookButton NotebookButtons[]{
    {2, 0x0050, 176, 138, false, 0xfa7e7bd931201fd5ULL},
    {2, 0x0737, 548, 17, false, 0xe0cf3ac6520ff670ULL},
    {2, 0x1796, 126, 90, true, 0x5dad8f42398c8a8eULL},
    {4, 0x0050, 212, 164, false, 0x8d0a5bc917dd927bULL},
    {4, 0x0737, 502, 25, false, 0x757d1398479189b6ULL},
    {4, 0x1796, 152, 128, false, 0xf04a1d702dd55139ULL},
    {8, 0x0050, 212, 175, false, 0x2a4751c14dd42b57ULL},
    {8, 0x0737, 526, 19, false, 0xedd8f1b90e397238ULL},
    {8, 0x1796, 146, 123, false, 0x1e1e0c519b8651dcULL},
};

inline std::string ButtonSpan(unsigned offset, bool space, bool physical, bool compact) {
    std::string out;
    const auto color = [&](char value) {
        out.push_back(0x7f);
        if ((offset + out.size()) & 1)
            out.push_back(0);
        out.append("\x3a\0", 2);
        out.push_back(value);
        out.push_back(0);
    };
    if (!compact)
        color(1);
    out += physical ? "SELECT" : "START";
    if (space)
        out.push_back(' ');
    color(11);
    return out;
}

inline std::optional<std::string> NotebookText(const NotebookButton& recipe, std::string current,
                                               bool swap) {
    const auto at = recipe.offset;
    const auto logical = ButtonSpan(at, recipe.space, false, false);
    auto physical = ButtonSpan(at, recipe.space, true, false);
    if (physical.size() > logical.size())
        physical = ButtonSpan(at, recipe.space, true, true);
    if (at + logical.size() > current.size())
        return {};
    if (current.compare(at, physical.size(), physical) == 0) {
        current.replace(at, physical.size(), logical);
        current.resize(recipe.size);
    }
    const auto hash = Hash(current, recipe.size);
    if (hash != recipe.hash)
        return {};
    if (current.compare(at, logical.size(), logical) != 0)
        return {};
    if (swap)
        current.replace(at, logical.size(), physical);
    current.resize(recipe.size, 0);
    return current;
}
}
