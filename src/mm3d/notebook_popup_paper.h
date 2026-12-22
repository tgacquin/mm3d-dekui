// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace MM3D::NotebookPopups {
// common_up_bg.ctxb in the US SubMenu archive. The modern pack index
// hashes the ETC1 tiles, the older one hashes bottom-up RGBA pixels.
constexpr std::uint64_t PaperHash(bool tiled) {
    return tiled ? 0xdee2d5d66be45f6full : 0x57d6502e887da032ull;
}
struct BookPaper {
    unsigned width, height;
    std::vector<std::uint8_t> pixels;
    // Sample a 252 x 62 window from the 16 x 256 repeating notebook strip.
    // Pack pixels use the renderer's bottom-up order. The regular dialogue
    // mask owns all alpha, including the corners and the closing animation.
    std::array<unsigned char, 4> Color(unsigned x, unsigned y, unsigned char alpha) const {
        const auto sx = (((2 * x + 1) * 252) % (2048 * 16)) * width / (2048 * 16);
        const auto sy = height - 1 - ((97 * 512 + (2 * y + 1) * 62) * height) / (512 * 256);
        const auto offset = 4 * (sy * width + sx);
        return {pixels[offset], pixels[offset + 1], pixels[offset + 2], alpha};
    }
};
using PaperPtr = std::shared_ptr<const BookPaper>;
inline std::mutex paperMutex;
inline PaperPtr indexedPaper;
inline PaperPtr GetPaper(bool enabled) {
    if (!enabled)
        return {};
    std::scoped_lock guard(paperMutex);
    return indexedPaper;
}
inline void SetPaper(PaperPtr replacement) {
    std::scoped_lock guard(paperMutex);
    indexedPaper = std::move(replacement);
}
template <class Texture>
PaperPtr CopyPaper(const Texture& tex) {
    if (!tex.width || !tex.height || tex.width > 512 || tex.height > 8192 ||
        tex.data.size() != std::size_t(tex.width) * tex.height * 4)
        return {};
    // The original ETC1 paper is opaque. Avoid invisible or partially
    // transparent replacements interfering with text legibility.
    for (std::size_t i = 3; i < tex.data.size(); i += 4)
        if (tex.data[i] != 255)
            return {};
    return std::make_shared<BookPaper>(BookPaper{tex.width, tex.height, tex.data});
}
} // namespace MM3D::NotebookPopups
