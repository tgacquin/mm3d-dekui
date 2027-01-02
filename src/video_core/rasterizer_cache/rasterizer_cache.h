
// Copyright 2015-2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#pragma once

#include <type_traits>
#include <boost/container/small_vector.hpp>
#include <boost/range/iterator_range.hpp>
#include "common/alignment.h"
#include "common/logging/log.h"
#include "common/microprofile.h"
#include "common/scope_exit.h"
#include "common/settings.h"
#include "core/memory.h"
#ifdef ENABLE_MM3D_PRESENTATION
#include "mm3d/hd_font.h"
#include "mm3d/dawn_cards.h"
#include "common/hash.h"
#include "mm3d/counter_font.h"
#include "mm3d/fan_text.h"
#include "mm3d/control_swap.h"
#include "mm3d/hud_sampling.h"
#include "mm3d/ocarina_vignette.h"
#include "mm3d/native_menu_rate.h"
#include "video_core/pica/shader_setup.h"
#include "video_core/rasterizer_cache/mm3d_pictogram.h"
#endif
#include "video_core/custom_textures/custom_tex_manager.h"
#include "video_core/pica/regs_external.h"
#include "video_core/pica/regs_internal.h"
#include "video_core/rasterizer_cache/rasterizer_cache_base.h"
#include "video_core/rasterizer_cache/surface_base.h"
#include "video_core/renderer_base.h"
#include "video_core/texture/texture_decode.h"

namespace VideoCore {

MICROPROFILE_DECLARE(RasterizerCache_CopySurface);
MICROPROFILE_DECLARE(RasterizerCache_UploadSurface);
MICROPROFILE_DECLARE(RasterizerCache_DownloadSurface);
MICROPROFILE_DECLARE(RasterizerCache_Invalidation);

constexpr auto RangeFromInterval(const auto& map, const auto& interval) {
    return boost::make_iterator_range(map.equal_range(interval));
}

template <class T>
RasterizerCache<T>::RasterizerCache(Memory::MemorySystem& memory_,
                                    CustomTexManager& custom_tex_manager_, Runtime& runtime_,
                                    Pica::RegsInternal& regs_, RendererBase& renderer_)
    : memory{memory_}, custom_tex_manager{custom_tex_manager_}, runtime{runtime_}, regs{regs_},
      renderer{renderer_}, resolution_scale_factor{renderer.GetResolutionScaleFactor()},
      filter{Settings::values.texture_filter.GetValue()},
      dump_textures{Settings::values.dump_textures.GetValue()},
      use_custom_textures{Settings::values.custom_textures.GetValue()} {
    using TextureConfig = Pica::TexturingRegs::TextureConfig;

    // Create null handles for all cached resources
    void(slot_surfaces.insert(runtime, SurfaceParams{
                                           .width = 1,
                                           .height = 1,
                                           .stride = 1,
                                           .texture_type = VideoCore::TextureType::Texture2D,
                                           .pixel_format = VideoCore::PixelFormat::RGBA8,
                                           .type = VideoCore::SurfaceType::Color,
                                       }));
    void(slot_surfaces.insert(runtime, SurfaceParams{
                                           .width = 1,
                                           .height = 1,
                                           .stride = 1,
                                           .texture_type = TextureType::CubeMap,
                                           .pixel_format = PixelFormat::RGBA8,
                                           .type = SurfaceType::Color,
                                       }));
    void(slot_samplers.insert(runtime, SamplerParams{
                                           .mag_filter = TextureConfig::TextureFilter::Linear,
                                           .min_filter = TextureConfig::TextureFilter::Linear,
                                           .mip_filter = TextureConfig::TextureFilter::Linear,
                                           .wrap_s = TextureConfig::WrapMode::ClampToBorder,
                                           .wrap_t = TextureConfig::WrapMode::ClampToBorder,
                                       }));

    auto& null_surface = slot_surfaces[NULL_SURFACE_ID];
    runtime.ClearTexture(null_surface, {
                                           .texture_level = 0,
                                           .texture_layer = 0,
                                           .texture_rect = null_surface.GetScaledRect(),
                                           .value =
                                               {
                                                   .color = {0.f, 0.f, 0.f, 0.f},
                                               },
                                       });

    auto& null_surface_cube = slot_surfaces[NULL_SURFACE_CUBE_ID];
    // Clear all cubemap faces
    for (u32 cube_layer_index = 0; cube_layer_index < 6; ++cube_layer_index) {
        runtime.ClearTexture(null_surface_cube,
                             {
                                 .texture_level = 0,
                                 .texture_layer = cube_layer_index,
                                 .texture_rect = null_surface_cube.GetScaledRect(),
                                 .value =
                                     {
                                         .color = {0.f, 0.f, 0.f, 0.f},
                                     },
                             });
    }
}

template <class T>
RasterizerCache<T>::~RasterizerCache() {
    ClearAll(false);
}

template <class T>
void RasterizerCache<T>::TickFrame() {
    custom_tex_manager.TickFrame();
    RunGarbageCollector();

    const auto new_filter = Settings::values.texture_filter.GetValue();
    if (filter != new_filter) [[unlikely]] {
        filter = new_filter;
        UnregisterAll();
    }

    const u32 scale_factor = renderer.GetResolutionScaleFactor();
    const bool resolution_scale_changed = resolution_scale_factor != scale_factor;
    const bool use_custom_texture_changed =
        Settings::values.custom_textures.GetValue() != use_custom_textures;

    if (resolution_scale_changed || use_custom_texture_changed) {
        resolution_scale_factor = scale_factor;
        use_custom_textures = Settings::values.custom_textures.GetValue();
        if (use_custom_textures) {
            custom_tex_manager.FindCustomTextures();
        }
        UnregisterAll();
    }
}

template <class T>
void RasterizerCache<T>::RunGarbageCollector() {
    const u64 resource_free_tick = runtime.GetResourceFreeTick();
    for (auto it = sentenced.begin(); it != sentenced.end();) {
        const auto [surface_id, resource_last_used_tick] = *it;
        // Tick-values less than or equal to the current resource-tick are possibly still in-use.
        // Tick-values larger than the current resource-tick are not being utilized anymore and can
        // be safely deleted.
        if (resource_free_tick <= resource_last_used_tick) {
            // Resource is still in-use, skip deletion
            it++;
            continue;
        }
        RemoveFramebuffers(surface_id);
        slot_surfaces.erase(surface_id);
        it = sentenced.erase(it);
    }
}

template <class T>
void RasterizerCache<T>::RemoveFramebuffers(SurfaceId surface_id) {
    for (auto it = framebuffers.begin(); it != framebuffers.end();) {
        const auto& params = it->first;
        if (params.color_id == surface_id || params.depth_id == surface_id) {
            slot_framebuffers.erase(it->second);
            it = framebuffers.erase(it);
        } else {
            it++;
        }
    }
}

template <class T>
void RasterizerCache<T>::RemoveTextureCubeFace(SurfaceId surface_id) {
    if (False(slot_surfaces[surface_id].flags & SurfaceFlagBits::Tracked)) {
        return;
    }

    for (auto it = texture_cube_cache.begin(); it != texture_cube_cache.end();) {
        TextureCube& cube = it->second;
        for (SurfaceId& face_id : cube.face_ids) {
            if (face_id == surface_id) {
                face_id = SurfaceId{};
            }
        }
        if (std::none_of(cube.face_ids.begin(), cube.face_ids.end(),
                         [](SurfaceId id) { return id; })) {
            sentenced.emplace_back(cube.surface_id, runtime.GetResourceTick());
            it = texture_cube_cache.erase(it);
        } else {
            it++;
        }
    }
}

template <class T>
bool RasterizerCache<T>::AccelerateTextureCopy(const Pica::DisplayTransferConfig& config) {
    const DebugScope scope{runtime, Common::Vec4f{0.f, 0.f, 1.f, 1.f},
                           "RasterizerCache::AccelerateTextureCopy ({})", config.DebugName()};

    // Texture copy size is aligned to 16 byte units
    const u32 copy_size = Common::AlignDown(config.texture_copy.size, 16);
    if (copy_size == 0) {
        return false;
    }

    u32 input_gap = config.texture_copy.input_gap * 16;
    u32 input_width = config.texture_copy.input_width * 16;
    if (input_width == 0 && input_gap != 0) {
        return false;
    }
    if (input_gap == 0 || input_width >= copy_size) {
        input_width = copy_size;
        input_gap = 0;
    }
    if (copy_size % input_width != 0) {
        return false;
    }

    u32 output_gap = config.texture_copy.output_gap * 16;
    u32 output_width = config.texture_copy.output_width * 16;
    if (output_width == 0 && output_gap != 0) {
        return false;
    }
    if (output_gap == 0 || output_width >= copy_size) {
        output_width = copy_size;
        output_gap = 0;
    }
    if (copy_size % output_width != 0) {
        return false;
    }

    SurfaceParams src_params;
    src_params.addr = config.GetPhysicalInputAddress();
    src_params.stride = input_width + input_gap; // stride in bytes
    src_params.width = input_width;              // width in bytes
    src_params.height = copy_size / input_width;
    src_params.size = ((src_params.height - 1) * src_params.stride) + src_params.width;
    src_params.end = src_params.addr + src_params.size;

    const auto [src_surface_id, src_rect] = GetTexCopySurface(src_params);
    if (!src_surface_id) {
        return false;
    }

    const SurfaceParams src_info = slot_surfaces[src_surface_id];
    if (output_gap != 0 &&
        (output_width != src_info.BytesInPixels(src_rect.GetWidth() / src_info.res_scale) *
                             (src_info.is_tiled ? 8 : 1) ||
         output_gap % src_info.BytesInPixels(src_info.is_tiled ? 64 : 1) != 0)) {
        return false;
    }

    SurfaceParams dst_params = src_info;
    dst_params.addr = config.GetPhysicalOutputAddress();
    dst_params.width = src_rect.GetWidth() / src_info.res_scale;
    dst_params.stride =
        dst_params.width + src_info.PixelsInBytes(src_info.is_tiled ? output_gap / 8 : output_gap);
    dst_params.height = src_rect.GetHeight() / src_info.res_scale;
    dst_params.res_scale = src_info.res_scale;
    dst_params.UpdateParams();

    // Since we are going to invalidate the gap if there is one, we will have to load it first
    const bool load_gap = output_gap != 0;
    const auto [dst_surface_id, dst_rect] =
        GetSurfaceSubRect(dst_params, ScaleMatch::Upscale, load_gap);
    if (!dst_surface_id) {
        return false;
    }

    Surface& src_surface = slot_surfaces[src_surface_id];
    Surface& dst_surface = slot_surfaces[dst_surface_id];

    if (dst_surface.type == SurfaceType::Texture ||
        !CheckFormatsBlittable(src_surface.pixel_format, dst_surface.pixel_format)) {
        return false;
    }

    if (src_rect.GetWidth() != dst_rect.GetWidth()) {
        LOG_ERROR(
            HW_GPU,
            "Surface source and destination width mismatch, skipping... src_width={}, dst_width={}",
            src_rect.GetWidth(), dst_rect.GetHeight());
        return false;
    }

    const TextureCopy texture_copy = {
        .src_level = src_surface.LevelOf(src_params.addr),
        .dst_level = dst_surface.LevelOf(dst_params.addr),
        .src_offset = {src_rect.left, src_rect.bottom},
        .dst_offset = {dst_rect.left, dst_rect.bottom},
        .extent = {src_rect.GetWidth(), src_rect.GetHeight()},
    };
    runtime.CopyTextures(src_surface, dst_surface, texture_copy);

    InvalidateRegion(dst_params.addr, dst_params.size, dst_surface_id);
    return true;
}

template <class T>
bool RasterizerCache<T>::AccelerateDisplayTransfer(const Pica::DisplayTransferConfig& config) {
    const DebugScope scope{runtime, Common::Vec4f{0.f, 0.f, 1.f, 1.f},
                           "RasterizerCache::AccelerateDisplayTransfer ({})", config.DebugName()};

    SurfaceParams src_params;
    src_params.addr = config.GetPhysicalInputAddress();
    src_params.width = config.output_width;
    src_params.stride = config.input_width;
    src_params.height = config.output_height;
    src_params.is_tiled = !config.input_linear;
    src_params.pixel_format = PixelFormatFromGPUPixelFormat(config.input_format);
    src_params.UpdateParams();

    SurfaceParams dst_params;
    dst_params.addr = config.GetPhysicalOutputAddress();
    dst_params.width = config.scaling != config.NoScale ? config.output_width.Value() / 2
                                                        : config.output_width.Value();
    dst_params.height = config.scaling == config.ScaleXY ? config.output_height.Value() / 2
                                                         : config.output_height.Value();
    dst_params.is_tiled = config.input_linear != config.dont_swizzle;
    dst_params.pixel_format = PixelFormatFromGPUPixelFormat(config.output_format);
    dst_params.UpdateParams();

    // Using flip_vertically alongside crop_input_lines produces skewed output on hardware.
    // We have to emulate this because some games rely on this behaviour to render correctly.
    if (config.flip_vertically && config.crop_input_lines) {
        dst_params.addr += (config.input_width - config.output_width) * (config.output_height - 1) *
                           Pica::BytesPerPixel(config.output_format);
    }

    auto [src_surface_id, src_rect] = GetSurfaceSubRect(src_params, ScaleMatch::Ignore, true);
    if (!src_surface_id) {
        return false;
    }

    dst_params.res_scale = slot_surfaces[src_surface_id].res_scale;

    const auto [dst_surface_id, dst_rect] =
        GetSurfaceSubRect(dst_params, ScaleMatch::Upscale, false);
    if (!dst_surface_id) {
        return false;
    }

    Surface& src_surface = slot_surfaces[src_surface_id];
    Surface& dst_surface = slot_surfaces[dst_surface_id];

    if (src_surface.is_tiled != dst_surface.is_tiled) {
        std::swap(src_rect.top, src_rect.bottom);
    }
    if (config.flip_vertically) {
        std::swap(src_rect.top, src_rect.bottom);
    }

    if (!CheckFormatsBlittable(src_surface.pixel_format, dst_surface.pixel_format)) {
        return false;
    }

    const TextureBlit texture_blit = {
        .src_level = src_surface.LevelOf(src_params.addr),
        .dst_level = dst_surface.LevelOf(dst_params.addr),
        .src_rect = src_rect,
        .dst_rect = dst_rect,
    };
    runtime.BlitTextures(src_surface, dst_surface, texture_blit);

    InvalidateRegion(dst_params.addr, dst_params.size, dst_surface_id);
    return true;
}

template <class T>
bool RasterizerCache<T>::AccelerateFill(const Pica::MemoryFillConfig& config) {
    const DebugScope scope{runtime, Common::Vec4f{1.f, 0.f, 1.f, 1.f},
                           "RasterizerCache::AccelerateFill ({})", config.DebugName()};

    SurfaceParams params;
    params.addr = config.GetStartAddress();
    params.end = config.GetEndAddress();
    params.size = params.end - params.addr;
    params.type = SurfaceType::Fill;
    params.res_scale = std::numeric_limits<u16>::max();

    SurfaceId fill_surface_id = slot_surfaces.insert(runtime, params);
    Surface& fill_surface = slot_surfaces[fill_surface_id];

    std::memcpy(&fill_surface.fill_data[0], &config.value_32bit, sizeof(u32));
    if (config.fill_32bit) {
        fill_surface.fill_size = 4;
    } else if (config.fill_24bit) {
        fill_surface.fill_size = 3;
    } else {
        fill_surface.fill_size = 2;
    }

    RegisterSurface(fill_surface_id);
    InvalidateRegion(fill_surface.addr, fill_surface.size, fill_surface_id);
    return true;
}

#ifdef ENABLE_MM3D_PRESENTATION
template <class T>
typename RasterizerCache<T>::Surface* RasterizerCache<T>::FindCachedSurface(const SurfaceParams& params) {
    const auto id = FindMatch<MatchFlags::Exact>(params, ScaleMatch::Exact);
    return id ? &slot_surfaces[id] : nullptr;
}
#endif

template <class T>
typename T::Surface& RasterizerCache<T>::GetSurface(SurfaceId surface_id) {
    return slot_surfaces[surface_id];
}

template <class T>
typename T::Sampler& RasterizerCache<T>::GetSampler(SamplerId sampler_id) {
    return slot_samplers[sampler_id];
}

template <class T>
typename RasterizerCache<T>::TextureFilter RasterizerCache<T>::ResolveFilter(TextureFilter filter) {
    switch (Settings::values.texture_sampling.GetValue()) {
    case Settings::TextureSampling::NearestNeighbor:
        return TextureFilter::Nearest;
    case Settings::TextureSampling::Linear:
        return TextureFilter::Linear;
    default:
        return filter;
    }
}

template <class T>
typename T::Sampler& RasterizerCache<T>::GetSampler(
    const Pica::TexturingRegs::TextureConfig& config, std::optional<TextureFilter> filter_override) {

    const SamplerParams params = {
        .mag_filter = filter_override.value_or(ResolveFilter(config.mag_filter)),
        .min_filter = filter_override.value_or(ResolveFilter(config.min_filter)),
        .mip_filter = ResolveFilter(config.mip_filter),
        .wrap_s = config.wrap_s,
        .wrap_t = config.wrap_t,
        .border_color = config.border_color.raw,
        .lod_min = config.lod.min_level,
        .lod_max = config.lod.max_level,
        .lod_bias = config.lod.bias,
    };

    auto [it, is_new] = samplers.try_emplace(params);
    if (is_new) {
        it->second = slot_samplers.insert(runtime, params);
    }

    return slot_samplers[it->second];
}

template <class T>
void RasterizerCache<T>::CopySurface(Surface& src_surface, Surface& dst_surface,
                                     SurfaceInterval copy_interval) {
    MICROPROFILE_SCOPE(RasterizerCache_CopySurface);
    const PAddr copy_addr = copy_interval.lower();
    const SurfaceParams subrect_params = dst_surface.FromInterval(copy_interval);
    ASSERT(subrect_params.GetInterval() == copy_interval);

    if (src_surface.type == SurfaceType::Fill) {
        const TextureClear clear = {
            .texture_level = dst_surface.LevelOf(copy_addr),
            .texture_rect = dst_surface.GetScaledSubRect(subrect_params),
            .value = src_surface.MakeClearValue(copy_addr, dst_surface.pixel_format),
        };
        runtime.ClearTexture(dst_surface, clear);
        return;
    }

    const u32 src_scale = src_surface.res_scale;
    const u32 dst_scale = dst_surface.res_scale;
    if (src_scale > dst_scale) {
        dst_surface.ScaleUp(src_scale);
    }

    const auto src_rect = src_surface.GetScaledSubRect(subrect_params);
    const auto dst_rect = dst_surface.GetScaledSubRect(subrect_params);
    if (src_scale == dst_scale) {
        const TextureCopy copy = {
            .src_level = src_surface.LevelOf(copy_addr),
            .dst_level = dst_surface.LevelOf(copy_addr),
            .src_offset = {src_rect.left, src_rect.bottom},
            .dst_offset = {dst_rect.left, dst_rect.bottom},
            .extent = {src_rect.GetWidth(), src_rect.GetHeight()},
        };
        runtime.CopyTextures(src_surface, dst_surface, copy);
    } else {
        const TextureBlit blit = {
            .src_level = src_surface.LevelOf(copy_addr),
            .dst_level = dst_surface.LevelOf(copy_addr),
            .src_rect = src_rect,
            .dst_rect = dst_rect,
        };
        runtime.BlitTextures(src_surface, dst_surface, blit);
    }
}

template <class T>
SurfaceId RasterizerCache<T>::GetSurface(const SurfaceParams& params, ScaleMatch match_res_scale,
                                         bool load_if_create,
                                         const SurfaceFlagBits& create_initial_flags) {
    if (params.addr == 0 || params.height * params.width == 0) {
        return {};
    }
    // Use GetSurfaceSubRect instead
    ASSERT(params.width == params.stride);
    ASSERT(!params.is_tiled || (params.width % 8 == 0 && params.height % 8 == 0));

    // Check for an exact match in existing surfaces
    SurfaceId surface_id = FindMatch<MatchFlags::Exact>(params, match_res_scale);

    if (!surface_id) {
        surface_id = CreateSurface(params, create_initial_flags);
        RegisterSurface(surface_id);
    }

    if (load_if_create) {
        ValidateSurface(surface_id, params.addr, params.size);
    }

    return surface_id;
}

template <class T>
typename RasterizerCache<T>::SurfaceRect_Tuple RasterizerCache<T>::GetSurfaceSubRect(
    const SurfaceParams& params, ScaleMatch match_res_scale, bool load_if_create,
    const SurfaceFlagBits& create_initial_flags) {
    if (params.addr == 0 || params.height * params.width == 0) {
        return std::make_pair(SurfaceId{}, Common::Rectangle<u32>{});
    }

    // Attempt to find encompassing surface
    SurfaceId surface_id = FindMatch<MatchFlags::SubRect>(params, match_res_scale);

    // Check if FindMatch failed because of res scaling. If that's the case create a new surface
    // with the dimensions of the lower res_scale surface to suggest it should not be used again.
    if (!surface_id && match_res_scale != ScaleMatch::Ignore) {
        surface_id = FindMatch<MatchFlags::SubRect>(params, ScaleMatch::Ignore);
        if (surface_id) {
            SurfaceParams new_params = slot_surfaces[surface_id];
            new_params.res_scale = params.res_scale;

            surface_id = CreateSurface(new_params, create_initial_flags);
            RegisterSurface(surface_id);
        }
    }

    SurfaceParams aligned_params = params;
    if (params.is_tiled) {
        aligned_params.height = Common::AlignUp(params.height, 8);
        aligned_params.width = Common::AlignUp(params.width, 8);
        aligned_params.stride = Common::AlignUp(params.stride, 8);
        aligned_params.UpdateParams();
    }

    // No subrect found - create and return a new surface
    if (!surface_id) {
        SurfaceParams new_params = aligned_params;
        // Can't have gaps in a surface
        new_params.width = aligned_params.stride;
        new_params.UpdateParams();
        // GetSurface will create the new surface and possibly adjust res_scale if necessary
        surface_id = GetSurface(new_params, match_res_scale, load_if_create, create_initial_flags);
    } else if (load_if_create) {
        ValidateSurface(surface_id, aligned_params.addr, aligned_params.size);
    }

    return std::make_pair(surface_id, slot_surfaces[surface_id].GetScaledSubRect(params));
}

#ifdef ENABLE_MM3D_PRESENTATION
template <class T>
bool RasterizerCache<T>::IdentifyHudAtlas(Surface& surface, const Pica::TexturingRegs::FullTextureConfig& texture) {
    namespace Hud = MM3D::HudSampling;
    if (surface.hud_atlas_check_tick != surface.ModificationTick()) {
        // Never stall rendering to identify a GPU-authored surface from guest memory.
        if (dirty_regions.find(surface.GetInterval()) != dirty_regions.end()) return false;
        const auto ref = memory.GetPhysicalRef(surface.addr);
        if (surface.pixel_format != PixelFormatFromTextureFormat(texture.format)) return false;
        const u32 size = surface.BytesInPixels(surface.width * surface.height);
        if (!ref || ref.GetSize() < size) return false;
        const auto bytes = ref.template GetReadBytes<u8>(size);
        const std::uint64_t hash = Common::ComputeHash64(bytes.data(), bytes.size());
        surface.is_minigame_lettering_atlas = Hud::MinigameLettering(surface.width,surface.height,unsigned(texture.format),hash);
        surface.is_minimap_atlas = Hud::MatchesMinimap(surface.width, surface.height, unsigned(texture.format), hash);
        surface.is_hud_atlas = Hud::MatchesAtlas(surface.width, surface.height, unsigned(texture.format), hash);
        surface.hud_atlas_check_tick = surface.ModificationTick();
    }
    return true;
}

template <class T>
std::optional<typename RasterizerCache<T>::TextureFilter> RasterizerCache<T>::GetHudFilter(
    Surface& surface, const Pica::TexturingRegs::FullTextureConfig& texture, u32 unit,
    Pica::ShaderSetup& shader, bool* lettering) {
    namespace Hud = MM3D::HudSampling;
    const auto mode = Hud::active.load(std::memory_order_relaxed);
    const bool check_lettering = lettering && unit == 0 && Hud::MinigameLettering(
        texture.config.width,texture.config.height,unsigned(texture.format));
    if (mode == Hud::Mode::GameDefault && !check_lettering) return {};
    namespace Menu = MM3D::NativeMenuRate;
    const auto page = Menu::scene.load(std::memory_order_relaxed);
    const bool pause = Menu::PauseLayout(page);
    const bool full_layout = pause || page == Menu::Scene::Notebook;
    const bool menu_layout = full_layout || page == Menu::Scene::FileSelect;
    const bool day_card = Hud::DayCardShape(surface.width, surface.height, unsigned(texture.format));
    const bool dialogue = Hud::DialogueShape(surface.width, surface.height, unsigned(texture.format));
    const bool minimap = unit == 0 && Hud::MatchesMinimap(surface.width, surface.height, unsigned(texture.format));
    if ((!full_layout && unit != 0 && (menu_layout || !dialogue)) ||
        (!menu_layout && !minimap && !Hud::MatchesAtlas(texture.config.width, texture.config.height, unsigned(texture.format))) ||
        texture.config.type != Pica::TexturingRegs::TextureConfig::TextureType::Texture2D ||
        surface.addr != texture.config.GetPhysicalAddress() ||
        surface.width != texture.config.width || surface.height != texture.config.height) return {};
    const bool layout_shader = shader.GetProgramCodeHash() == 0x9b343fea686d98e0ULL &&
                               shader.GetSwizzleDataHash() == 0xac22b79e29209c01ULL;
    if (!layout_shader && !day_card && !minimap) return {};

    const auto filter = mode == Hud::Mode::Linear ? TextureFilter::Linear : TextureFilter::Nearest;
    if (menu_layout && layout_shader && !check_lettering) {
        if (page == Menu::Scene::FileSelect && surface.width == 512 && surface.height == 256 &&
            texture.format == Pica::TexturingRegs::TextureFormat::RGBA8) {
            // Use the artwork resolution before any HD text is composited.
            Hud::file_art_height.store(surface.RealExtent(false).height, std::memory_order_relaxed);
        }
        // Pause panels, tab cards, button glyphs and localized banner lettering
        // share the layout shader. Font materials can sample secondary units.
        // The 512x256 RGB565 pause/photo capture holds the rendered scene.
        if (full_layout && texture.format == Pica::TexturingRegs::TextureFormat::RGB565 &&
            surface.width == 512 && surface.height == 256) return {};
        return filter;
    }

    if (!IdentifyHudAtlas(surface, texture)) return {};
    if (check_lettering) *lettering = surface.is_minigame_lettering_atlas;
    if (mode == Hud::Mode::GameDefault) return {};
    if ((menu_layout && layout_shader) || (minimap && surface.is_minimap_atlas) || ((layout_shader || day_card) && surface.is_hud_atlas))
        return filter;
    return {};
}

template <class T>
typename T::Surface* RasterizerCache<T>::GetOcarinaVignette(
    const Pica::TexturingRegs::FullTextureConfig& texture, u32 unit, Pica::ShaderSetup& shader) {
    using namespace MM3D::OcarinaVignette;
    if (unit != 0 || texture.config.width != 32 || texture.config.height != 32 ||
        texture.format != Pica::TexturingRegs::TextureFormat::RGBA4 ||
        texture.config.type != Pica::TexturingRegs::TextureConfig::TextureType::Texture2D ||
        regs.pipeline.num_vertices != 6 || shader.GetProgramCodeHash() != 0x9b343fea686d98e0ULL ||
        shader.GetSwizzleDataHash() != 0xac22b79e29209c01ULL) return nullptr;
    const auto& rows = shader.uniforms.f;
    const float row = rows[10].z.ToFloat32();
    if (!(row >= 0 && row < 95 && row == std::floor(row))) return nullptr;
    const auto& u = rows[unsigned(row)];
    const auto& v = rows[unsigned(row)+1];
    const std::array uv{u.y.ToFloat32(),v.y.ToFloat32(),u.w.ToFloat32(),v.z.ToFloat32()};
    if (uv != UV && uv != LeftUV) return nullptr;
    if (!ocarina_vignette) {
        SurfaceParams params{};
        params.width = params.stride = 256;
        params.height = 128;
        params.pixel_format = PixelFormat::IA4; // RGBA8 host upload on GL and Vulkan.
        params.UpdateParams();
        const u32 size = params.width * params.height * 4;
        auto staging = runtime.FindStaging(size,true);
        for (u32 y=0; y<params.height; ++y) {
            auto* dst = staging.mapped.data() + (params.height-1-y)*params.width*4;
            for (u32 x=0; x<params.width; ++x, dst+=4) {
                dst[0]=dst[1]=dst[2]=0;
                dst[3]=u8(std::lround(255*Alpha((x+.5f)/params.width,(y+.5f)/params.height)));
            }
        }
        ocarina_vignette = std::make_unique<Surface>(runtime,params);
        ocarina_vignette->Upload({staging.offset,size,params.GetRect(),0},staging);
    }
    return ocarina_vignette.get();
}

template <class T>
int RasterizerCache<T>::IdentifyHudMapOrPhoto(Surface& source) {
    if (source.font_check_tick != source.ModificationTick()) {
        if (dirty_regions.find(source.GetInterval()) != dirty_regions.end()) return -1;
        const auto ref = memory.GetPhysicalRef(source.addr);
        const u32 size = source.BytesInPixels(source.width * source.height);
        if (!ref || ref.GetSize() < size) return -1;
        source.font_page = MM3D::CounterFont::IdentifyHudMapOrPhoto(ref.template GetReadBytes<u8>(size));
        source.font_check_tick = source.ModificationTick();
    }
    return source.font_page;
}

template <class T>
typename T::Surface* RasterizerCache<T>::GetHDCounterSurface(
    Surface& source, const Pica::TexturingRegs::FullTextureConfig& texture,
    Pica::ShaderSetup& shader, u32 unit, bool linear) {
    namespace Counter = MM3D::CounterFont;
    namespace Font = MM3D::HDFont;
    using Format = Pica::TexturingRegs::TextureFormat;
    if (source.pixel_format != PixelFormatFromTextureFormat(texture.format)) return nullptr;
    const bool native_translation = MM3D::FanText::Current() && !Font::enabled.load();
    const unsigned types = native_translation ? Font::FileLabels | Font::ActionLabels |
        Font::MenuTitles | Font::MenuDays | Font::WorldMap | Font::MinigameLettering | Font::NoPicture
        : Font::types.load(std::memory_order_relaxed);
    Counter::Sheet sheet;
    if (MM3D::HudSampling::MinigameLettering(source.width, source.height, unsigned(texture.format))) {
        if (!(types & Font::MinigameLettering)) return nullptr;
        sheet = source.width == 128 ? Counter::Sheet::Countdown : Counter::Sheet::Perfect;
    } else if (texture.format == Format::IA4 && source.width == 128 && source.height == 128) {
        sheet = Counter::Sheet::Numbers;
    } else if (texture.format == Format::ETC1A4 && source.width == 256 && source.height == 128) {
        if (MM3D::NativeMenuRate::scene.load(std::memory_order_relaxed) != MM3D::NativeMenuRate::Scene::PressStart)
            return nullptr;
        sheet = Counter::Sheet::PressStart;
    } else if (texture.format == Format::RGBA4 && source.width == 256 && source.height == 128) {
        sheet = Counter::Sheet::Pictogram;
    } else if (texture.format == Format::ETC1A4 && source.width == 128 && source.height == 32) {
        sheet = Counter::Sheet::MenuDay; // The entire verified strip is the three header ordinals.
    } else if (texture.format == Format::ETC1A4 && source.width == 512 && source.height == 128) {
        sheet = Counter::Sheet::MenuTitle;
    } else if (texture.format == Format::ETC1A4 && source.width == 512 && source.height == 256) {
        // The map samples its label atlas through both model and layout draws.
        // Identify the tiled pixels once per modification before testing HUD UVs.
        if (IdentifyHudMapOrPhoto(source) < 0) return nullptr;
        if (source.font_page >= Counter::NoPictureFirst) sheet = Counter::Sheet::NoPicture;
        else sheet = source.font_page >= Counter::WorldMapFirst ? Counter::Sheet::WorldMap : Counter::Sheet::HudClock;
    } else {
        if (MM3D::NativeMenuRate::scene.load(std::memory_order_relaxed) !=
            MM3D::NativeMenuRate::Scene::FileSelect) return nullptr;
        if (texture.format == Format::RGB5A1 && source.width == 128 && source.height == 128)
            sheet = Counter::Sheet::Timestamp;
        else if (texture.format == Format::RGBA8 && source.width == 512 && source.height == 256)
            sheet = Counter::Sheet::FileDetails;
        else return nullptr;
    }
    using Sheet = Counter::Sheet;
    if ((sheet == Sheet::Timestamp && !(types & Font::Timestamp)) ||
        (sheet == Sheet::MenuDay && !(types & Font::MenuDays)) ||
        (sheet == Sheet::MenuTitle && !(types & Font::MenuTitles)) ||
        (sheet == Sheet::NoPicture && !(types & Font::NoPicture)) ||
        (sheet == Sheet::WorldMap && !(types & Font::WorldMap))) return nullptr;
    if (sheet != Counter::Sheet::WorldMap &&
        (unit != 0 || shader.GetProgramCodeHash() != 0x9b343fea686d98e0ULL ||
         shader.GetSwizzleDataHash() != 0xac22b79e29209c01ULL)) return nullptr;
    // The banner and regular counters share NumAll. The banner has its own
    // 12x24 digit and 8x20 separator UVs. Keep separate cached pages so that
    // another draw from the same source still gets its normal counter style.
    const bool swap_glyphs = sheet == Counter::Sheet::Pictogram &&
        MM3D::ControlSwap::game_active && MM3D::ControlSwap::shoulders;
    bool native_glyph_page = false;
    const bool numbers = sheet == Counter::Sheet::Numbers;
    const bool hud = sheet == Counter::Sheet::HudClock;
    if (native_translation && (numbers || sheet==Sheet::Timestamp)) return nullptr;
    const bool hd_clock = !native_translation && hud && Counter::hd_hud_clock.load(std::memory_order_relaxed);
    const bool prompt_digits = (types & Font::PromptNumbers) && Font::enabled.load();
    // NumAll's item digit strip is used for the Fishing Hole Pass on Gear and ammo elsewhere.
    const bool gear = MM3D::NativeMenuRate::scene.load(std::memory_order_relaxed) == MM3D::NativeMenuRate::Scene::Gear;
    const bool ammo = numbers && (gear ? Counter::fishing_pass_enabled : Counter::ammo_enabled).load(std::memory_order_relaxed);
    bool samples_hud_number = false;
    bool menu_clock = false;
    if (numbers || sheet == Counter::Sheet::FileDetails || sheet == Counter::Sheet::Pictogram ||
        sheet == Counter::Sheet::HudClock || sheet == Counter::Sheet::MenuTitle || sheet == Sheet::NoPicture) {
        const auto matches = numbers ? Counter::MenuClockCell :
            sheet == Sheet::NoPicture ? +[](float x,float y,float w,float h) {
                return Counter::SamplesCell(Counter::NoPictureLabel,x,y,w,h);
            } : sheet == Counter::Sheet::MenuTitle ? Counter::MenuTitleCell :
            hud ? Counter::ActionPromptCell :
            sheet == Counter::Sheet::Pictogram ? Counter::PictogramDigit : Counter::FileDetailCounter;
        const auto count = u32(regs.pipeline.num_vertices);
        bool found = false;
        bool overlaps_clock = false;
        bool samples_ammo = false, samples_counter = false;
        bool unknown_uv = count == 0 || count > 16*6 || count%6 != 0;
        const auto& rows = shader.uniforms.f;
        if (count <= 16*6 && count%6 == 0) {
            for (unsigned q=0; q<count/6; ++q) {
                const float row = rows[10+q*4].z.ToFloat32();
                if (!(row >= 0 && row < 95) || row != std::floor(row)) {
                    overlaps_clock = true;
                    unknown_uv = true;
                    continue;
                }
                const auto& u = rows[unsigned(row)];
                const auto& v = rows[unsigned(row)+1];
                const float x=u.y.ToFloat32()*source.width, y=v.y.ToFloat32()*source.height;
                const float w=u.w.ToFloat32()*source.width, h=v.z.ToFloat32()*source.height;
                if (numbers) {
                    const bool event_separator = Counter::SamplesCell(Counter::EventPeriod,x,y,w,h) ||
                                                 Counter::SamplesCell(Counter::EventComma,x,y,w,h);
                    samples_ammo |= !event_separator && std::min(y,y+h) < 12 && std::max(y,y+h) > 0;
                    samples_counter |= event_separator;
                    samples_counter |= std::min(y,y+h) < 72 && std::max(y,y+h) > 30;
                }
                if (hud && (((types & Font::ActionNumbers) && Counter::ActionDigitCell(x,y,w,h)) || (hd_clock && Counter::HudClockCell(x,y,w,h))))
                    samples_hud_number = true;
                if (hud && (types & Font::WorldMap) && Counter::SamplesCell(Counter::NoMapLabel,x,y,w,h))
                    found = true;
                bool eligible = true;
                if (hud) eligible = types & Font::ActionLabels;
                if (sheet == Sheet::FileDetails) {
                    const bool label = Counter::FileDetailLabel(x,y,w,h);
                    eligible = types & (label ? Font::FileLabels : Font::FileNumbers);
                }
                if (sheet == Sheet::Pictogram) {
                    eligible = prompt_digits;
                    if ((native_translation || Font::enabled.load()) && (types & Font::MenuDays) && (Counter::SamplesCell({0,96,192,16},x,y,w,h) ||
                                                    Counter::SamplesCell({0,112,192,16},x,y,w,h)))
                        found = true;
                }
                if (eligible && matches(x,y,w,h)) found = true;
                else if (numbers && std::min(y,y+h)<72 && std::max(y,y+h)>50)
                    overlaps_clock = true;
            }
        }
        // Custom text priority applies to the artwork, not the control mapping.
        native_glyph_page = swap_glyphs && (!found || (source.IsCustom() && Font::custom_overrides.load()));
        if (!numbers && !found && !samples_hud_number && !swap_glyphs) return nullptr;
        menu_clock = numbers && found && !overlaps_clock;
        if (menu_clock && !(types & Font::MenuClock)) return nullptr;
        // NumAll can also arrive in an unclassified batch during transitions.
        // Its generated page preserves all disabled banks and native gaps.
        if (unknown_uv && !source.IsCustom()) samples_ammo = samples_counter = true;
        if (numbers && !menu_clock && !(samples_ammo && ammo) &&
            !(samples_counter && (types & Font::Counters))) return nullptr;
    }
    const auto cached_page = [&]() -> auto& {
        if (native_glyph_page) return swapped_prompt_pages[source.font_page - Counter::PictogramFirst];
        return menu_clock ? menu_clock_pages[linear] : counter_pages[linear][source.font_page];
    };
    const int border = Counter::BorderRadius(sheet);
    const bool changed = source.font_check_tick != source.ModificationTick();
    if (!changed && source.font_page < 0) return nullptr;
    const auto native_prompt_sheet = [&] {
        return hud && !samples_hud_number && source.font_page == Counter::NativeHud;
    };
    if (!changed && native_prompt_sheet()) return nullptr;
    const int glow_percent = sheet == Sheet::PressStart ? Counter::press_glow_percent.load(std::memory_order_relaxed) : 100;
    const unsigned revision = (sheet == Sheet::PressStart ? unsigned(glow_percent) : numbers ? types & Font::Counters :
        sheet == Sheet::Pictogram ? types & (Font::MenuDays | Font::PromptNumbers) :
        hud ? types & (Font::ActionLabels | Font::ActionNumbers | Font::WorldMap) :
        sheet == Sheet::FileDetails ? types & (Font::FileLabels | Font::FileNumbers) : 0u) << 3 |
        (unsigned(ammo) << 2) | (unsigned(swap_glyphs) << 1) | unsigned(hd_clock);
    const float scale = (native_glyph_page || native_translation) ? 1.f : MM3D::HDFont::text_scale.load(std::memory_order_relaxed);
    const bool custom_glyph_page = native_glyph_page && source.IsCustom();
    const auto needs_upload = [&](const CounterPage& page) {
        if (custom_glyph_page) return false; // Use the verified pack directly on the GPU.
        return !page.surface || page.surface->width != source.width * scale || page.ink_revision != revision ||
               (page.border_radius != border && ((numbers && !(types & Font::Counters)) ||
                (sheet == Sheet::FileDetails && !(types & Font::FileNumbers)) ||
                (sheet == Sheet::Pictogram && !prompt_digits)));
    };
    if (changed || needs_upload(cached_page())) {
        if (dirty_regions.find(source.GetInterval()) != dirty_regions.end()) return nullptr;
        const auto ref = memory.GetPhysicalRef(source.addr);
        const u32 size = source.BytesInPixels(source.width * source.height);
        if (!ref || ref.GetSize() < size) return nullptr;
        const auto bytes = ref.template GetReadBytes<u8>(size);
        if (changed) {
            source.font_page = Counter::Identify(sheet, bytes);
            source.font_check_tick = source.ModificationTick();
        }
        if (source.font_page < 0 || native_prompt_sheet()) return nullptr;
        auto& page = cached_page();
        if (needs_upload(page)) {
            SurfaceParams params{};
            params.width = params.stride = source.width * scale;
            params.height = source.height * scale;
            // IA4 uses a host RGBA8 upload on both OpenGL and Vulkan.
            params.pixel_format = PixelFormat::IA4;
            params.UpdateParams();
            const u32 size = params.width * params.height * 4;
            const auto staging = runtime.FindStaging(size, true);
            if (!Counter::MakeImage(sheet, bytes, linear, staging.mapped.first(size), border,
                                    ammo, menu_clock, hd_clock, scale, swap_glyphs, native_glyph_page, types, glow_percent)) return nullptr;
            if (const auto* atlas = FindButtonAtlas(source)) {
                ControllerButtons::Paint(
                    *atlas, CustomTexManager::PadFamily(),
                    static_cast<float>(params.width) / atlas->width,
                    static_cast<float>(params.height) / atlas->height, 4,
                    [&](int x, int y) -> u8* {
                        if (x < 0 || y < 0 || x >= static_cast<int>(params.width) ||
                            y >= static_cast<int>(params.height)) {
                            return nullptr;
                        }
                        return staging.mapped.data() +
                               ((params.height - 1 - y) * params.width + x) * 4;
                    });
            }
            if (!page.surface || page.surface->width != params.width)
                page.surface = std::make_unique<Surface>(runtime, params);
            page.surface->Upload({staging.offset, size, params.GetRect(), 0}, staging);
            page.hud_material = nullptr;
            page.ink_revision = revision;
            page.border_radius = border;
        }
    }

    auto& page = cached_page();
    if (custom_glyph_page) {
        const auto pack = source.RealExtent();
        if (!page.packed_hud || page.packed_hud->width != pack.width || page.packed_hud->height != pack.height) {
            SurfaceParams params{};
            params.width = params.stride = pack.width;
            params.height = pack.height;
            params.pixel_format = PixelFormat::RGBA8;
            params.UpdateParams();
            page.packed_hud = std::make_unique<Surface>(runtime, params);
            page.hud_material = nullptr;
        }
        if (changed || page.hud_material != source.material) {
            if (!BlitSwappedPictogram(runtime, source, *page.packed_hud)) return nullptr;
            page.hud_material = source.material;
        }
        return page.packed_hud.get();
    }
    if (!native_glyph_page && page.border_radius != border) {
        // Update only fully painted strips. Native artwork occupies the gaps.
        constexpr std::array number_regions{Counter::CounterDigits, Counter::EventPeriod, Counter::EventComma, Counter::ItemDigits};
        constexpr std::array detail_regions{Counter::MaskSuffix, Counter::SlotBadges};
        std::span<const Counter::Region> regions = detail_regions;
        if (sheet == Counter::Sheet::Numbers)
            regions = std::span(number_regions).first(ammo ? number_regions.size() : number_regions.size()-1);
        else if (sheet == Counter::Sheet::Pictogram)
            regions = std::span(&Counter::PictogramDigits, 1);
        for(const auto& region : regions) {
            using MM3D::HDFont::PixelBoundary;
            const Common::Rectangle<u32> rect{PixelBoundary(region.x, scale),
                page.surface->height - PixelBoundary(region.y, scale),
                PixelBoundary(region.x + region.width, scale),
                page.surface->height - PixelBoundary(region.y + region.height, scale)};
            const u32 size = rect.GetWidth() * rect.GetHeight() * 4;
            const auto staging = runtime.FindStaging(size, true);
            if (!Counter::PaintArtwork(sheet, region, border, staging.mapped.first(size), ammo, menu_clock, scale, types)) return nullptr;
            page.surface->Upload({staging.offset, size, rect, 0}, staging);
        }
        // A partial repaint also invalidates the digits copied onto pack artwork.
        page.hud_material = nullptr;
        page.border_radius = border;
    }
    if (source.IsCustom() && (hud || sheet == Sheet::WorldMap || sheet == Sheet::FileDetails ||
                              sheet == Sheet::MenuTitle || sheet == Sheet::Pictogram)) {
        if (page.hud_material != source.material) {
            const auto pack = source.RealExtent();
            SurfaceParams params{};
            params.width = params.stride = std::max(pack.width, page.surface->width);
            params.height = std::max(pack.height, page.surface->height);
            params.pixel_format = PixelFormat::RGBA8;
            params.UpdateParams();
            if (!page.packed_hud || page.packed_hud->width != params.width ||
                page.packed_hud->height != params.height)
                page.packed_hud = std::make_unique<Surface>(runtime, params);
            if (swap_glyphs) {
                if (!BlitSwappedPictogram(runtime, source, *page.packed_hud, linear)) return nullptr;
            } else {
                runtime.BlitSampledColor(source, *page.packed_hud,
                    {.src_rect = {0, pack.height, pack.width, 0}, .dst_rect = params.GetRect()}, linear);
            }
            const auto rect = [&source](Counter::Region region, const Surface& surface) {
                const float sx = float(surface.width) / source.width;
                const float sy = float(surface.height) / source.height;
                using Font::PixelBoundary;
                return Common::Rectangle<u32>{
                    PixelBoundary(region.x, sx), surface.height - PixelBoundary(region.y, sy),
                    PixelBoundary(region.x + region.width, sx),
                    surface.height - PixelBoundary(region.y + region.height, sy)};
            };
            Counter::ForEachHudTextRegion(source.font_page, types, hd_clock, [&](Counter::Region region) {
                runtime.BlitSampledColor(*page.surface, *page.packed_hud,
                    {.src_rect = rect(region, *page.surface), .dst_rect = rect(region, *page.packed_hud)}, linear);
            });
            page.hud_material = source.material;
        }
        return page.packed_hud.get();
    }
    return page.surface.get();
}

template <class T>
typename T::Surface* RasterizerCache<T>::GetDawnCardSurface(Surface& source) {
    namespace Dawn = MM3D::DawnCards;
    namespace Fan = MM3D::FanText;
    namespace Font = MM3D::HDFont;
    const bool boss=source.width==512 || source.pixel_format==PixelFormat::ETC1A4;
    const float setting = Font::text_scale.load(std::memory_order_relaxed);
    const bool hd = Font::enabled.load(std::memory_order_relaxed);
    const float scale = boss ? Fan::BossScale(hd, Font::types.load(std::memory_order_relaxed) & Font::BossTitles, setting) :
        Fan::HasArtwork() ? Fan::Scale(hd,setting) : Dawn::Scale*setting/Font::Scale;
    if (!scale) return nullptr;
    if (source.font_check_tick != source.ModificationTick()) {
        if (dirty_regions.find(source.GetInterval()) != dirty_regions.end()) return nullptr;
        const auto ref = memory.GetPhysicalRef(source.addr);
        const u32 size = source.BytesInPixels(source.width*source.height);
        if (!ref || ref.GetSize()<size) return nullptr;
        const auto bytes = ref.template GetReadBytes<u8>(size);
        const auto hash=Common::ComputeHash64(bytes.data(),bytes.size());
        if (boss) {
            const auto index=Fan::Boss(hash);
            source.font_page=index<0 ? -1 : 100+index;
        } else {
            source.font_page = Fan::Japanese() ? Fan::JapaneseDawn(hash, source.height)
                                               : Dawn::Identify(hash, source.height);
        }
        source.font_check_tick = source.ModificationTick();
    }
    if (source.font_page<0) return nullptr;
    const auto revision = Dawn::revision.load();
    if (!boss && !Dawn::Current().enabled && !Fan::Current()) return nullptr;
    auto& page = dawn_pages[source.font_page];
    if (page.revision==revision && page.surface && page.surface->width==source.width*scale)
        return page.surface.get();
    const auto options = Dawn::Current();
    SurfaceParams params{};
    params.width=params.stride=source.width*scale;
    params.height=source.height*scale;
    params.pixel_format=PixelFormat::IA4; // RGBA8 upload on both host backends.
    params.UpdateParams();
    const u32 size=params.width*params.height*4;
    const auto staging=runtime.FindStaging(size,true);
    if (boss || Fan::HasArtwork()) {
        auto pixels=staging.mapped.first(size);
        if (!(boss ? Fan::PaintBoss(source.font_page-100,pixels,scale)
                   : Fan::PaintDawn(source.font_page%7,pixels,scale))) return nullptr;
    } else if (!Dawn::Render(source.font_page,options,staging.mapped.first(size),int(scale))) return nullptr;
    if (!page.surface || page.surface->width != params.width) page.surface=std::make_unique<Surface>(runtime,params);
    page.surface->Upload({staging.offset,size,params.GetRect(),0},staging);
    page.revision=revision;
    return page.surface.get();
}

template <class T>
typename T::Surface* RasterizerCache<T>::GetHDFontSurface(
    Surface& source, const Pica::TexturingRegs::FullTextureConfig& texture,
    u32 unit, Pica::ShaderSetup& shader, std::optional<TextureFilter> filter) {
    namespace Font = MM3D::HDFont;
    using Format = Pica::TexturingRegs::TextureFormat;
    const bool intensity = texture.format == Format::I4;
    const bool swap_pictogram = MM3D::ControlSwap::game_active && MM3D::ControlSwap::shoulders &&
        texture.format == Format::RGBA4 && source.width == 256 && source.height == 128;
    const bool title_prompt = texture.format == Format::ETC1A4 && source.width == 256 && source.height == 128 &&
        MM3D::NativeMenuRate::scene.load(std::memory_order_relaxed) == MM3D::NativeMenuRate::Scene::PressStart;
    if ((!Font::enabled.load(std::memory_order_relaxed) && !swap_pictogram && !title_prompt && !MM3D::FanText::Current()) ||
        texture.config.type != Pica::TexturingRegs::TextureConfig::TextureType::Texture2D ||
        source.addr != texture.config.GetPhysicalAddress() ||
        source.width != texture.config.width || source.height != texture.config.height ||
        source.levels != 1) return nullptr;
    if (!swap_pictogram && source.IsCustom() && Font::custom_overrides.load(std::memory_order_relaxed)) {
        if (texture.format == Format::A4 && (source.width == Font::Width || source.width == Font::JapaneseBody.width)) {
            const void* address = memory.GetPhysicalPointer(source.addr);
            for (auto& entry : Font::outline_sources) {
                if (entry.load(std::memory_order_relaxed) == address) entry.store(nullptr, std::memory_order_relaxed);
            }
        }
        return nullptr;
    }
    if (!intensity && texture.format != Format::A4) {
        const bool boss = texture.format==Format::ETC1A4 &&
            (source.width==256 || source.width==512) && source.height==64;
        // The Perfect! sheet shares the dimensions and format of a boss card.
        // Classify it before either cache assigns a different meaning to font_page.
        if (boss && source.width==256) {
            if (!IdentifyHudAtlas(source,texture)) return nullptr;
            if (!source.is_minigame_lettering_atlas)
                return unit==0 ? GetDawnCardSurface(source) : nullptr;
        } else if (unit == 0 && (boss || MM3D::HudSampling::DayCardShape(source.width,source.height,unsigned(texture.format))) &&
                   source.pixel_format==PixelFormatFromTextureFormat(texture.format)) {
            return GetDawnCardSurface(source);
        }
        return GetHDCounterSurface(source, texture, shader, unit,
            filter.value_or(texture.config.mag_filter.Value()) == TextureFilter::Linear);
    }
    const bool japanese_body = source.width == 1024 && MM3D::FanText::Japanese() &&
        (source.height == 128 || source.height == 256 || source.height == 1024);
    const bool standard = source.width == Font::Width && (source.height == 256 || source.height == 128);
    if ((!standard && !japanese_body) ||
        source.pixel_format != PixelFormatFromTextureFormat(texture.format)) return nullptr;

    using MenuScene=MM3D::NativeMenuRate::Scene;
    const auto scene=MM3D::NativeMenuRate::scene.load(std::memory_order_relaxed);
    const bool outline_page=!intensity && unit==0 && Font::smooth_file_names.load(std::memory_order_relaxed) &&
        (scene==MenuScene::FileSelect || scene==MenuScene::Items || scene==MenuScene::Masks || scene==MenuScene::Map);
    const bool basic = Font::types.load(std::memory_order_relaxed) & Font::Basic;
    if (!basic && !outline_page) return nullptr;
    const bool changed=source.font_check_tick != source.ModificationTick();
    const float scale = MM3D::FanText::Scale(Font::enabled.load(),Font::text_scale.load(std::memory_order_relaxed));
    const auto needs_image = [&](int page) {
        const auto& image = font_pages[intensity][page];
        return basic && (!image || image->width != source.width * scale);
    };
    const unsigned outline_width = source.width * Font::OutlineScale * scale / Font::Scale;
    const auto needs_outline = [&](int page) {
        if (unsigned(page) >= Font::FontPages) return false;
        const auto& image = file_name_pages[page];
        return outline_page && (!image || image->width != outline_width);
    };
    if (changed || (source.font_page >= 0 && (needs_image(source.font_page) || needs_outline(source.font_page)))) {
        if (changed) source.font_page = -1;
        // A GPU-authored surface can have stale CPU bytes. Never stall the GPU
        // or select replacement lettering from those bytes.
        if (dirty_regions.find(source.GetInterval()) != dirty_regions.end()) return nullptr;
        const auto ref = memory.GetPhysicalRef(source.addr);
        const u32 size = source.width * source.height / 2;
        if (!ref || ref.GetSize() < size) return nullptr;
        const auto bytes = ref.template GetReadBytes<u8>(size);
        const int page = changed ? Font::Identify(bytes, source.width) : source.font_page;
        if (page >= 0) {
            auto& image = font_pages[intensity][page];
            const bool make_outline=needs_outline(page);
            const bool make_image = needs_image(page);
            const auto alpha = make_image ? Font::MakeAlpha(page, bytes, scale) : std::vector<u8>{};
            if (make_image && alpha.empty()) return nullptr;
            if (make_outline) {
                SurfaceParams params{};
                params.width=params.stride=outline_width;
                params.height=source.height*Font::OutlineScale*scale/Font::Scale;
                params.pixel_format=PixelFormat::IA4; // Host RGBA8 on GL and Vulkan.
                params.UpdateParams();
                const u32 size=params.width*params.height*4;
                const auto staging=runtime.FindStaging(size,true);
                // Build the stroke at full detail before reducing its coverage.
                const bool reuse_alpha = make_image && scale == Font::Scale;
                const auto outline_alpha = reuse_alpha ? std::vector<u8>{} : Font::MakeAlpha(page, bytes);
                const auto& face = reuse_alpha ? alpha : outline_alpha;
                if (!Font::MakeNameOutline(page,face,staging.mapped.first(size),scale)) return nullptr;
                auto surface=std::make_unique<Surface>(runtime,params);
                surface->Upload({staging.offset,size,params.GetRect(),0},staging);
                file_name_pages[page]=std::move(surface);
            }
            if (make_image) {
                SurfaceParams params{};
                params.width = params.stride = source.width * scale;
                params.height = source.height * scale;
                params.pixel_format = source.pixel_format;
                params.UpdateParams();
                auto surface = std::make_unique<Surface>(runtime, params);
                const auto staging = runtime.FindStaging(u32(alpha.size() * 4), true);
                for (u32 y = 0; y < params.height; ++y) {
                    // Match the bottom-up host buffer produced by MortonCopy.
                    auto* row = staging.mapped.data() + (params.height - y - 1) * params.width * 4;
                    for (u32 x = 0; x < params.width; ++x) {
                        const u8 value = alpha[y * params.width + x];
                        row[0] = row[1] = row[2] = intensity ? value : 0;
                        row[3] = intensity ? 255 : value;
                        row += 4;
                    }
                }
                surface->Upload({staging.offset, staging.size, params.GetRect(), 0}, staging);
                image = std::move(surface);
                LOG_INFO(Render, "Loaded HD RocknRoll One font page {} ({}x{})", page, params.width, params.height);
            }
        }
        source.font_page = page;
        source.font_check_tick = source.ModificationTick();
    }
    if (!intensity && unit==0 && unsigned(source.font_page)<Font::FontPages && file_name_pages[source.font_page]) {
        if (outline_page) Font::outline_sources[source.font_page].store(memory.GetPhysicalPointer(source.addr),
                                                      std::memory_order_relaxed);
        const auto& stage=regs.texturing.tev_stage1;
        // Outlined lettering asks the guest glyph emitter for its full-color
        // material (13). Ordinary A4 lettering uses texture alpha (material 12).
        if (stage.sources_raw==0x0e3f0e3f && stage.ops_raw==0x10001 && !stage.modifiers_raw &&
            shader.GetProgramCodeHash()==0x9b343fea686d98e0ULL) {
            // Outlined glyphs request mirrored cells. The padded atlas mirrors
            // each cell back, retaining the original character orientation.
            const auto& rows=shader.uniforms.f;
            const float row=rows[10].z.ToFloat32();
            if (row>=0 && row<95 && row==std::floor(row) && rows[unsigned(row)].w.ToFloat32()==-Font::Layout(source.font_page).CellU())
                return file_name_pages[source.font_page].get();
        }
    }
    return basic && source.font_page >= 0 ? font_pages[intensity][source.font_page].get() : nullptr;
}
#endif

template <class T>
typename T::Surface& RasterizerCache<T>::GetTextureSurface(
    const Pica::TexturingRegs::FullTextureConfig& config) {
    const auto info = Pica::Texture::TextureInfo::FromPicaRegister(config.config, config.format);
    const u32 max_level = MipLevels(info.width, info.height, config.config.lod.max_level) - 1;
    const SurfaceId surface_id = GetTextureSurface(info, max_level);
    return slot_surfaces[surface_id];
}

template <class T>
SurfaceId RasterizerCache<T>::GetTextureSurface(const Pica::Texture::TextureInfo& info,
                                                u32 max_level) {
    if (info.physical_address == 0) [[unlikely]] {
        // Can occur when texture addr is null or its memory is unmapped/invalid
        // HACK: In this case, the correct behaviour for the PICA is to use the last
        // rendered colour. But because this would be impractical to implement, the
        // next best alternative is to use a clear texture, essentially skipping
        // the geometry in question.
        // For example: a bug in Pokemon X/Y causes NULL-texture squares to be drawn
        // on the male character's face, which in the OpenGL default appear black.
        return NULL_SURFACE_ID;
    }

    SurfaceParams params;
    params.addr = info.physical_address;
    params.width = info.width;
    params.height = info.height;
    params.levels = max_level + 1;
    params.is_tiled = true;
    params.pixel_format = PixelFormatFromTextureFormat(info.format);
    params.res_scale = filter != Settings::TextureFilter::NoFilter ? resolution_scale_factor : 1;
    SurfaceFlagBits initial_flags{};
    if (info.is_shadow_source) {
        initial_flags |= SurfaceFlagBits::ShadowSource;
    }
    params.UpdateParams();

    const u32 min_width = info.width >> max_level;
    const u32 min_height = info.height >> max_level;
    if (min_width % 8 != 0 || min_height % 8 != 0) {
        if (min_width % 4 != 0 || min_height % 4 != 0) {
            LOG_CRITICAL(HW_GPU, "Texture size ({}x{}) is not multiple of 4", min_width,
                         min_height);
            return NULL_SURFACE_ID;
        }
        const auto [src_surface_id, rect] =
            GetSurfaceSubRect(params, ScaleMatch::Ignore, true, initial_flags);
        params.res_scale = slot_surfaces[src_surface_id].res_scale;
        SurfaceId tmp_surface_id = CreateSurface(params, initial_flags);
        Surface& src_surface = slot_surfaces[src_surface_id];
        Surface& tmp_surface = slot_surfaces[tmp_surface_id];
        sentenced.emplace_back(tmp_surface_id, runtime.GetResourceTick());

        const TextureBlit blit = {
            .src_level = src_surface.LevelOf(params.addr),
            .dst_level = 0,
            .src_rect = rect,
            .dst_rect = tmp_surface.GetScaledRect(),
        };
        runtime.BlitTextures(src_surface, tmp_surface, blit);
        return tmp_surface_id;
    }
    if (info.width != (min_width << max_level) || info.height != (min_height << max_level)) {
        LOG_CRITICAL(HW_GPU, "Texture size ({}x{}) does not support required mipmap level ({})",
                     params.width, params.height, max_level);
        return NULL_SURFACE_ID;
    }

    SurfaceId surface_id = GetSurface(params, ScaleMatch::Ignore, true, initial_flags);
    return surface_id ? surface_id : NULL_SURFACE_ID;
}

template <class T>
typename T::Surface& RasterizerCache<T>::GetTextureCube(const TextureCubeConfig& config) {
    if (config.width == 0) [[unlikely]] {
        return slot_surfaces[NULL_SURFACE_CUBE_ID];
    }

    auto [it, new_surface] = texture_cube_cache.try_emplace(config);
    TextureCube& cube = it->second;

    const std::array addresses = {config.px, config.nx, config.py, config.ny, config.pz, config.nz};

    if (new_surface) {
        Pica::Texture::TextureInfo info = {
            .width = config.width,
            .height = config.width,
            .format = config.format,
        };
        info.SetDefaultStride();

        u32 res_scale = 1;
        for (u32 i = 0; i < addresses.size(); i++) {
            if (!addresses[i]) {
                continue;
            }

            SurfaceId& face_id = cube.face_ids[i];
            if (!face_id) {
                info.physical_address = addresses[i];
                face_id = GetTextureSurface(info, config.levels - 1);
                Surface& surface = slot_surfaces[face_id];
                ASSERT_MSG(
                    surface.levels >= config.levels,
                    "Texture cube face levels are not enough to validate the levels requested");
                surface.flags |= SurfaceFlagBits::Tracked;
            }
            Surface& surface = slot_surfaces[face_id];
            res_scale = std::max(surface.res_scale, res_scale);
        }

        SurfaceParams cube_params = {
            .addr = config.px,
            .width = config.width,
            .height = config.width,
            .stride = config.width,
            .levels = config.levels,
            .res_scale = res_scale,
            .texture_type = TextureType::CubeMap,
            .pixel_format = PixelFormatFromTextureFormat(config.format),
            .type = SurfaceType::Texture,
        };
        cube_params.UpdateParams();
        cube.surface_id = CreateSurface(cube_params);
    }

    Surface& cube_surface = slot_surfaces[cube.surface_id];
    for (u32 i = 0; i < addresses.size(); i++) {
        const SurfaceId& face_id = cube.face_ids[i];
        if (!addresses[i] || !face_id) {
            continue;
        }
        Surface& surface = slot_surfaces[face_id];
        if (cube.ticks[i] == surface.modification_tick) {
            continue;
        }
        cube.ticks[i] = surface.modification_tick;
        boost::container::small_vector<TextureCopy, 8> upload_copies;
        for (u32 level = 0; level < config.levels; level++) {
            const u32 width_lod = surface.GetScaledWidth() >> level;
            upload_copies.push_back({
                .src_level = level,
                .dst_level = level,
                .src_layer = 0,
                .dst_layer = i,
                .src_offset = {0, 0},
                .dst_offset = {0, 0},
                .extent = {width_lod, width_lod},
            });
        }
        runtime.CopyTextures(surface, cube_surface, upload_copies);
    }

    return slot_surfaces[cube.surface_id];
}

template <class T>
FramebufferHelper<T> RasterizerCache<T>::GetFramebufferSurfaces(bool using_color_fb,
                                                                bool using_depth_fb) {
    const auto& config = regs.framebuffer.framebuffer;

    const s32 framebuffer_width = config.GetWidth();
    const s32 framebuffer_height = config.GetHeight();
    const auto viewport_rect = regs.rasterizer.GetViewportRect();
    const Common::Rectangle<u32> viewport_clamped = {
        static_cast<u32>(std::clamp(viewport_rect.left, 0, framebuffer_width)),
        static_cast<u32>(std::clamp(viewport_rect.top, 0, framebuffer_height)),
        static_cast<u32>(std::clamp(viewport_rect.right, 0, framebuffer_width)),
        static_cast<u32>(std::clamp(viewport_rect.bottom, 0, framebuffer_height)),
    };

    SurfaceParams color_params;
    color_params.is_tiled = true;
    color_params.res_scale = resolution_scale_factor;
    color_params.width = config.GetWidth();
    color_params.height = config.GetHeight();
    SurfaceParams depth_params = color_params;

    color_params.addr = config.GetColorBufferPhysicalAddress();
    color_params.pixel_format = PixelFormatFromColorFormat(config.color_format);
    color_params.UpdateParams();

    depth_params.addr = config.GetDepthBufferPhysicalAddress();
    depth_params.pixel_format = PixelFormatFromDepthFormat(config.depth_format);
    depth_params.UpdateParams();

    auto color_vp_interval = color_params.GetSubRectInterval(viewport_clamped);
    auto depth_vp_interval = depth_params.GetSubRectInterval(viewport_clamped);

    Common::Rectangle<u32> color_rect{};
    SurfaceId color_id{};
    u32 color_level{};
    if (using_color_fb)
        std::tie(color_id, color_rect) = GetSurfaceSubRect(color_params, ScaleMatch::Exact, false);

    Common::Rectangle<u32> depth_rect{};
    SurfaceId depth_id{};
    u32 depth_level{};
    if (using_depth_fb)
        std::tie(depth_id, depth_rect) = GetSurfaceSubRect(depth_params, ScaleMatch::Exact, false);

    Common::Rectangle<u32> fb_rect{};
    if (color_id && depth_id) {
        fb_rect = color_rect;
        // Color and Depth surfaces must have the same dimensions and offsets
        if (color_rect.bottom != depth_rect.bottom || color_rect.top != depth_rect.top ||
            color_rect.left != depth_rect.left || color_rect.right != depth_rect.right) {
            color_id = GetSurface(color_params, ScaleMatch::Exact, false);
            depth_id = GetSurface(depth_params, ScaleMatch::Exact, false);
            fb_rect = slot_surfaces[color_id].GetScaledRect();
        }
    } else if (color_id) {
        fb_rect = color_rect;
    } else if (depth_id) {
        fb_rect = depth_rect;
    }

    if (color_id) {
        color_level = slot_surfaces[color_id].LevelOf(color_params.addr);
        slot_surfaces[color_id].flags |= SurfaceFlagBits::RenderTarget;
        ValidateSurface(color_id, boost::icl::first(color_vp_interval),
                        boost::icl::length(color_vp_interval));
    }
    if (depth_id) {
        depth_level = slot_surfaces[depth_id].LevelOf(depth_params.addr);
        slot_surfaces[depth_id].flags |= SurfaceFlagBits::RenderTarget;
        ValidateSurface(depth_id, boost::icl::first(depth_vp_interval),
                        boost::icl::length(depth_vp_interval));
    }

    const FramebufferParams fb_params = {
        .color_id = color_id,
        .depth_id = depth_id,
        .color_level = color_level,
        .depth_level = depth_level,
        .shadow_rendering = regs.framebuffer.IsShadowRendering(),
    };

    auto [it, new_framebuffer] = framebuffers.try_emplace(fb_params);
    if (new_framebuffer) {
        Surface* color_surface = color_id ? &slot_surfaces[color_id] : nullptr;
        Surface* depth_surface = depth_id ? &slot_surfaces[depth_id] : nullptr;
        it->second = slot_framebuffers.insert(runtime, fb_params, color_surface, depth_surface);
    }

    return FramebufferHelper<T>{this, &slot_framebuffers[it->second],
                                regs.framebuffer.framebuffer.IsFlipped(), regs.rasterizer, fb_rect};
}

template <class T>
typename RasterizerCache<T>::SurfaceRect_Tuple RasterizerCache<T>::GetTexCopySurface(
    const SurfaceParams& params) {
    Common::Rectangle<u32> rect{};

    SurfaceId match_id = FindMatch<MatchFlags::TexCopy>(params, ScaleMatch::Ignore);

    if (match_id) {
        ValidateSurface(match_id, params.addr, params.size);

        SurfaceParams match_subrect;
        Surface& match_surface = slot_surfaces[match_id];
        if (params.width != params.stride) {
            const u32 tiled_size = match_surface.is_tiled ? 8 : 1;
            match_subrect = params;
            match_subrect.width = match_surface.PixelsInBytes(params.width) / tiled_size;
            match_subrect.stride = match_surface.PixelsInBytes(params.stride) / tiled_size;
            match_subrect.height *= tiled_size;
        } else {
            match_subrect = match_surface.FromInterval(params.GetInterval());
            ASSERT(match_subrect.GetInterval() == params.GetInterval());
        }

        rect = match_surface.GetScaledSubRect(match_subrect);
    }

    return std::make_pair(match_id, rect);
}

template <class T>
template <typename Func>
void RasterizerCache<T>::ForEachSurfaceInRegion(PAddr addr, std::size_t size, Func&& func) {
    using FuncReturn = typename std::invoke_result<Func, SurfaceId, Surface&>::type;
    static constexpr bool BOOL_BREAK = std::is_same_v<FuncReturn, bool>;
    boost::container::small_vector<SurfaceId, 8> surfaces;
    ForEachPage(addr, size, [this, &surfaces, addr, size, func](u64 page) {
        const auto it = page_table.find(page);
        if (it == page_table.end()) {
            if constexpr (BOOL_BREAK) {
                return false;
            } else {
                return;
            }
        }
        for (const SurfaceId surface_id : it->second) {
            Surface& surface = slot_surfaces[surface_id];
            if (True(surface.flags & SurfaceFlagBits::Picked)) {
                continue;
            }
            if (!surface.Overlaps(addr, size)) {
                continue;
            }

            surface.flags |= SurfaceFlagBits::Picked;
            surfaces.push_back(surface_id);
            if constexpr (BOOL_BREAK) {
                if (func(surface_id, surface)) {
                    return true;
                }
            } else {
                func(surface_id, surface);
            }
        }
        if constexpr (BOOL_BREAK) {
            return false;
        }
    });
    for (const SurfaceId surface_id : surfaces) {
        slot_surfaces[surface_id].flags &= ~SurfaceFlagBits::Picked;
    }
}

template <class T>
template <MatchFlags find_flags>
SurfaceId RasterizerCache<T>::FindMatch(const SurfaceParams& params, ScaleMatch match_scale_type,
                                        std::optional<SurfaceInterval> validate_interval) {
    SurfaceId match_id{};
    bool match_valid = false;
    u32 match_scale = 0;
    SurfaceInterval match_interval{};

    ForEachSurfaceInRegion(params.addr, params.size, [&](SurfaceId surface_id, Surface& surface) {
        const bool res_scale_matched = match_scale_type == ScaleMatch::Exact
                                           ? (params.res_scale == surface.res_scale)
                                           : (params.res_scale <= surface.res_scale);
        const bool is_valid =
            True(find_flags & MatchFlags::Copy)
                ? true
                : surface.IsRegionValid(validate_interval.value_or(params.GetInterval()));

        auto IsMatch_Helper = [&](auto check_type, auto match_fn) {
            if (False(find_flags & check_type))
                return;

            bool matched;
            SurfaceInterval surface_interval;
            std::tie(matched, surface_interval) = match_fn();
            if (!matched)
                return;

            if (!res_scale_matched && match_scale_type != ScaleMatch::Ignore &&
                surface.type != SurfaceType::Fill)
                return;

            // Found a match, update only if this is better than the previous one
            auto UpdateMatch = [&] {
                match_id = surface_id;
                match_valid = is_valid;
                match_scale = surface.res_scale;
                match_interval = surface_interval;
            };

            if (surface.res_scale > match_scale) {
                UpdateMatch();
                return;
            } else if (surface.res_scale < match_scale) {
                return;
            }

            if (is_valid && !match_valid) {
                UpdateMatch();
                return;
            } else if (is_valid != match_valid) {
                return;
            }

            if (boost::icl::length(surface_interval) > boost::icl::length(match_interval)) {
                UpdateMatch();
            }
        };
        IsMatch_Helper(std::integral_constant<MatchFlags, MatchFlags::Exact>{}, [&] {
            return std::make_pair(surface.ExactMatch(params), surface.GetInterval());
        });
        IsMatch_Helper(std::integral_constant<MatchFlags, MatchFlags::SubRect>{}, [&] {
            return std::make_pair(surface.CanSubRect(params), surface.GetInterval());
        });
        IsMatch_Helper(std::integral_constant<MatchFlags, MatchFlags::Copy>{}, [&] {
            ASSERT(validate_interval);
            const SurfaceInterval copy_interval =
                surface.GetCopyableInterval(params.FromInterval(*validate_interval));
            const bool matched = boost::icl::length(copy_interval & *validate_interval) != 0 &&
                                 surface.CanCopy(params, copy_interval);
            return std::make_pair(matched, copy_interval);
        });
        IsMatch_Helper(std::integral_constant<MatchFlags, MatchFlags::Reinterpret>{}, [&] {
            ASSERT(validate_interval);
            const SurfaceInterval copy_interval =
                surface.GetCopyableInterval(params.FromInterval(*validate_interval));
            const bool matched = boost::icl::length(copy_interval & *validate_interval) != 0 &&
                                 surface.CanReinterpret(params);
            return std::make_pair(matched, copy_interval);
        });
        IsMatch_Helper(std::integral_constant<MatchFlags, MatchFlags::TexCopy>{}, [&] {
            return std::make_pair(surface.CanTexCopy(params), surface.GetInterval());
        });
    });
    return match_id;
}

template <class T>
void RasterizerCache<T>::ValidateSurface(SurfaceId surface_id, PAddr addr, u32 size) {
    if (size == 0) [[unlikely]] {
        return;
    }

    const Surface& initial = slot_surfaces[surface_id];
    const SurfaceInterval validate_interval(addr, addr + size);

    if (initial.type == SurfaceType::Fill) {
        ASSERT_MSG(initial.IsRegionValid(validate_interval),
                   "Attempted to validate a non-valid fill surface");
        return;
    }

    SurfaceRegions validate_regions = initial.invalid_regions & validate_interval;

    if (validate_regions.empty()) {
        return;
    }

    auto notify_validated = [&](SurfaceInterval interval) {
        slot_surfaces[surface_id].MarkValid(interval);
        validate_regions.erase(interval);
    };

    const DebugScope scope{runtime, Common::Vec4f{0.f, 1.f, 0.f, 1.f},
                           "RasterizerCache::ValidateSurface (from {:#x} to {:#x})", addr,
                           addr + size};

    u32 level = initial.LevelOf(addr);
    SurfaceInterval level_interval = initial.LevelInterval(level);
    while (!validate_regions.empty()) {
        Surface& surface = slot_surfaces[surface_id];
        // Take an invalid interval from the validation regions and clamp it
        // to the current level interval. If the interval is empty
        // then we have validated the entire level so move to the next.
        const auto interval = *validate_regions.begin() & level_interval;
        if (boost::icl::is_empty(interval)) {
            level_interval = surface.LevelInterval(++level);
            continue;
        }

        // Look for a valid surface to copy from.
        const SurfaceParams params = surface.FromInterval(interval);
        const SurfaceId copy_surface_id =
            FindMatch<MatchFlags::Copy>(params, ScaleMatch::Ignore, interval);
        if (copy_surface_id && copy_surface_id != surface_id) {
            Surface& copy_surface = slot_surfaces[copy_surface_id];
            const SurfaceInterval copy_interval = copy_surface.GetCopyableInterval(params);
            CopySurface(copy_surface, surface, copy_interval);
            notify_validated(copy_interval);
            continue;
        }

        // Try to find surface in cache with different format
        // that can can be reinterpreted to the requested format.
        if (ValidateByReinterpretation(surface, params, interval)) {
            notify_validated(interval);
            continue;
        }

        FlushRegion(params.addr, params.size);
        if (!use_custom_textures || !UploadCustomSurface(surface_id, interval)) {
            UploadSurface(slot_surfaces[surface_id], interval);
        }
        notify_validated(params.GetInterval());
    }

    // Filtered mipmaps often look really bad. We can achieve better quality by
    // generating them from the base level.
    Surface& surface = slot_surfaces[surface_id];
    if (surface.res_scale != 1 && level != 0) {
        runtime.GenerateMipmaps(surface);
    }
}

template <class T>
void RasterizerCache<T>::UploadSurface(Surface& surface, SurfaceInterval interval) {
    MICROPROFILE_SCOPE(RasterizerCache_UploadSurface);

    const SurfaceParams load_info = surface.FromInterval(interval);
    ASSERT(load_info.addr >= surface.addr && load_info.end <= surface.end);

    const auto staging = runtime.FindStaging(
        load_info.width * load_info.height * surface.GetInternalBytesPerPixel(), true);

    MemoryRef source_ptr = memory.GetPhysicalRef(load_info.addr);
    if (!source_ptr) [[unlikely]] {
        return;
    }

    const auto upload_data = source_ptr.GetWriteBytes(load_info.end - load_info.addr);
    DecodeTexture(load_info, load_info.addr, load_info.end, upload_data, staging.mapped,
                  runtime.NeedsConversion(surface));

#ifdef ENABLE_MM3D_PRESENTATION
    if (MM3D::ControlSwap::game_active.load(std::memory_order_relaxed) && !surface.IsCustom() &&
        surface.pixel_format == PixelFormat::ETC1A4 && surface.width == 512 && surface.height == 256 &&
        surface.stride == 512 && surface.is_tiled && surface.LevelOf(load_info.addr) == 0) {
        const auto rect = surface.GetSubRect(load_info);
        const u32 top = surface.height - rect.top;
        if (rect.left < 192 && rect.right > 136 && top < 80) {
            const auto base = memory.GetPhysicalRef(surface.addr);
            constexpr u32 bytes = 512 * 256;
            if (base && base.GetSize() >= bytes &&
                Common::ComputeHash64(base.GetPtr(), bytes) == MM3D::HudSampling::RestorationHudHash) {
                MM3D::HudSampling::CleanMinigameIconEdges(rect.left, top, load_info.width, load_info.height,
                    [&](unsigned x, unsigned y) {
                        return staging.mapped.data() + ((load_info.height - 1 - y) * load_info.width + x) * 4;
                    });
            }
        }
    }
#endif

    if (!surface.IsCustom() && surface.LevelOf(load_info.addr) == 0 &&
        CustomTexManager::PadFamily() != ControllerButtons::Family::None) {
        const auto rect = surface.GetSubRect(load_info);
        const u32 top = surface.height - rect.top;
        const u32 bytes = static_cast<u32>(staging.size / (load_info.width * load_info.height));
        const auto pixel = [&](int x, int y) -> u8* {
            const int lx = x - static_cast<int>(rect.left), ly = y - static_cast<int>(top);
            if (lx < 0 || ly < 0 || lx >= static_cast<int>(load_info.width) ||
                ly >= static_cast<int>(load_info.height)) {
                return nullptr;
            }
            return staging.mapped.data() +
                   ((load_info.height - 1 - ly) * load_info.width + lx) * bytes;
        };
        const auto* atlas = FindButtonAtlas(surface);
        if (!atlas && surface.width == 512 && surface.height == 256 &&
            surface.pixel_format == PixelFormat::ETC1A4 && bytes == 4 &&
            ControllerButtons::MatchesHud(pixel)) {
            atlas = ControllerButtons::Find(0x54267E58CE0ECCB7ull, 512, 256);
        }
        if (atlas) {
            ControllerButtons::Paint(*atlas, CustomTexManager::PadFamily(), 1.f, 1.f, bytes, pixel);
        }
    }

    const bool should_dump = False(surface.flags & SurfaceFlagBits::Custom) &&
                             False(surface.flags & SurfaceFlagBits::RenderTarget);
    if (dump_textures && should_dump) {
        const u64 hash = ComputeHash(load_info, upload_data);
        const u32 level = surface.LevelOf(load_info.addr);
        custom_tex_manager.DumpTexture(load_info, level, upload_data, hash);
    }

    const BufferTextureCopy upload = {
        .buffer_offset = staging.offset,
        .buffer_size = staging.size,
        .texture_rect = surface.GetSubRect(load_info),
        .texture_level = surface.LevelOf(load_info.addr),
    };
    surface.Upload(upload, staging);
}

template <class T>
const ControllerButtons::Atlas* RasterizerCache<T>::FindButtonAtlas(const SurfaceParams& params) {
    if (CustomTexManager::PadFamily() == ControllerButtons::Family::None || !params.is_tiled ||
        (params.pixel_format != PixelFormat::ETC1A4 && params.pixel_format != PixelFormat::RGBA4)) {
        return nullptr;
    }
    const bool candidate = std::any_of(
        std::begin(ControllerButtons::ATLASES), std::end(ControllerButtons::ATLASES),
        [&](const auto& a) { return a.width == params.width && a.height == params.height; });
    if (!candidate) {
        return nullptr;
    }
    const u32 size = params.width * params.height *
                     (params.pixel_format == PixelFormat::ETC1A4 ? 1 : 2);
    MemoryRef source = memory.GetPhysicalRef(params.addr);
    if (!source || source.GetSize() < size) {
        return nullptr;
    }
    const u64 hash = Common::ComputeHash64<Common::HashAlgo64::CityHash>(source.GetPtr(), size);
    if (const auto* atlas = ControllerButtons::Find(hash, params.width, params.height)) {
        return atlas;
    }
    std::vector<u8> decoded(params.width * params.height *
                            GetFormatBytesPerPixel(params.pixel_format));
    DecodeTexture(params, params.addr, params.addr + size, std::span<u8>{source.GetPtr(), size},
                  decoded, false);
    const u64 old_hash =
        Common::ComputeHash64<Common::HashAlgo64::CityHash>(decoded.data(), decoded.size());
    const auto* atlas = ControllerButtons::Find(old_hash, params.width, params.height);
    return atlas;
}

template <class T>
u64 RasterizerCache<T>::ComputeHash(const SurfaceParams& load_info, std::span<u8> upload_data) {
    if (!custom_tex_manager.UseNewHash()) {
        const u32 width = load_info.width;
        const u32 height = load_info.height;
        const u32 bpp = GetFormatBytesPerPixel(load_info.pixel_format);
        auto decoded = std::vector<u8>(width * height * bpp);
        DecodeTexture(load_info, load_info.addr, load_info.end, upload_data, decoded, false);
        return Common::ComputeHash64<Common::HashAlgo64::CityHash>(decoded.data(), decoded.size());
    } else {
        return Common::ComputeHash64<Common::HashAlgo64::CityHash>(upload_data.data(),
                                                                   upload_data.size());
    }
}

template <class T>
bool RasterizerCache<T>::UploadCustomSurface(SurfaceId surface_id, SurfaceInterval interval) {
    MICROPROFILE_SCOPE(RasterizerCache_UploadSurface);

    Surface& surface = slot_surfaces[surface_id];
    const SurfaceParams load_info = surface.FromInterval(interval);
    ASSERT(load_info.addr >= surface.addr && load_info.end <= surface.end);

    const auto read_source_hash = [this, load_info]() -> std::optional<u64> {
        auto source = memory.GetPhysicalRef(load_info.addr);
        const u32 size = load_info.end - load_info.addr;
        if (!source || source.GetSize() < size) {
            return std::nullopt;
        }
        return ComputeHash(load_info, source.GetWriteBytes(size));
    };
    const auto hash = read_source_hash();
    if (!hash) {
        return surface.IsCustom();
    }
    const u32 level = surface.LevelOf(load_info.addr);
    Material* material = custom_tex_manager.GetMaterial(*hash);
    const auto* atlas = material ? FindButtonAtlas(surface) : nullptr;

    if (!material) {
        return surface.IsCustom();
    }
    if (level != 0 && custom_tex_manager.SkipMipmaps()) {
        return true;
    }

    surface.flags |= SurfaceFlagBits::Custom;

    const auto upload = [this, level, surface_id, material, atlas]() -> bool {
        const Surface& current = slot_surfaces[surface_id];
        if (level == 0 && (!current.IsCustom() || current.material != material)) {
            if (!runtime.SupportsCustomFormat(material->format) || !material->width ||
                !material->height || std::bit_width(std::max(material->width, material->height)) <
                                         current.levels) {
                return false;
            }
            const SurfaceBase old_surface{current};
            const SurfaceId old_id =
                slot_surfaces.swap_and_insert(surface_id, runtime, old_surface, material);
            slot_surfaces[old_id].flags &= ~SurfaceFlagBits::Registered;
            sentenced.emplace_back(old_id, runtime.GetResourceTick());
        }
        Surface& target = slot_surfaces[surface_id];
        if (!target.IsCustom() || !target.material->AcceptsMip(*material, level)) {
            return false;
        }
        CustomTexture* const color = material->Map(VideoCore::MapType::Color);
        if (atlas && level == 0 && color && color->format == VideoCore::CustomPixelFormat::RGBA8) {
            const u32 width = color->width, height = color->height;
            ControllerButtons::Paint(
                *atlas, CustomTexManager::PadFamily(), float(width) / atlas->width,
                float(height) / atlas->height, 4, [&](int x, int y) -> u8* {
                    return color->data.data() + ((height - 1 - y) * width + x) * 4;
                });
        }
        target.UploadCustom(material, level);
        if (custom_tex_manager.SkipMipmaps()) {
            runtime.GenerateMipmaps(target);
        }
        return true;
    };
    const auto mip = surface.LevelInterval(level);
    const bool uploaded = custom_tex_manager.Decode({surface_id, mip.lower(), mip.upper(),
                                                     material, read_source_hash, upload});
    // Pending uploads can use the guest pixels only while the native image exists.
    // A custom image has its own dimensions, mip extents and host format.
    return uploaded || slot_surfaces[surface_id].IsCustom();
}

template <class T>
void RasterizerCache<T>::DownloadSurface(Surface& surface, SurfaceInterval interval) {
    MICROPROFILE_SCOPE(RasterizerCache_DownloadSurface);

    const SurfaceParams flush_info = surface.FromInterval(interval);
    const u32 flush_start = boost::icl::first(interval);
    const u32 flush_end = boost::icl::last_next(interval);
    ASSERT(flush_start >= surface.addr && flush_end <= surface.end);

    const auto staging = runtime.FindStaging(
        flush_info.width * flush_info.height * surface.GetInternalBytesPerPixel(), false);

    const BufferTextureCopy download = {
        .buffer_offset = staging.offset,
        .buffer_size = staging.size,
        .texture_rect = surface.GetSubRect(flush_info),
        .texture_level = surface.LevelOf(flush_start),
    };
    surface.Download(download, staging);

    MemoryRef dest_ptr = memory.GetPhysicalRef(flush_start);
    if (!dest_ptr) [[unlikely]] {
        return;
    }

    const auto download_dest = dest_ptr.GetWriteBytes(flush_end - flush_start);
    EncodeTexture(flush_info, flush_start, flush_end, staging.mapped, download_dest,
                  runtime.NeedsConversion(surface));
}

template <class T>
void RasterizerCache<T>::DownloadFillSurface(Surface& surface, SurfaceInterval interval) {
    const u32 flush_start = boost::icl::first(interval);
    const u32 flush_end = boost::icl::last_next(interval);
    ASSERT(flush_start >= surface.addr && flush_end <= surface.end);

    MemoryRef dest_ptr = memory.GetPhysicalRef(surface.addr);
    if (!dest_ptr) [[unlikely]] {
        return;
    }

    const u32 start_offset = flush_start - surface.addr;
    const u32 end_offset =
        std::clamp(flush_end - surface.addr, 0u, static_cast<u32>(dest_ptr.GetSize()));
    const u32 coarse_start_offset = start_offset - (start_offset % surface.fill_size);
    const u32 backup_bytes = start_offset % surface.fill_size;

    std::array<u8, 4> backup_data;
    if (backup_bytes) {
        std::memcpy(backup_data.data(), &dest_ptr[coarse_start_offset], backup_bytes);
    }

    for (u32 offset = coarse_start_offset; offset < end_offset; offset += surface.fill_size) {
        std::memcpy(&dest_ptr[offset], &surface.fill_data[0],
                    std::min(surface.fill_size, end_offset - offset));
    }

    if (backup_bytes) {
        std::memcpy(&dest_ptr[coarse_start_offset], &backup_data[0], backup_bytes);
    }
}

template <class T>
bool RasterizerCache<T>::ValidateByReinterpretation(Surface& surface, SurfaceParams params,
                                                    const SurfaceInterval& interval) {
    SurfaceId reinterpret_id =
        FindMatch<MatchFlags::Reinterpret>(params, ScaleMatch::Ignore, interval);
    if (reinterpret_id) {
        Surface& src_surface = slot_surfaces[reinterpret_id];
        const SurfaceInterval copy_interval = src_surface.GetCopyableInterval(params);
        if (boost::icl::is_empty(copy_interval & interval)) {
            return false;
        }
        const u32 res_scale = src_surface.res_scale;
        if (res_scale > surface.res_scale) {
            surface.ScaleUp(res_scale);
        }
        const PAddr addr = boost::icl::lower(interval);
        const SurfaceParams copy_params = surface.FromInterval(copy_interval);
        const auto src_rect = src_surface.GetScaledSubRect(copy_params);
        const auto dst_rect = surface.GetScaledSubRect(copy_params);
        const TextureCopy reinterpret = {
            .src_level = src_surface.LevelOf(addr),
            .dst_level = surface.LevelOf(addr),
            .src_offset = {src_rect.left, src_rect.bottom},
            .dst_offset = {dst_rect.left, dst_rect.bottom},
            .extent = {src_rect.GetWidth(), src_rect.GetHeight()},
        };
        return runtime.Reinterpret(src_surface, surface, reinterpret);
    }

    // No surfaces were found in the cache that had a matching bit-width.
    // Before entering the slow path, check if part of the interval is owned
    // by a gpu modified surface with a different stride than ours. This is indicative
    // of texture aliasing by the guest, which for the vast majority of cases we don't
    // need to validate.
    // TODO: While this works for the vast majority of cases, in Fire Emblem: Shadows of Valentia
    // the warping effect when running in dugeons relies on this stride reinterpretation.
    // In the future this transformation should be properly implemented with a GPU shader.
    const auto it = dirty_regions.find(interval);
    return it != dirty_regions.end() && it->second &&
           slot_surfaces[it->second].stride != surface.stride;
}

template <class T>
void RasterizerCache<T>::ClearAll(bool flush) {
#ifdef ENABLE_MM3D_PRESENTATION
    for (auto& page:MM3D::HDFont::outline_sources) page.store(nullptr,std::memory_order_relaxed);
    for (auto& pages : counter_pages)
        for (auto& page : pages) page.hud_material = nullptr;
    for (auto& page : swapped_prompt_pages) page.hud_material = nullptr;
#endif
    const auto flush_interval = PageMap::interval_type::right_open(0x0, 0xFFFFFFFF);
    // Force flush all surfaces from the cache
    if (flush) {
        FlushRegion(0x0, 0xFFFFFFFF);
    }
    // Unmark all of the marked pages
    for (auto& pair : RangeFromInterval(cached_pages, flush_interval)) {
        const auto interval = pair.first & flush_interval;

        const PAddr interval_start_addr = boost::icl::first(interval) << Memory::CITRA_PAGE_BITS;
        const PAddr interval_end_addr = boost::icl::last_next(interval) << Memory::CITRA_PAGE_BITS;
        const u32 interval_size = interval_end_addr - interval_start_addr;

        memory.RasterizerMarkRegionCached(interval_start_addr, interval_size, false);
    }

    // Remove the whole cache without really looking at it.
    custom_tex_manager.PendingUploads().Clear();
    cached_pages -= flush_interval;
    dirty_regions.clear();
    page_table.clear();
}

template <class T>
typename RasterizerCache<T>::Surface* RasterizerCache<T>::GetDirtySurface(PAddr addr, u32 size) {
    if (!size || addr > 0xffffffffU - size) return nullptr;
    const SurfaceInterval request{addr, addr + size};
    const auto it = dirty_regions.find(request);
    if (it == dirty_regions.end() || !it->second || (it->first & request) != request) return nullptr;
    return &slot_surfaces[it->second];
}

template <class T>
void RasterizerCache<T>::FlushRegion(PAddr addr, u32 size, SurfaceId flush_surface_id) {
    if (size == 0) [[unlikely]] {
        return;
    }

    const SurfaceInterval flush_interval(addr, addr + size);
    SurfaceRegions flushed_intervals;

    for (const auto& [region, surface_id] : RangeFromInterval(dirty_regions, flush_interval)) {
        if (flush_surface_id && surface_id != flush_surface_id) {
            continue;
        }
        Surface& surface = slot_surfaces[surface_id];

        const auto interval = surface.GetFlushInterval(flush_interval, region);
        ASSERT_MSG(surface.IsRegionValid(interval), "Region owner has invalid regions");

        const DebugScope scope{runtime, Common::Vec4f{0.f, 0.f, 0.f, 1.f},
                               "RasterizerCache::FlushRegion (from {:#x} to {:#x})",
                               interval.lower(), interval.upper()};

        SCOPE_EXIT({ flushed_intervals += interval; });
        if (surface.type == SurfaceType::Fill) {
            DownloadFillSurface(surface, interval);
            continue;
        }

        // Download each requested level of the surface.
        const u32 start_level = surface.LevelOf(interval.lower());
        const u32 end_level = surface.LevelOf(interval.upper());
        for (u32 level = start_level; level <= end_level; level++) {
            const auto download_interval = interval & surface.LevelInterval(level);
            if (boost::icl::is_empty(download_interval)) {
                continue;
            }
            DownloadSurface(surface, download_interval);
        }
    }

    // Reset dirty regions
    dirty_regions -= flushed_intervals;
}

template <class T>
void RasterizerCache<T>::FlushAll() {
    FlushRegion(0, 0xFFFFFFFF);
}

template <class T>
void RasterizerCache<T>::InvalidateRegion(PAddr addr, u32 size, SurfaceId region_owner_id) {
    if (size == 0) [[unlikely]] {
        return;
    }

    const SurfaceInterval invalid_interval(addr, addr + size);

    if (region_owner_id) {
        Surface& region_owner = slot_surfaces[region_owner_id];
        ASSERT(region_owner.type != SurfaceType::Texture);
        ASSERT(addr >= region_owner.addr && addr + size <= region_owner.end);
        ASSERT(region_owner.width == region_owner.stride);
        region_owner.MarkValid(invalid_interval);
    }

    boost::container::small_vector<SurfaceId, 4> remove_surfaces;
    ForEachSurfaceInRegion(addr, size, [&](SurfaceId surface_id, Surface& surface) {
        if (surface_id == region_owner_id) {
            return;
        }
        // If the CPU is invalidating this region we want to remove it
        // to (likely) mark the memory pages as uncached
        if (!region_owner_id && size <= 8) {
            FlushRegion(surface.addr, surface.size, surface_id);
            remove_surfaces.push_back(surface_id);
            return;
        }
        const auto interval = surface.GetInterval() & invalid_interval;
        if (True(surface.flags & SurfaceFlagBits::Custom)) {
            custom_tex_manager.PendingUploads().Cancel(surface_id, interval.lower(), interval.upper());
        }
        surface.MarkInvalid(interval);
        if (!surface.IsFullyInvalid()) {
            return;
        }
        remove_surfaces.push_back(surface_id);
    });

    if (region_owner_id) {
        dirty_regions.set({invalid_interval, region_owner_id});
    } else {
        dirty_regions.erase(invalid_interval);
    }

    for (const SurfaceId surface_id : remove_surfaces) {
        UnregisterSurface(surface_id);
    }
}

template <class T>
SurfaceId RasterizerCache<T>::CreateSurface(const SurfaceParams& params,
                                            const SurfaceFlagBits& initial_flags) {
    const SurfaceId surface_id = [&] {
        const u64 resource_free_tick = runtime.GetResourceFreeTick();
        // Try to find a matching texture in the deletion queue
        const auto it = std::find_if(sentenced.begin(), sentenced.end(), [&](const auto& pair) {
            return (slot_surfaces[pair.first] == params) &&
                   // Only recycle the texture if its resolution scale is equal or less than the
                   // incoming texture
                   (slot_surfaces[pair.first].res_scale <= params.res_scale) &&
                   // Only recycle the texture if the texture runtime is completely done with it
                   (resource_free_tick > pair.second);
        });
        // If a matching texture was found in the deletion queue, recycle it.
        if (it != sentenced.end()) {
            const SurfaceId surface_id = it->first;
            sentenced.erase(it);
            return surface_id;
        }
        return slot_surfaces.insert(runtime, params, initial_flags);
    }();
    Surface& surface = slot_surfaces[surface_id];
    if (params.res_scale > surface.res_scale) {
        // Texture is going to be upscaled, remove any previous framebuffer references
        RemoveFramebuffers(surface_id);
        surface.ScaleUp(params.res_scale);
    }
    surface.MarkInvalid(surface.GetInterval());
    return surface_id;
}

template <class T>
void RasterizerCache<T>::RegisterSurface(SurfaceId surface_id) {
    Surface& surface = slot_surfaces[surface_id];
    ASSERT_MSG(False(surface.flags & SurfaceFlagBits::Registered),
               "Trying to register an already registered surface");

    surface.flags |= SurfaceFlagBits::Registered;
    UpdatePagesCachedCount(surface.addr, surface.size, 1);
    ForEachPage(surface.addr, surface.size,
                [this, surface_id](u64 page) { page_table[page].push_back(surface_id); });
}

template <class T>
void RasterizerCache<T>::UnregisterSurface(SurfaceId surface_id) {
    Surface& surface = slot_surfaces[surface_id];
    ASSERT_MSG(True(surface.flags & SurfaceFlagBits::Registered),
               "Trying to unregister an already unregistered surface");

    if (True(surface.flags & SurfaceFlagBits::Custom)) {
        custom_tex_manager.PendingUploads().Cancel(surface_id, surface.addr, surface.end);
    }
    surface.flags &= ~SurfaceFlagBits::Registered;
    UpdatePagesCachedCount(surface.addr, surface.size, -1);
    ForEachPage(surface.addr, surface.size, [this, surface_id](u64 page) {
        const auto page_it = page_table.find(page);
        if (page_it == page_table.end()) {
            ASSERT_MSG(false, "Unregistering unregistered page=0x{:x}", page << CITRA_PAGEBITS);
            return;
        }
        std::vector<SurfaceId>& surfaces = page_it.value();
        const auto vector_it = std::find(surfaces.begin(), surfaces.end(), surface_id);
        if (vector_it == surfaces.end()) {
            ASSERT_MSG(false, "Unregistering unregistered surface in page=0x{:x}",
                       page << CITRA_PAGEBITS);
            return;
        }
        surfaces.erase(vector_it);
    });

    if (surface.type != SurfaceType::Fill) {
        RemoveTextureCubeFace(surface_id);
        sentenced.emplace_back(surface_id, runtime.GetResourceTick());
        return;
    }

    slot_surfaces.erase(surface_id);
}

template <class T>
void RasterizerCache<T>::UnregisterAll() {
    FlushAll();
    for (auto& [page, surfaces] : page_table) {
        while (!surfaces.empty()) {
            UnregisterSurface(surfaces.back());
        }
    }
    runtime.Finish();
    RunGarbageCollector();
}

template <class T>
void RasterizerCache<T>::UpdatePagesCachedCount(PAddr addr, u32 size, int delta) {
    const u32 num_pages =
        ((addr + size - 1) >> Memory::CITRA_PAGE_BITS) - (addr >> Memory::CITRA_PAGE_BITS) + 1;
    const u32 page_start = addr >> Memory::CITRA_PAGE_BITS;
    const u32 page_end = page_start + num_pages;

    // Interval maps will erase segments if count reaches 0, so if delta is negative we have to
    // subtract after iterating
    const auto pages_interval = PageMap::interval_type::right_open(page_start, page_end);
    if (delta > 0) {
        cached_pages.add({pages_interval, delta});
    }

    for (const auto& pair : RangeFromInterval(cached_pages, pages_interval)) {
        const auto interval = pair.first & pages_interval;
        const int count = pair.second;

        const PAddr interval_start_addr = boost::icl::first(interval) << Memory::CITRA_PAGE_BITS;
        const PAddr interval_end_addr = boost::icl::last_next(interval) << Memory::CITRA_PAGE_BITS;
        const u32 interval_size = interval_end_addr - interval_start_addr;

        if (delta > 0 && count == delta) {
            memory.RasterizerMarkRegionCached(interval_start_addr, interval_size, true);
        } else if (delta < 0 && count == -delta) {
            memory.RasterizerMarkRegionCached(interval_start_addr, interval_size, false);
        } else {
            ASSERT(count >= 0);
        }
    }

    if (delta < 0) {
        cached_pages.add({pages_interval, delta});
    }
}

} // namespace VideoCore
