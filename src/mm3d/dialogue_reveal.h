// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace MM3D::DialogueReveal {

using Cell = std::array<float, 4>; // Atlas origin and extent in native texture coordinates.
struct Page {
    std::uint32_t index{}, geometry{}, records{}, total{};
    float clock{}; // Native reveal time in units of one character.
    std::vector<Cell> visible;
    bool operator==(const Page&) const = default;
};

inline bool Growing(const Page& previous, const Page& current) {
    if (previous.index != current.index || previous.geometry != current.geometry ||
        previous.records != current.records || current.total < previous.total ||
        current.visible.size() <= previous.visible.size() + 1)
        return false;
    const float ticks = current.clock - previous.clock;
    const auto added = current.visible.size() - previous.visible.size();
    // Skip/instant text advances the native clock by thousands of ticks.
    return ticks > 0 && ticks <= 8 && added <= std::ceil(ticks) &&
           std::equal(previous.visible.begin(), previous.visible.end(), current.visible.begin());
}

struct BatchCursor {
    std::shared_ptr<const Page> page;
    std::uint64_t frame{};
    std::uint32_t generation{}, framebuffer{};
    unsigned midpoint{}, consumed{};

    // Consume the native stream in order, counting across draw and atlas boundaries.
    // Both quads (shadow and face) must match the corresponding native glyph.
    template<class Uniform>
    std::optional<unsigned> Take(unsigned vertices, Uniform uniform) {
        if (!page) return {};
        const unsigned count = vertices / 12;
        if (!count || count > 8 || vertices != count * 12 || consumed + count > page->visible.size()) {
            page.reset();
            return {};
        }
        for (unsigned glyph = 0; glyph < count; ++glyph) {
            const auto& cell = page->visible[consumed + glyph];
            for (unsigned quad = 0; quad < 2; ++quad) {
                const auto desc = uniform(10 + 8 * glyph + 4 * quad);
                if ((desc[0] != 1 && desc[0] != 0) || desc[1] != 3 || !(desc[2] >= 0 && desc[2] <= 94) ||
                    std::floor(desc[2]) != desc[2] || !(desc[3] < 0)) {
                    page.reset();
                    return {};
                }
                const auto u = uniform(unsigned(desc[2])), v = uniform(unsigned(desc[2]) + 1);
                if (u != Cell{0, cell[0], 0, cell[2]} || v != Cell{0, cell[1], cell[3], 0}) {
                    page.reset();
                    return {};
                }
            }
        }
        const unsigned shown = std::min(count, midpoint - std::min(consumed, midpoint));
        consumed += count;
        if (consumed == page->visible.size()) page.reset();
        return shown * 12;
    }
};
} // namespace MM3D::DialogueReveal
