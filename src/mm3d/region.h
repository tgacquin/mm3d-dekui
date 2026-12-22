// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <cstdint>

namespace MM3D::Region {
inline constexpr std::uint64_t USA = 0x0004000000125500ULL;
inline constexpr std::uint64_t Japan = 0x00040000000D6E00ULL;
inline constexpr std::uint64_t Europe = 0x0004000000125600ULL;

constexpr bool Supported(std::uint64_t title) {
    return title == USA || title == Europe || title == Japan;
}

inline std::atomic<std::uint64_t> active_title{USA};

// Existing text recipes verify the original message bytes before applying edits.
constexpr unsigned TextLanguage(unsigned archive) {
    switch (archive) {
    case 0x10: return 2; // European English
    case 0x40: return 4; // European French
    case 0x80: return 8; // European Spanish
    default: return archive;
    }
}
} // namespace MM3D::Region
