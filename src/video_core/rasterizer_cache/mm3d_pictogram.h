// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/counter_font.h"
#include "video_core/rasterizer_cache/utils.h"

namespace VideoCore {
// Sample the original pack for both copies so the second read still sees the
// unswapped icons. This also works with compressed textures and leaves the
// original surface available immediately when the control setting changes.
template <class Runtime, class Surface>
bool BlitSwappedPictogram(Runtime& runtime, Surface& source, Surface& dest, bool linear = false) {
    namespace Counter = MM3D::CounterFont;
    const auto rect = [](Counter::Region cell, const Surface& surface) {
        const auto [width, height] = surface.RealExtent();
        const auto x = [&](u32 px) { return MM3D::HDFont::PixelBoundary(px, width / 256.f); };
        const auto y = [&](u32 px) { return height - MM3D::HDFont::PixelBoundary(px, height / 128.f); };
        return Common::Rectangle<u32>{x(cell.x), y(cell.y), x(cell.x + cell.width), y(cell.y + cell.height)};
    };
    const auto lr = rect(Counter::ShoulderLR, source);
    const auto z = rect(Counter::ShoulderZLZR, source);
    if (!lr.GetWidth() || !lr.GetHeight() || !z.GetHeight())
        return false;
    constexpr Counter::Region full{0, 0, 256, 128};
    runtime.BlitSampledColor(source, dest, {.src_rect = rect(full, source), .dst_rect = rect(full, dest)}, linear);
    runtime.BlitSampledColor(source, dest, {.src_rect = z, .dst_rect = rect(Counter::ShoulderLR, dest)}, linear);
    runtime.BlitSampledColor(source, dest, {.src_rect = lr, .dst_rect = rect(Counter::ShoulderZLZR, dest)}, linear);
    return true;
}
} // namespace VideoCore
