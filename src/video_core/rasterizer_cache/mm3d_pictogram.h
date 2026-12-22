// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/counter_font.h"
#include "video_core/rasterizer_cache/utils.h"

namespace VideoCore {
// Sample the original pack for both copies so the second read still sees the
// unswapped icons. This also works with compressed textures and leaves the
// original surface available immediately when the control setting changes.
template <class Runtime, class Surface>
bool BlitSwappedPictogram(Runtime& runtime, Surface& source, Surface& dest) {
    namespace Counter = MM3D::CounterFont;
    const auto [width, height] = source.RealExtent();
    const auto rect = [&](Counter::Region cell) {
        const auto x = [&](u32 px) { return MM3D::HDFont::PixelBoundary(px, width / 256.f); };
        const auto y = [&](u32 px) { return height - MM3D::HDFont::PixelBoundary(px, height / 128.f); };
        return Common::Rectangle<u32>{x(cell.x), y(cell.y), x(cell.x + cell.width), y(cell.y + cell.height)};
    };
    const auto lr = rect(Counter::ShoulderLR);
    const auto z = rect(Counter::ShoulderZLZR);
    if (!lr.GetWidth() || !lr.GetHeight() || !z.GetHeight())
        return false;
    const Common::Rectangle<u32> full{0, height, width, 0};
    runtime.BlitSampledColor(source, dest, {.src_rect = full, .dst_rect = full}, false);
    runtime.BlitSampledColor(source, dest, {.src_rect = z, .dst_rect = lr}, false);
    runtime.BlitSampledColor(source, dest, {.src_rect = lr, .dst_rect = z}, false);
    return true;
}
} // namespace VideoCore
