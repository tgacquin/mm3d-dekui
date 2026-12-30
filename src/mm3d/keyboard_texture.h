// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/hd_font.h"

namespace MM3D::NameKeyboard {

// ltn16.gzf pages in the texture manager's tiled and legacy decoded A4 formats.
constexpr std::array<std::uint64_t, HDFont::LatinPages> FontHashes(bool tiled) {
    if (tiled)
        return {0x510a49a1a046a54bULL, 0x5f815fb883ba0103ULL, 0xea68f9ab2f2c8124ULL};
    return {0xafbc8689c4cfc22eULL, 0x449f60cc8bef1ee9ULL, 0x5344bf4b249c4f70ULL};
}

struct FontSheets {
    // Keep only the alpha coverage, in keyboard (top-down) order. Bound the
    // atlas cost to the same resolution as the highest built-in text setting.
    static constexpr unsigned Scale = HDFont::Scale, Stride = HDFont::Width * Scale;
    std::array<std::vector<std::uint8_t>, HDFont::LatinPages> alpha;

    bool Load(unsigned page, unsigned width, unsigned height, std::span<const std::uint8_t> rgba) {
        if (page >= alpha.size() || !width || width > 16384 || width % HDFont::Width ||
            height != HDFont::Height(page) * (width / HDFont::Width) ||
            rgba.size() != std::size_t(width) * height * 4)
            return false;
        const unsigned rows = HDFont::Height(page) * Scale;
        auto& out = alpha[page];
        out.resize(Stride * rows);
        for (unsigned y = 0; y < rows; ++y) {
            const unsigned top = y * height / rows;
            const unsigned bottom = std::max(top + 1, (y + 1) * height / rows);
            for (unsigned x = 0; x < Stride; ++x) {
                const unsigned left = x * width / Stride;
                const unsigned right = std::max(left + 1, (x + 1) * width / Stride);
                unsigned sum = 0;
                for (unsigned sy = top; sy < bottom; ++sy)
                    for (unsigned sx = left; sx < right; ++sx)
                        sum += rgba[4 * ((height - 1 - sy) * width + sx) + 3];
                const unsigned count = (bottom - top) * (right - left);
                out[y * Stride + x] = (sum + count / 2) / count;
            }
        }
        return true;
    }
};

using FontSheetsPtr = std::shared_ptr<const FontSheets>;
inline FontSheetsPtr indexed_font;

inline FontSheetsPtr KeyboardTextures(bool custom_textures, bool hd_keyboard, bool custom_overrides) {
    if (!custom_textures || (hd_keyboard && !custom_overrides))
        return {};
    return std::atomic_load(&indexed_font);
}

} // namespace MM3D::NameKeyboard
