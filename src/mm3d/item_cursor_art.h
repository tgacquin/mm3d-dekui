// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>
#include <span>
#include "common/color.h"
#include "video_core/utils.h"

namespace MM3D::ItemCursorArt {

// CursorItemCollect and the file stones use the same two cells of btn_return.ctxb.
// Only retain the border and glow from the player's bound RGBA4 sheet.
constexpr unsigned Width = 48, Height = 24, SheetWidth = 128, SheetHeight = 64;
inline std::array<u8, Width * Height * 4> rgba;
inline std::atomic_bool available{false};
inline std::once_flag decoded;

inline void Observe(std::span<const u8> sheet) {
    if (available.load() || sheet.size() != SheetWidth * SheetHeight * 2)
        return;
    // Hash just the cursor tiles. The captions elsewhere on the sheet are localized.
    u64 hash = 0xcbf29ce484222325ULL;
    for (unsigned y = 0; y < Height; y += 8)
        for (u8 byte : sheet.subspan(y * SheetWidth * 2, Width * 8 * 2))
            hash = (hash ^ byte) * 0x100000001b3ULL;
    if (hash != 0xf01e3d0808c40537ULL)
        return;
    std::call_once(decoded, [&] {
        for (unsigned y = 0; y < Height; ++y)
            for (unsigned x = 0; x < Width; ++x) {
                const auto offset =
                    (y / 8) * 8 * SheetWidth * 2 + VideoCore::GetMortonOffset(x, y, 2);
                const auto pixel = Common::Color::DecodeRGBA4(sheet.data() + offset);
                std::copy_n(pixel.AsArray(), 4, rgba.data() + 4 * (y * Width + x));
            }
        available = true;
    });
}
} // namespace MM3D::ItemCursorArt
