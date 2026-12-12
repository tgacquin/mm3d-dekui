// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/hud_adjustments.h"
#include "mm3d/texture_picker.h"
#include "video_core/renderer_vulkan/vk_texture_runtime.h"

namespace Vulkan {
inline void CaptureSunPreview(const Instance& instance, Scheduler& scheduler,
                    TextureRuntime& runtime, Surface& atlas, unsigned request) {
    using Sun = MM3D::HudAdjustments::SunPivot;
    const auto extent = atlas.RealExtent();
    const auto x = [&](unsigned px) { return (px * extent.width + 256) / 512; };
    const auto y = [&](unsigned px) { return extent.height - (px * extent.height + 128) / 256; };
    const Common::Rectangle<u32> rect{x(Sun::Left), y(Sun::Top), x(Sun::Left + Sun::Size), y(Sun::Top + Sun::Size)};
    if (!rect.GetWidth() || !rect.GetHeight()) return;
    VideoCore::SurfaceParams params{};
    params.width = params.stride = std::min(rect.GetWidth(), 192u);
    params.height = std::min(rect.GetHeight(), 192u);
    params.pixel_format = VideoCore::PixelFormat::RGBA8;
    params.UpdateParams();
    Surface crop(runtime, params);
    runtime.BlitSampledColor(atlas, crop, {.src_rect=rect, .dst_rect=params.GetRect()}, false);
    MM3D::Textures::PublishSunCrop(instance, scheduler, crop.Image(), params.width, params.height, request);
}
}
