#include "mm3d/shop_cursor.h"
#include "mm3d/item_cursor_art.h"
#include "mm3d/cursor_interpolation.h"
#include "mm3d/effect_capture.h"
// Copyright 2023-2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#include "common/alignment.h"
#include "common/cityhash.h"
#include "common/literals.h"
#include "common/logging/log.h"
#include "common/math_util.h"
#include "common/microprofile.h"
#include "common/settings.h"
#include "core/core.h"
#include "core/loader/loader.h"
#include "core/memory.h"
#include "video_core/pica/pica_core.h"
#include "video_core/pica/vertex_loader.h"
#include "video_core/renderer_vulkan/renderer_vulkan.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_rasterizer.h"
#ifdef ENABLE_MM3D_PRESENTATION
#include <vk_mem_alloc.h>
#endif
#include "mm3d/file_select_shading.h"
#include "mm3d/item_shadow.h"
#include <cstdlib>
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/texture/texture_decode.h"

#ifdef ENABLE_MM3D_PRESENTATION
#include "mm3d/magic_border.h"
#include "mm3d/notebook_popup_plate.h"
#include "mm3d/counter_font.h"
#include "mm3d/diagnostics.h"
#include "mm3d/deku_aim_fade.h"
#include "mm3d/cpu_interpolation.h"
#include "common/hash.h"
#include "mm3d/gpu_interpolation_inputs.h"
#include "mm3d/hud_sampling.h"
#include "video_core/renderer_vulkan/vk_interpolation_inputs.h"
#include "mm3d/glare_interpolation.h"
#include "mm3d/ripple_interpolation.h"
#include "mm3d/splash_interpolation.h"
#include "mm3d/input_latency.h"
#include "mm3d/interpolation_performance.h"
#include "mm3d/screen_shrink.h"
#include "mm3d/link_pose_capture.h"
#include "mm3d/bloom_sampling.h"
#include "mm3d/scene_color_settings.h"
#include "mm3d/prompt_layer.h"
#include "mm3d/pictograph_entrance.h"
#include "mm3d/minimap.h"
#include "mm3d/notebook.h"
#include "mm3d/draw_probe.h"
#include "mm3d/texture_picker.h"
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
#include "video_core/renderer_vulkan/vk_sun_preview.h"
#endif
#include "mm3d/trace.h"
#include "mm3d/camera_live.h"
#include <chrono>
#include "mm3d/widescreen.h"
#include "mm3d/widescreen_probe.h"
#endif

namespace Vulkan {

namespace {

MICROPROFILE_DEFINE(Vulkan_VS, "Vulkan", "Vertex Shader Setup", MP_RGB(192, 128, 128));
MICROPROFILE_DEFINE(Vulkan_GS, "Vulkan", "Geometry Shader Setup", MP_RGB(128, 192, 128));
MICROPROFILE_DEFINE(Vulkan_Drawing, "Vulkan", "Drawing", MP_RGB(128, 128, 192));

using TriangleTopology = Pica::PipelineRegs::TriangleTopology;
using VideoCore::SurfaceType;

using namespace Common::Literals;
using namespace Pica::Shader::Generator;

constexpr u64 STREAM_BUFFER_SIZE = 64_MiB;
constexpr u64 UNIFORM_BUFFER_SIZE = 8_MiB;
constexpr u64 TEXTURE_BUFFER_SIZE = 2_MiB;

constexpr vk::BufferUsageFlags BUFFER_USAGE =
    vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eIndexBuffer;

struct DrawParams {
    u32 vertex_count;
    s32 vertex_offset;
    u32 binding_count;
    std::array<u32, 16> bindings;
    bool is_indexed;
};

[[nodiscard]] u64 TextureBufferSize(const Instance& instance) {
    // Use the smallest texel size from the texel views
    // which corresponds to eR32G32Sfloat
    const u64 max_size = instance.MaxTexelBufferElements() * 8;
    return std::min(max_size, TEXTURE_BUFFER_SIZE);
}

} // Anonymous namespace

RasterizerVulkan::RasterizerVulkan(Memory::MemorySystem& memory, Pica::PicaCore& pica,
                                   VideoCore::CustomTexManager& custom_tex_manager,
                                   VideoCore::RendererBase& renderer,
                                   Frontend::EmuWindow& emu_window, const Instance& instance,
                                   Scheduler& scheduler, RenderManager& renderpass_cache,
                                   DescriptorUpdateQueue& update_queue_, u32 image_count)
    : RasterizerAccelerated{memory, pica}, instance{instance}, scheduler{scheduler},
      renderpass_cache{renderpass_cache}, update_queue{update_queue_},
      pipeline_cache{instance, scheduler, renderpass_cache, update_queue},
      runtime{instance, scheduler, renderpass_cache, update_queue, image_count},
      res_cache{memory, custom_tex_manager, runtime, regs, renderer},
      stream_buffer{instance, scheduler, BUFFER_USAGE, STREAM_BUFFER_SIZE},
      uniform_buffer{instance, scheduler, vk::BufferUsageFlagBits::eUniformBuffer,
                     UNIFORM_BUFFER_SIZE},
      texture_buffer{instance, scheduler, vk::BufferUsageFlagBits::eUniformTexelBuffer,
                     TextureBufferSize(instance)},
      texture_lf_buffer{instance, scheduler, vk::BufferUsageFlagBits::eUniformTexelBuffer,
                        TextureBufferSize(instance)},
      async_shaders{Settings::values.async_shader_compilation.GetValue()} {

#ifdef ENABLE_MM3D_PRESENTATION
    MM3D::HudAppearance::renderer_active=true;
    ResetPause();
    MM3D::PauseCapture::backend.store(this);
    MM3D::PhotoCapture::backend.store(this);
    const char* depth_option = std::getenv("DEKUI_ASYNC_VISIBILITY_DEPTH");
    visibility_depth_enabled = !depth_option || std::string_view{depth_option} != "0";
    const char* refresh_option = std::getenv("DEKUI_REFRESH_VISIBILITY_DEPTH");
    visibility_depth_refresh_enabled = !refresh_option || std::string_view{refresh_option} != "0";
    MM3D::VisibilityDepth::backend.store(this);
    LOG_INFO(Render_Vulkan, "Bounded visibility depth snapshots enabled={} background_refresh={}",
             visibility_depth_enabled, visibility_depth_refresh_enabled);
#endif
    vertex_buffers.fill(stream_buffer.Handle());

    // Query uniform buffer alignment.
    uniform_buffer_alignment = instance.UniformMinAlignment();
    uniform_size_aligned_vs_pica =
        Common::AlignUp<u32>(sizeof(VSPicaUniformData), uniform_buffer_alignment);
    uniform_size_aligned_vs = Common::AlignUp<u32>(sizeof(VSUniformData), uniform_buffer_alignment);
    u32 fs_size=sizeof(FSUniformData)
#ifdef ENABLE_MM3D_PRESENTATION
        +sizeof(MM3D::Atlas::Uniforms)
#endif
        ;
    if (pipeline_cache.HybridEnabled()) {
#ifdef ENABLE_MM3D_PRESENTATION
        static_assert(sizeof(FSUniformData)+sizeof(MM3D::Atlas::Uniforms)<=Pica::Shader::Hybrid::UniformOffset);
#endif
        ASSERT(fs_size <= Pica::Shader::Hybrid::UniformOffset);
        fs_size = Pica::Shader::Hybrid::UniformOffset + sizeof(Pica::Shader::Hybrid::Uniforms);
    }
    uniform_size_aligned_fs = Common::AlignUp<u32>(fs_size, uniform_buffer_alignment);

    // Define vertex layout for software shaders
    MakeSoftwareVertexLayout();
    pipeline_info.state.vertex_layout = software_layout;

    const vk::Device device = instance.GetDevice();
    texture_lf_view = device.createBufferViewUnique({
        .buffer = texture_lf_buffer.Handle(),
        .format = vk::Format::eR32G32Sfloat,
        .offset = 0,
        .range = VK_WHOLE_SIZE,
    });
    texture_rg_view = device.createBufferViewUnique({
        .buffer = texture_buffer.Handle(),
        .format = vk::Format::eR32G32Sfloat,
        .offset = 0,
        .range = VK_WHOLE_SIZE,
    });
    texture_rgba_view = device.createBufferViewUnique({
        .buffer = texture_buffer.Handle(),
        .format = vk::Format::eR32G32B32A32Sfloat,
        .offset = 0,
        .range = VK_WHOLE_SIZE,
    });

    scheduler.RegisterOnSubmit([&renderpass_cache] { renderpass_cache.EndRendering(); });

    // Prepare the static buffer descriptor set.
    const auto buffer_set = pipeline_cache.Acquire(DescriptorHeapType::Buffer);
    update_queue.AddBuffer(buffer_set, 0, uniform_buffer.Handle(), 0, sizeof(VSPicaUniformData));
    update_queue.AddBuffer(buffer_set, 1, uniform_buffer.Handle(), 0, sizeof(VSUniformData));
    update_queue.AddBuffer(buffer_set, 2, uniform_buffer.Handle(), 0, fs_size);
    update_queue.AddTexelBuffer(buffer_set, 3, *texture_lf_view);
    update_queue.AddTexelBuffer(buffer_set, 4, *texture_rg_view);
    update_queue.AddTexelBuffer(buffer_set, 5, *texture_rgba_view);

    const auto texture_set = pipeline_cache.Acquire(DescriptorHeapType::Texture);
    Surface& null_surface = res_cache.GetSurface(VideoCore::NULL_SURFACE_ID);
    Sampler& null_sampler = res_cache.GetSampler(VideoCore::NULL_SAMPLER_ID);

    // Prepare texture and utility descriptor sets.
    for (u32 i = 0; i < 3; i++) {
        update_queue.AddImageSampler(texture_set, i, 0, null_surface.ImageView(),
                                     null_sampler.Handle());
    }

    const auto utility_set = pipeline_cache.Acquire(DescriptorHeapType::Utility);
    update_queue.AddStorageImage(utility_set, 0, null_surface.StorageView());
    update_queue.AddImageSampler(utility_set, 1, 0, null_surface.ImageView(),
                                 null_sampler.Handle());
    update_queue.Flush();
}

RasterizerVulkan::~RasterizerVulkan() {
#ifdef ENABLE_MM3D_PRESENTATION
    MM3D::HudAppearance::renderer_active=false;
    MM3D::PauseCapture::Backend* expected=this;
    MM3D::PauseCapture::backend.compare_exchange_strong(expected,nullptr);
    MM3D::PhotoCapture::Backend* photo_expected=this;
    MM3D::PhotoCapture::backend.compare_exchange_strong(photo_expected,nullptr);
    MM3D::VisibilityDepth::Backend* depth_expected = this;
    MM3D::VisibilityDepth::backend.compare_exchange_strong(depth_expected, nullptr);
    scheduler.Finish();
    if(pause_world_buffer)
        vmaDestroyBuffer(instance.GetAllocator(),pause_world_buffer,pause_world_allocation);
#endif
}

void RasterizerVulkan::TickFrame() {
#ifdef ENABLE_MM3D_PRESENTATION
    MM3D::Widescreen::corrected_draws.store(MM3D::Widescreen::frame_corrected_draws);
    MM3D::Widescreen::frame_corrected_draws=0;
#endif
#ifdef ENABLE_MM3D_PRESENTATION
    MM3D::CameraMidpoint::copied_draws=midpoint_copies;
    MM3D::CameraMidpoint::rejected_draws=midpoint_rejected;
    MM3D::CameraMidpoint::fallback_draws=midpoint_fallback;
    midpoint_copies=midpoint_rejected=midpoint_fallback=0;
    if(!MM3D::CameraMidpoint::ReplayEnabled()) {
        midpoint_history.Reset();world_map_history.Reset();glare_cpu_history={};world_glare_history={};dungeon_map_history.Reset();message_history.Reset();message_glyphs={};message_override.reset();item_slide_history.Reset();item_slide_override.reset();file_select_history.Reset();file_select_override.reset();inventory_history.Reset();banner_history.Reset();magic_meter_history.Reset();heart_history.Reset();countdown_history.Reset();perfect_history.Reset();lens_history.Reset();letterbox_history.Reset();iris_history={};inventory_override.reset();
    }
    TickPhoto();
    MM3D::Minimap::NextFrame();
    MM3D::Profiles::CompleteDetectionFrame();
    const auto preview_now=std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    for (auto& [id,layer] : prompt_layers) {
        if(id!="@camera_midpoint" && id!="@camera_midpoint_fade" && id!="@camera_midpoint_hud") {
            layer->NextFrame();
        } else if(!MM3D::CameraMidpoint::ReplayEnabled() ||
                  midpoint_generation!=MM3D::CameraMidpoint::generation.load() ||
                  preview_now-midpoint_last_draw_ms>200) {
            layer->NextFrame();
            midpoint_target_frame.reset();
        }
    }
#endif
    scheduler.WaitWorker();
    res_cache.TickFrame();
}

void RasterizerVulkan::LoadDefaultDiskResources(
    const std::atomic_bool& stop_loading, const VideoCore::DiskResourceLoadCallback& callback) {

    u64 program_id;
    if (Core::System::GetInstance().GetAppLoader().ReadProgramId(program_id) !=
        Loader::ResultStatus::Success) {
        program_id = 0;
    }

    if (callback) {
        callback(VideoCore::LoadCallbackStage::Prepare, 0, 0, "");
    }

    pipeline_cache.SetProgramID(program_id);
    pipeline_cache.SetAccurateMul(accurate_mul);
    pipeline_cache.LoadCache(stop_loading, callback);

    if (callback) {
        callback(VideoCore::LoadCallbackStage::Complete, 0, 0, "");
    }
}

void RasterizerVulkan::SyncDrawState() {
    SyncDrawUniforms();

    // SyncCullMode();
    pipeline_info.state.rasterization.cull_mode.Assign(regs.rasterizer.cull_mode);
    // If the framebuffer is flipped, request to also flip vulkan viewport
    const bool is_flipped = regs.framebuffer.framebuffer.IsFlipped();
    pipeline_info.state.rasterization.flip_viewport.Assign(is_flipped);
    // SyncBlendEnabled();
    pipeline_info.state.blending.blend_enable = regs.framebuffer.output_merger.alphablend_enable;
    // SyncBlendFuncs();
    pipeline_info.state.blending.color_blend_eq.Assign(
        regs.framebuffer.output_merger.alpha_blending.blend_equation_rgb);
    pipeline_info.state.blending.alpha_blend_eq.Assign(
        regs.framebuffer.output_merger.alpha_blending.blend_equation_a);
    pipeline_info.state.blending.src_color_blend_factor.Assign(
        regs.framebuffer.output_merger.alpha_blending.factor_source_rgb);
    pipeline_info.state.blending.dst_color_blend_factor.Assign(
        regs.framebuffer.output_merger.alpha_blending.factor_dest_rgb);
    pipeline_info.state.blending.src_alpha_blend_factor.Assign(
        regs.framebuffer.output_merger.alpha_blending.factor_source_a);
    pipeline_info.state.blending.dst_alpha_blend_factor.Assign(
        regs.framebuffer.output_merger.alpha_blending.factor_dest_a);
    // SyncBlendColor();
    pipeline_info.dynamic_info.blend_color = regs.framebuffer.output_merger.blend_const.raw;
    // SyncLogicOp();
    // SyncColorWriteMask();
    pipeline_info.state.blending.logic_op = regs.framebuffer.output_merger.logic_op;

    const u32 color_mask = regs.framebuffer.framebuffer.allow_color_write != 0
                               ? (regs.framebuffer.output_merger.depth_color_mask >> 8) & 0xF
                               : 0;
    pipeline_info.state.blending.color_write_mask = color_mask;

    // SyncStencilTest();
    const auto& stencil_test = regs.framebuffer.output_merger.stencil_test;
    const bool test_enable = stencil_test.enable && regs.framebuffer.framebuffer.depth_format ==
                                                        Pica::FramebufferRegs::DepthFormat::D24S8;

    pipeline_info.state.depth_stencil.stencil_test_enable.Assign(test_enable);
    pipeline_info.state.depth_stencil.stencil_fail_op.Assign(stencil_test.action_stencil_fail);
    pipeline_info.state.depth_stencil.stencil_pass_op.Assign(stencil_test.action_depth_pass);
    pipeline_info.state.depth_stencil.stencil_depth_fail_op.Assign(stencil_test.action_depth_fail);
    pipeline_info.state.depth_stencil.stencil_compare_op.Assign(stencil_test.func);
    pipeline_info.dynamic_info.stencil_reference = stencil_test.reference_value;
    pipeline_info.dynamic_info.stencil_compare_mask = stencil_test.input_mask;
    // SyncStencilWriteMask();
    pipeline_info.dynamic_info.stencil_write_mask =
        (regs.framebuffer.framebuffer.allow_depth_stencil_write != 0)
            ? static_cast<u32>(regs.framebuffer.output_merger.stencil_test.write_mask)
            : 0;
    // SyncDepthTest();
    const bool test_enabled = regs.framebuffer.output_merger.depth_test_enable == 1 ||
                              regs.framebuffer.output_merger.depth_write_enable == 1;
    const auto compare_op = regs.framebuffer.output_merger.depth_test_enable == 1
                                ? regs.framebuffer.output_merger.depth_test_func.Value()
                                : Pica::FramebufferRegs::CompareFunc::Always;

    pipeline_info.state.depth_stencil.depth_test_enable.Assign(test_enabled);
    pipeline_info.state.depth_stencil.depth_compare_op.Assign(compare_op);
    // SyncDepthWriteMask();
    const bool write_enable = (regs.framebuffer.framebuffer.allow_depth_stencil_write != 0 &&
                               regs.framebuffer.output_merger.depth_write_enable);
    pipeline_info.state.depth_stencil.depth_write_enable.Assign(write_enable);
}

void RasterizerVulkan::SetupVertexArray() {
    const auto [vs_input_index_min, vs_input_index_max, vs_input_size] = vertex_info;
    auto [array_ptr, array_offset, invalidate] = stream_buffer.Map(vs_input_size, 16);

    /**
     * The Nintendo 3DS has 12 attribute loaders which are used to tell the GPU
     * how to interpret vertex data. The program firsts sets GPUREG_ATTR_BUF_BASE to the base
     * address containing the vertex array data. The data for each attribute loader (i) can be found
     * by adding GPUREG_ATTR_BUFi_OFFSET to the base address. Attribute loaders can be thought
     * as something analogous to Vulkan bindings. The user can store attributes in separate loaders
     * or interleave them in the same loader.
     **/
    const auto& vertex_attributes = regs.pipeline.vertex_attributes;
    const PAddr base_address = vertex_attributes.GetPhysicalBaseAddress(); // GPUREG_ATTR_BUF_BASE
    const u32 stride_alignment = instance.GetMinVertexStrideAlignment();

    VertexLayout& layout = pipeline_info.state.vertex_layout;
    layout.binding_count = 0;
    layout.attribute_count = 16;
    enable_attributes.fill(false);

    u32 buffer_offset = 0;
    for (const auto& loader : vertex_attributes.attribute_loaders) {
        if (loader.component_count == 0 || loader.byte_count == 0) {
            continue;
        }

        // Analyze the attribute loader by checking which attributes it provides
        u32 offset = 0;
        for (u32 comp = 0; comp < loader.component_count && comp < 12; comp++) {
            const u32 attribute_index = loader.GetComponent(comp);
            if (attribute_index >= 12) {
                // Attribute ids 12, to 15 signify 4, 8, 12 and 16-byte paddings respectively.
                offset = Common::AlignUp(offset, 4);
                offset += (attribute_index - 11) * 4;
                continue;
            }

            const u32 size = vertex_attributes.GetNumElements(attribute_index);
            if (size == 0) {
                continue;
            }

            offset =
                Common::AlignUp(offset, vertex_attributes.GetElementSizeInBytes(attribute_index));

            const u32 input_reg = regs.vs.GetRegisterForAttribute(attribute_index);
            const auto format = vertex_attributes.GetFormat(attribute_index);

            VertexAttribute& attribute = layout.attributes[input_reg];
            attribute.binding.Assign(layout.binding_count);
            attribute.location.Assign(input_reg);
            attribute.offset.Assign(offset);
            attribute.type.Assign(format);
            attribute.size.Assign(size);

            enable_attributes[input_reg] = true;
            offset += vertex_attributes.GetStride(attribute_index);
        }

        const PAddr data_addr =
            base_address + loader.data_offset + (vs_input_index_min * loader.byte_count);
        const u32 vertex_num = vs_input_index_max - vs_input_index_min + 1;
        u32 data_size = loader.byte_count * vertex_num;
#ifdef ENABLE_MM3D_PRESENTATION
        MM3D::InterpolationPerformance::ReadbackScope readback{"vertex data",data_addr,data_size};
#endif
        res_cache.FlushRegion(data_addr, data_size);

        const MemoryRef src_ref = memory.GetPhysicalRef(data_addr);
        if (src_ref.GetSize() < data_size) {
            LOG_ERROR(Render_Vulkan,
                      "Vertex buffer size {} exceeds available space {} at address {:#016X}",
                      data_size, src_ref.GetSize(), data_addr);
        }

        const u8* src_ptr = src_ref.GetPtr();
        u8* dst_ptr = array_ptr + buffer_offset;

        // Align stride up if required by Vulkan implementation.
        const u32 aligned_stride =
            Common::AlignUp(static_cast<u32>(loader.byte_count), stride_alignment);
        if (aligned_stride == loader.byte_count) {
            std::memcpy(dst_ptr, src_ptr, data_size);
        } else {
            for (std::size_t vertex = 0; vertex < vertex_num; vertex++) {
                std::memcpy(dst_ptr + vertex * aligned_stride, src_ptr + vertex * loader.byte_count,
                            loader.byte_count);
            }
        }

        // Create the binding associated with this loader
        VertexBinding& binding = layout.bindings[layout.binding_count];
        binding.binding.Assign(layout.binding_count);
        binding.fixed.Assign(0);
        // Will be adjusted on pipeline build, to keep the info transferable.
        binding.byte_count.Assign(loader.byte_count);

        // Keep track of the binding offsets so we can bind the vertex buffer later
        binding_offsets[layout.binding_count++] = static_cast<u32>(array_offset + buffer_offset);
        buffer_offset += Common::AlignUp(aligned_stride * vertex_num, 4);
    }

    stream_buffer.Commit(buffer_offset);

#ifdef ENABLE_MM3D_PRESENTATION
    glare_vertex_offset.reset();
    const auto& merger=regs.framebuffer.output_merger;
    const auto& loader=vertex_attributes.attribute_loaders[0];
    const auto& uv=vertex_attributes.attribute_loaders[1];
    if(MM3D::CameraMidpoint::PresentPairs() &&
       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL &&
       regs.pipeline.num_vertices==72 && vs_input_index_min==0 && vs_input_index_max==48 &&
       loader.component_count==1 && loader.GetComponent(0)==0 && loader.byte_count==12 &&
       uv.component_count==1 && uv.GetComponent(0)==1 && uv.byte_count==8 &&
       vertex_attributes.GetFormat(0)==Pica::PipelineRegs::VertexAttributeFormat::FLOAT &&
       vertex_attributes.GetNumElements(0)==3 && regs.vs.GetRegisterForAttribute(0)==0 &&
       merger.alphablend_enable && merger.depth_color_mask==3856 &&
       merger.alpha_blending.factor_source_rgb==Pica::FramebufferRegs::BlendFactor::SourceAlpha &&
       merger.alpha_blending.factor_dest_rgb==Pica::FramebufferRegs::BlendFactor::One &&
       merger.alpha_blending.blend_equation_rgb==Pica::FramebufferRegs::BlendEquation::Add &&
       pica.vs_setup.uniforms.f[3].w.ToFloat32()==1.f) {
        const u64 address=u64(base_address)+loader.data_offset;
        if(address<=0xffffffff) {
            const auto src=memory.GetPhysicalRef(static_cast<PAddr>(address));
            MM3D::GlareInterpolation::Points points;
            if(src.GetSize()>=sizeof(points)) {
                std::memcpy(points.data(),src.GetPtr(),sizeof(points));
                if(auto blended=glare_history.Apply(MM3D::guest_frames.load(),
                    regs.texturing.texture0.GetPhysicalAddress(),MM3D::CameraMidpoint::generation.load(),points)) {
                    const auto stride=Common::AlignUp(12u,stride_alignment);
                    auto [dst,offset,unused]=stream_buffer.Map(stride*49,16);
                    for(unsigned i=0;i<49;++i)std::memcpy(dst+i*stride,(*blended)[i].data(),12);
                    stream_buffer.Commit(stride*49);
                    glare_vertex_offset=static_cast<u32>(offset);
                }
            }
        }
    }
    ripple_offsets.reset();
    const auto& color_loader=vertex_attributes.attribute_loaders[1];
    const auto& tex_loader=vertex_attributes.attribute_loaders[2];
    const unsigned ripple_count=vs_input_index_max+1;
    if(MM3D::CameraMidpoint::PresentPairs() &&
       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL &&
       vs_input_index_min==0 && ripple_count>=9 && ripple_count<=257 && (ripple_count-1)%8==0 &&
       regs.pipeline.num_vertices==(ripple_count-1)/8*12 &&
       loader.component_count==1 && loader.GetComponent(0)==0 && loader.byte_count==12 &&
       color_loader.component_count==1 && color_loader.GetComponent(0)==1 && color_loader.byte_count==16 &&
       tex_loader.component_count==1 && tex_loader.GetComponent(0)==2 && tex_loader.byte_count==8 &&
       vertex_attributes.GetFormat(0)==Pica::PipelineRegs::VertexAttributeFormat::FLOAT && vertex_attributes.GetNumElements(0)==3 &&
       vertex_attributes.GetFormat(1)==Pica::PipelineRegs::VertexAttributeFormat::FLOAT && vertex_attributes.GetNumElements(1)==4 &&
       vertex_attributes.GetFormat(2)==Pica::PipelineRegs::VertexAttributeFormat::FLOAT && vertex_attributes.GetNumElements(2)==2 &&
       regs.vs.GetRegisterForAttribute(0)==0 && regs.vs.GetRegisterForAttribute(1)==3 && regs.vs.GetRegisterForAttribute(2)==4 &&
       merger.alphablend_enable && merger.alpha_blending.factor_source_rgb==Pica::FramebufferRegs::BlendFactor::SourceAlpha &&
       merger.alpha_blending.factor_dest_rgb==Pica::FramebufferRegs::BlendFactor::One &&
       merger.alpha_blending.blend_equation_rgb==Pica::FramebufferRegs::BlendEquation::Add) {
        const u64 pa=u64(base_address)+loader.data_offset,ca=u64(base_address)+color_loader.data_offset,
                  ta=u64(base_address)+tex_loader.data_offset;
        if(pa<=0xffffffff && ca<=0xffffffff && ta<=0xffffffff) {
            const auto positions=memory.GetPhysicalRef(PAddr(pa)),colors=memory.GetPhysicalRef(PAddr(ca)),coords=memory.GetPhysicalRef(PAddr(ta));
            if(positions.GetSize()>=ripple_count*12 && colors.GetSize()>=ripple_count*16 && coords.GetSize()>=ripple_count*8) {
                bool valid=true;
                for(unsigned i=0;i+1<ripple_count;++i) {
                    std::array<float,2> uv_value;std::memcpy(uv_value.data(),coords.GetPtr()+i*8,8);
                    valid &= uv_value[0]==(i%2?0.f:1.f) && uv_value[1]==(i%4<2?0.f:1.f);
                }
                if(valid) {
                    MM3D::RippleInterpolation::Mesh mesh;mesh.points.resize(ripple_count);mesh.colors.resize(ripple_count);
                    std::memcpy(mesh.points.data(),positions.GetPtr(),ripple_count*12);
                    std::memcpy(mesh.colors.data(),colors.GetPtr(),ripple_count*16);
                    if(auto half=ripple_history.Apply(MM3D::guest_frames.load(),regs.texturing.texture0.GetPhysicalAddress(),
                                                     MM3D::CameraMidpoint::generation.load(),mesh)) {
                        std::array<u32,2> offsets{};
                        for(unsigned part=0;part<2;++part) {
                            const unsigned size=part?16:12,stride=Common::AlignUp(size,stride_alignment);
                            auto [dst,offset,unused]=stream_buffer.Map(stride*ripple_count,16);
                            for(unsigned i=0;i<ripple_count;++i)std::memcpy(dst+i*stride,
                                part?static_cast<const void*>(half->colors[i].data()):static_cast<const void*>(half->points[i].data()),size);
                            stream_buffer.Commit(stride*ripple_count);offsets[part]=u32(offset);
                        }
                        ripple_offsets=offsets;
                    }
                }
            }
        }
    }
    splash_offsets.reset();splash_blend=false;
    if(MM3D::CameraMidpoint::PresentPairs() &&
       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL &&
       regs.pipeline.num_vertices==6 && vs_input_index_min==0 && vs_input_index_max==4 &&
       loader.component_count==1 && loader.GetComponent(0)==0 && loader.byte_count==12 &&
       color_loader.component_count==1 && color_loader.GetComponent(0)==1 && color_loader.byte_count==16 &&
       tex_loader.component_count==1 && tex_loader.GetComponent(0)==2 && tex_loader.byte_count==8 &&
       vertex_attributes.GetFormat(0)==Pica::PipelineRegs::VertexAttributeFormat::FLOAT && vertex_attributes.GetNumElements(0)==3 &&
       vertex_attributes.GetFormat(1)==Pica::PipelineRegs::VertexAttributeFormat::FLOAT && vertex_attributes.GetNumElements(1)==4 &&
       vertex_attributes.GetFormat(2)==Pica::PipelineRegs::VertexAttributeFormat::FLOAT && vertex_attributes.GetNumElements(2)==2 &&
       regs.vs.GetRegisterForAttribute(0)==0 && regs.vs.GetRegisterForAttribute(1)==3 && regs.vs.GetRegisterForAttribute(2)==4 &&
       merger.alphablend_enable && merger.alpha_blending.factor_source_rgb==Pica::FramebufferRegs::BlendFactor::SourceAlpha &&
       merger.alpha_blending.factor_dest_rgb==Pica::FramebufferRegs::BlendFactor::One &&
       merger.alpha_blending.blend_equation_rgb==Pica::FramebufferRegs::BlendEquation::Add) {
        const u64 pa=u64(base_address)+loader.data_offset,ca=u64(base_address)+color_loader.data_offset,ta=u64(base_address)+tex_loader.data_offset;
        if(pa<=0xffffffff && ca<=0xffffffff && ta<=0xffffffff) {
            const auto p=memory.GetPhysicalRef(PAddr(pa)),c=memory.GetPhysicalRef(PAddr(ca)),t=memory.GetPhysicalRef(PAddr(ta));
            if(p.GetSize()>=60 && c.GetSize()>=80 && t.GetSize()>=40) {
                MM3D::SplashInterpolation::Sprite sprite;
                std::memcpy(sprite.points.data(),p.GetPtr(),60);std::memcpy(sprite.colors.data(),c.GetPtr(),80);std::memcpy(sprite.uv.data(),t.GetPtr(),40);
                if(auto mid=splash_history.Apply(MM3D::guest_frames.load(),regs.texturing.texture0.GetPhysicalAddress(),MM3D::CameraMidpoint::generation.load(),sprite)) {
                    std::array<u32,3> offsets;
                    for(unsigned part=0;part<3;++part) {
                        const unsigned size=part==0?12:part==1?16:8,stride=Common::AlignUp(size,stride_alignment);
                        auto [dst,offset,unused]=stream_buffer.Map(stride*5,16);
                        for(unsigned i=0;i<5;++i)std::memcpy(dst+i*stride,part==0?static_cast<const void*>(mid->sprite.points[i].data()):
                            part==1?static_cast<const void*>(mid->sprite.colors[i].data()):static_cast<const void*>(mid->old_uv[i].data()),size);
                        stream_buffer.Commit(stride*5);offsets[part]=u32(offset);
                    }
                    splash_offsets=offsets;splash_blend=mid->blend;
                }
            }
        }
    }
#endif
    // Assign the rest of the attributes to the last binding
    SetupFixedAttribs();
}

void RasterizerVulkan::SetupFixedAttribs() {
    const auto& vertex_attributes = regs.pipeline.vertex_attributes;
    VertexLayout& layout = pipeline_info.state.vertex_layout;

    auto [fixed_ptr, fixed_offset, _] = stream_buffer.Map(16 * sizeof(Common::Vec4f), 0);
    binding_offsets[layout.binding_count] = static_cast<u32>(fixed_offset);

    // Reserve the last binding for fixed and default attributes
    // Place the default attrib at offset zero for easy access
    static const Common::Vec4f default_attrib{0.f, 0.f, 0.f, 1.f};
    std::memcpy(fixed_ptr, default_attrib.AsArray(), sizeof(Common::Vec4f));

    // Find all fixed attributes and assign them to the last binding
    u32 offset = sizeof(Common::Vec4f);
    for (std::size_t i = 0; i < 16; i++) {
        if (vertex_attributes.IsDefaultAttribute(i)) {
            const u32 reg = regs.vs.GetRegisterForAttribute(i);
            if (!enable_attributes[reg]) {
                const auto& attr = pica.input_default_attributes[i];
                const std::array data = {attr.x.ToFloat32(), attr.y.ToFloat32(), attr.z.ToFloat32(),
                                         attr.w.ToFloat32()};

                const u32 data_size = sizeof(float) * static_cast<u32>(data.size());
                std::memcpy(fixed_ptr + offset, data.data(), data_size);

                VertexAttribute& attribute = layout.attributes[reg];
                attribute.binding.Assign(layout.binding_count);
                attribute.location.Assign(reg);
                attribute.offset.Assign(offset);
                attribute.type.Assign(Pica::PipelineRegs::VertexAttributeFormat::FLOAT);
                attribute.size.Assign(4);

                offset += data_size;
                enable_attributes[reg] = true;
            }
        }
    }

    // Loop one more time to find unused attributes and assign them to the default one
    // If the attribute is just disabled, shove the default attribute to avoid
    // errors if the shader ever decides to use it.
    for (u32 i = 0; i < 16; i++) {
        if (!enable_attributes[i]) {
            VertexAttribute& attribute = layout.attributes[i];
            attribute.binding.Assign(layout.binding_count);
            attribute.location.Assign(i);
            attribute.offset.Assign(0);
            attribute.type.Assign(Pica::PipelineRegs::VertexAttributeFormat::FLOAT);
            attribute.size.Assign(4);
        }
    }

    // Define the fixed+default binding
    VertexBinding& binding = layout.bindings[layout.binding_count];
    binding.binding.Assign(layout.binding_count++);
    binding.fixed.Assign(1);
    binding.byte_count.Assign(offset);

    stream_buffer.Commit(offset);
}

bool RasterizerVulkan::SetupVertexShader() {
    MICROPROFILE_SCOPE(Vulkan_VS);
    return pipeline_cache.UseProgrammableVertexShader(regs, pica.vs_setup,
                                                      pipeline_info.state.vertex_layout);
}

bool RasterizerVulkan::SetupGeometryShader() {
    MICROPROFILE_SCOPE(Vulkan_GS);

    if (regs.pipeline.use_gs != Pica::PipelineRegs::UseGS::No) {
        LOG_ERROR(Render_Vulkan, "Accelerate draw doesn't support geometry shader");
        return false;
    }

    // Enable the quaternion fix-up geometry-shader only if we are actually doing per-fragment
    // lighting and care about proper quaternions. Otherwise just use standard vertex+fragment
    // shaders. We also don't need a geometry shader if the barycentric extension is supported,
    // but that will be decided later as the GS config needs to be cached anyways.
    if (regs.lighting.disable) {
        pipeline_cache.UseTrivialGeometryShader();
        return true;
    }

    return pipeline_cache.UseFixedGeometryShader(regs);
}

bool RasterizerVulkan::AccelerateDrawBatch(bool is_indexed) {
    if (regs.pipeline.use_gs != Pica::PipelineRegs::UseGS::No) {
        if (regs.pipeline.gs_config.mode != Pica::PipelineRegs::GSMode::Point) {
            return false;
        }
        if (regs.pipeline.triangle_topology != Pica::PipelineRegs::TriangleTopology::Shader) {
            return false;
        }
    }

    pipeline_info.state.rasterization.topology.Assign(regs.pipeline.triangle_topology);
    if (regs.pipeline.triangle_topology == TriangleTopology::Fan &&
        !instance.IsTriangleFanSupported()) {
        LOG_DEBUG(Render_Vulkan,
                  "Skipping accelerated draw with unsupported triangle fan topology");
        return false;
    }

    // Vertex data setup might involve scheduler flushes so perform it
    // early to avoid invalidating our state in the middle of the draw.
    vertex_info = AnalyzeVertexArray(is_indexed, instance.GetMinVertexStrideAlignment());
    if (vertex_info.Invalid()) {
        // Do not draw anything if the vertex array is invalid.
        return true;
    }
    SetupVertexArray();

    if (!SetupVertexShader()) {
        return false;
    }
    if (!SetupGeometryShader()) {
        return false;
    }

    return Draw(true, is_indexed);
}

bool RasterizerVulkan::AccelerateDrawBatchInternal(bool is_indexed, std::optional<u32> vertex_count) {
    if (is_indexed && !scheduler.ReplayBatchingEnabled()) {
        SetupIndexArray();
    }

    const bool wait_built = !async_shaders || regs.pipeline.num_vertices <= 6;
    if (!pipeline_cache.BindPipeline(pipeline_info, wait_built)) {
        return true;
    }

    const DrawParams params = {
        .vertex_count = vertex_count.value_or(regs.pipeline.num_vertices),
        .vertex_offset = -static_cast<s32>(vertex_info.vs_input_index_min),
        .binding_count = pipeline_info.state.vertex_layout.binding_count,
        .bindings = binding_offsets,
        .is_indexed = is_indexed,
    };

    scheduler.Record([params, buffers = vertex_buffers, index_buffer = stream_buffer.Handle(),
                      index_offset = replay_index_offset, index_type = replay_index_type](vk::CommandBuffer cmdbuf) {
        std::array<vk::DeviceSize, 16> offsets;
        std::transform(params.bindings.begin(), params.bindings.end(), offsets.begin(),
                       [](u32 offset) { return static_cast<vk::DeviceSize>(offset); });
        cmdbuf.bindVertexBuffers(0, params.binding_count, buffers.data(), offsets.data());
        if (params.is_indexed) {
            cmdbuf.bindIndexBuffer(index_buffer, index_offset, index_type);
            cmdbuf.drawIndexed(params.vertex_count, 1, 0, params.vertex_offset, 0);
        } else {
            cmdbuf.draw(params.vertex_count, 1, 0, 0);
        }
    });

    return true;
}

void RasterizerVulkan::SetupIndexArray() {
    const bool index_u8 = regs.pipeline.index_array.format == 0;
    const bool native_u8 = index_u8 && instance.IsIndexTypeUint8Supported();
    const u32 index_buffer_size = regs.pipeline.num_vertices * (native_u8 ? 1 : 2);
    const vk::IndexType index_type = native_u8 ? vk::IndexType::eUint8EXT : vk::IndexType::eUint16;

    const u8* index_data =
        memory.GetPhysicalPointer(regs.pipeline.vertex_attributes.GetPhysicalBaseAddress() +
                                  regs.pipeline.index_array.offset);

    auto [index_ptr, index_offset, _] = stream_buffer.Map(index_buffer_size, 2);

    if (index_u8 && !native_u8) {
        u16* index_ptr_u16 = reinterpret_cast<u16*>(index_ptr);
        for (u32 i = 0; i < regs.pipeline.num_vertices; i++) {
            index_ptr_u16[i] = index_data[i];
        }
    } else {
        std::memcpy(index_ptr, index_data, index_buffer_size);
    }

    stream_buffer.Commit(index_buffer_size);
    replay_index_offset = index_offset;
    replay_index_type = index_type;

    // AccelerateDrawBatchInternal binds the captured index range with its draw.
}

void RasterizerVulkan::DrawTriangles() {
    if (vertex_batch.empty()) {
        return;
    }

    pipeline_info.state.rasterization.topology.Assign(Pica::PipelineRegs::TriangleTopology::List);
    pipeline_info.state.vertex_layout = software_layout;

    pipeline_cache.UseTrivialVertexShader();
    pipeline_cache.UseTrivialGeometryShader();

    Draw(false, false);
}

bool RasterizerVulkan::Draw(bool accelerate, bool is_indexed) {
    MICROPROFILE_SCOPE(Vulkan_Drawing);
    bool cpu_interpolation = false;
#ifdef ENABLE_MM3D_PRESENTATION
    std::optional<MM3D::DungeonMapInterpolation::Identity> dungeon_map_identity;
    std::optional<MM3D::DungeonMapInterpolation::Window> dungeon_window;
    std::optional<MM3D::EffectCapture::Draw> dungeon_map_capture;
    bool gameplay_radar=false;
    const bool dungeon_map_candidate=[&] {
        if(pica.vs_setup.GetProgramCodeHash()!=0x89b1ab98da3d9241ULL||
           pica.vs_setup.uniforms.f[3].w.ToFloat32()!=1)return false;
        if(const auto stamp=MM3D::DungeonMapInterpolation::CurrentStamp(MM3D::guest_frames.load(),
            MM3D::LinkPoseCapture::interpolation_generation.load())) {
            dungeon_map_identity=stamp->identity;
            dungeon_window=stamp->window;
        }
        if (auto radar=MM3D::GpuInterpolation::GameplayRadar(regs,MM3D::guest_frames.load(),
                MM3D::LinkPoseCapture::interpolation_generation.load())) {
            gameplay_radar=true;
            dungeon_map_identity=radar;
            dungeon_window.reset();
        }
        MM3D::CameraMidpoint::Matrix projection{},model=MM3D::CameraMidpoint::Identity();
        for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)projection[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
        for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)model[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
        MM3D::GlareInterpolation::Tev tev{};const auto stages=regs.texturing.GetTevStages();
        for(unsigned i=0;i<6;++i)tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,
            stages[i].ops_raw,stages[i].const_color,stages[i].scales_raw};
        return MM3D::DungeonMapInterpolation::ScreenDraw(pica.vs_setup.GetProgramCodeHash(),
            pica.vs_setup.GetSwizzleDataHash(),accelerate?u32(regs.pipeline.num_vertices):vertex_batch.size(),projection,model,tev);
    }();
    const bool dungeon_map_draw=!accelerate&&dungeon_map_candidate&&dungeon_map_identity&&MM3D::CameraMidpoint::PresentPairs();
    bool world_glare_material = false;
    const bool glare_material=[&] {
        if(!MM3D::CameraMidpoint::PresentPairs() ||
           !MM3D::GlareInterpolation::ScreenVertexCount(regs.pipeline.num_vertices) ||
           pica.vs_setup.GetProgramCodeHash()!=0x89b1ab98da3d9241ULL ||
           pica.vs_setup.GetSwizzleDataHash()!=0x6f0b398b1fc186a9ULL)return false;
        MM3D::CameraMidpoint::Matrix projection{},model=MM3D::CameraMidpoint::Identity();
        for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)projection[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
        for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)model[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
        MM3D::GlareInterpolation::Tev tev{};const auto stages=regs.texturing.GetTevStages();
        for(unsigned i=0;i<6;++i)tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,
            stages[i].ops_raw,stages[i].const_color,stages[i].scales_raw};
        if (projection[3][3] == 0) {
            world_glare_material = regs.pipeline.num_vertices == 72 &&
                regs.pipeline.triangle_topology == Pica::PipelineRegs::TriangleTopology::Strip &&
                regs.vs.max_input_attribute_index == 1 && regs.vs.GetRegisterForAttribute(0) == 0 &&
                regs.vs.GetRegisterForAttribute(1) == 4 && regs.texturing.texture0.width == 128 &&
                regs.texturing.texture0.height == 128 && MM3D::GlareInterpolation::GlareMaterial(tev);
            return false;
        }
        return MM3D::GlareInterpolation::ScreenDraw(projection,model,tev,regs.pipeline.num_vertices);
    }();
    // Map quads use shaded vertices in both user modes. Retain them for
    // replay independently of the CPU shader-input cache.
    cpu_interpolation = !accelerate && MM3D::CameraMidpoint::ReplayEnabled() &&
        (MM3D::CpuInterpolation::Enabled() || pica.CanReplayCpuVertices() || dungeon_map_draw || glare_material ||
         (message_glyphs.page && message_glyphs.frame == MM3D::guest_frames.load()));
    if (MM3D::CameraMidpoint::PresentPairs()) {
        const unsigned fps=MM3D::InterpolationRate::Target();
        const float display=MM3D::InterpolationRate::display_hz.load();
        frame_rate_plan=rate_clock.Next(MM3D::guest_frames.load(),Settings::values.use_vsync.GetValue() ?
            std::min(fps,unsigned(std::clamp(std::lround(display),30l,120l))) : fps);
    }
    const unsigned samples=MM3D::CameraMidpoint::PresentPairs() ?
        std::max(1u,frame_rate_plan.IntermediateCount()) : 1;
    const auto phase_for=[&](unsigned slot) {
        return MM3D::CameraMidpoint::PresentPairs() && frame_rate_plan.IntermediateCount() ?
            frame_rate_plan.phases[slot] : .5f;
    };
    const bool replay_world = accelerate || (cpu_interpolation && pica.CanReplayCpuVertices());
    MM3D::InterpolationPerformance::Scope performance_draw{MM3D::InterpolationPerformance::Part::Draw};
    MM3D::Profiles::ClearDrawTexcoordBounds();
    const auto midpoint_background = [&] {
        const auto& fb=regs.framebuffer.framebuffer;
        return midpoint_color_clears.Background(MM3D::guest_frames.load(),
            fb.GetColorBufferPhysicalAddress(),fb.GetWidth(),fb.GetHeight(),
            fb.color_format==Pica::FramebufferRegs::ColorFormat::RGBA8);
    };
    const auto sample_layer=[&](MM3D::PromptLayer* primary,unsigned slot,bool hud) {
        if(!slot)return primary;
        auto& sample=extra_samples.at(slot-1)[hud];
        if (!sample.layer) {
            sample.layer = std::make_unique<MM3D::PromptLayer>(instance, scheduler, renderpass_cache, true);
            // Begin uses the layer profile to clear HUD coverage to transparent.
            // Every sample must composite like the first one.
            sample.layer->profile = primary->profile;
        }
        const auto frame=MM3D::guest_frames.load();
        if(sample.frame!=frame){
            if (hud)
                sample.layer->NextFrame();
            else
                sample.layer->NextFrame(midpoint_background());
            sample.frame=frame;
        }
        return sample.layer.get();
    };
#endif
    SyncDrawState();

    const bool shadow_rendering = regs.framebuffer.IsShadowRendering();
    const bool has_stencil = regs.framebuffer.HasStencil();

    const bool write_color_fb = shadow_rendering || pipeline_info.GetFinalColorWriteMask(instance);
    const bool write_depth_fb = pipeline_info.IsDepthWriteEnabled();
    const bool using_color_fb =
        regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress() != 0 && write_color_fb;
#ifdef ENABLE_MM3D_PRESENTATION
    if(using_color_fb) {
        const auto& fb=regs.framebuffer.framebuffer;
        const auto address=fb.GetColorBufferPhysicalAddress();
        midpoint_scene_copies.InvalidatePadded(address,u64(address)+u64(fb.GetWidth())*
            fb.GetHeight()*Pica::FramebufferRegs::BytesPerColorPixel(fb.color_format));
    }
#endif
    // The world depth remains attached for the first screen-space draw when
    // post-processing is enabled, so the effect can run before the HUD.
    bool dof_depth=false;
#ifdef ENABLE_MM3D_PRESENTATION
    dof_depth=(MM3D::DepthOfField::enabled.load() || MM3D::AmbientOcclusion::enabled.load()) && using_color_fb && !shadow_rendering &&
        MM3D::Widescreen::IsTopViewport(regs.rasterizer.GetViewportRect().GetWidth(),
                                     regs.rasterizer.GetViewportRect().GetHeight());
#endif
    const bool using_depth_fb =
        !shadow_rendering && regs.framebuffer.framebuffer.GetDepthBufferPhysicalAddress() != 0 &&
        (dof_depth || write_depth_fb || regs.framebuffer.output_merger.depth_test_enable != 0 ||
         (has_stencil && pipeline_info.state.depth_stencil.stencil_test_enable));

    const auto fb_helper = res_cache.GetFramebufferSurfaces(using_color_fb, using_depth_fb);
    const Framebuffer* framebuffer = fb_helper.Framebuffer();
    if (!framebuffer->Handle()) {
        return true;
    }

    pipeline_info.state.attachments.color = framebuffer->Format(SurfaceType::Color);
    pipeline_info.state.attachments.depth = framebuffer->Format(SurfaceType::Depth);

    // Update scissor uniforms
    const auto [scissor_x1, scissor_y2, scissor_x2, scissor_y1] = fb_helper.Scissor();
    if (fs_data.scissor_x1 != scissor_x1 || fs_data.scissor_x2 != scissor_x2 ||
        fs_data.scissor_y1 != scissor_y1 || fs_data.scissor_y2 != scissor_y2) {

        fs_data.scissor_x1 = scissor_x1;
        fs_data.scissor_x2 = scissor_x2;
        fs_data.scissor_y1 = scissor_y1;
        fs_data.scissor_y2 = scissor_y2;
        fs_data_dirty = true;
    }

    // Sync and bind the texture surfaces
#ifdef ENABLE_MM3D_PRESENTATION
    // MM3D uses a 480x400 top viewport (the display itself is 240x400). Compress its display-X
    // clip coordinate before clipping: perspective draws reveal more world,
    // while orthographic UI recovers its proportions in the 16:9 compositor.
    const auto wide_viewport=regs.rasterizer.GetViewportRect();
    const bool wide_top=MM3D::Widescreen::Active() && !shadow_rendering && using_color_fb &&
        MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight());
    std::optional<unsigned> lens_kind,letterbox_kind;
    bool iris_draw=false;
    MM3D::LensInterpolation::Values lens_values{};
    if(!shadow_rendering && using_color_fb &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
       (regs.pipeline.num_vertices==18 || regs.pipeline.num_vertices==4 || regs.pipeline.num_vertices==13) &&
       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL) {
        MM3D::LensInterpolation::Material material;
        const auto& b=pipeline_info.state.blending;
        const auto& ds=pipeline_info.state.depth_stencil;
        const auto& di=pipeline_info.dynamic_info;
        const auto& textures=regs.texturing.main_config;
        material.state={unsigned(b.blend_enable),unsigned(b.src_color_blend_factor.Value()),
            unsigned(b.dst_color_blend_factor.Value()),unsigned(b.color_blend_eq.Value()),
            unsigned(b.color_write_mask),unsigned(ds.depth_test_enable),unsigned(ds.stencil_test_enable)};
        material.stencil={unsigned(ds.stencil_test_enable),unsigned(ds.stencil_compare_op.Value()),
            di.stencil_reference,di.stencil_compare_mask,di.stencil_write_mask,
            unsigned(ds.stencil_fail_op.Value()),unsigned(ds.stencil_depth_fail_op.Value()),unsigned(ds.stencil_pass_op.Value())};
        const auto& alpha=regs.framebuffer.output_merger.alpha_test;
        material.alpha={unsigned(alpha.enable),unsigned(alpha.func.Value()),unsigned(alpha.ref)};
        material.textures=unsigned(textures.texture0_enable)|(unsigned(textures.texture1_enable)<<1)|(unsigned(textures.texture2_enable)<<2);
        material.depth_write=bool(ds.depth_write_enable);
        const auto stages=regs.texturing.GetTevStages();
        for(unsigned i=0;i<6;++i)material.tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,
            stages[i].ops_raw,stages[i].const_color,stages[i].scales_raw};
        for(unsigned r=0;r<96;++r)for(unsigned c=0;c<4;++c)lens_values[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
        if(regs.pipeline.num_vertices==18)lens_kind=MM3D::LensInterpolation::Identify(lens_values,material);
        else if(regs.pipeline.num_vertices==13)
            iris_draw=MM3D::IrisInterpolation::Matches(lens_values,material,
                regs.texturing.texture0.width,regs.texturing.texture0.height);
        else letterbox_kind=MM3D::LetterboxInterpolation::Identify(lens_values,material);
    }
    // The iris is submitted as immediate geometry and has no saved shader inputs.
    if(iris_draw && !accelerate && MM3D::CameraMidpoint::ReplayEnabled())cpu_interpolation=true;
    const bool replay_geometry = accelerate || cpu_interpolation;
    const auto layout_row=[&](unsigned r) {
        std::array<float,4> result{};
        for(unsigned c=0;c<4;++c)result[c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
        return result;
    };
    const auto& texture_enable=regs.texturing.main_config;
    const unsigned photo_frame=using_color_fb && !shadow_rendering && !write_depth_fb &&
        MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
        !texture_enable.texture0_enable && !texture_enable.texture1_enable && !texture_enable.texture2_enable ?
        MM3D::WidescreenProbe::PhotoFramePane(pica.vs_setup.GetProgramCodeHash(),pica.vs_setup.GetSwizzleDataHash(),
            regs.pipeline.num_vertices,0,layout_row):0;
    bool wide_bypass=false;
    if(wide_top && regs.pipeline.num_vertices<=24 && !write_depth_fb) {
        const auto& textures=regs.texturing.main_config;
        const auto& merger=regs.framebuffer.output_merger;
        const auto scissor=fb_helper.Scissor();
        const MM3D::WidescreenProbe::Draw draw{pica.vs_setup.GetProgramCodeHash(),
            pica.vs_setup.GetSwizzleDataHash(),u32(regs.pipeline.num_vertices),
            unsigned(wide_viewport.GetWidth()),unsigned(wide_viewport.GetHeight()),
            unsigned(textures.texture0_enable)|(unsigned(textures.texture1_enable)<<1)|(unsigned(textures.texture2_enable)<<2),
            unsigned(merger.alpha_blending.factor_source_rgb.Value())|
                (unsigned(merger.alpha_blending.factor_dest_rgb.Value())<<4)|
                (unsigned(merger.alpha_blending.blend_equation_rgb.Value())<<8)|
                (unsigned(merger.alphablend_enable)<<16),u32(merger.depth_color_mask)};
        wide_bypass=MM3D::WidescreenProbe::Observe(draw,
            {int(scissor.left),int(scissor.top),int(scissor.right),int(scissor.bottom)});
        if(wide_bypass) {
            const auto glow_hash = [&](unsigned unit) -> u64 {
                const auto& tex = regs.texturing;
                const auto& cfg = unit == 0 ? tex.texture0 : tex.texture1;
                const auto format = unit == 0 ? tex.texture0_format.Value() : tex.texture1_format.Value();
                if (cfg.width != 32 || cfg.height != 32 || format != Pica::TexturingRegs::TextureFormat::IA8)
                    return 0;
                constexpr u32 bytes = 32 * 32 * 2;
                const auto ref = memory.GetPhysicalRef(cfg.GetPhysicalAddress());
                if (!ref || ref.GetSize() < bytes) return 0;
                return Common::CityHash64(reinterpret_cast<const char*>(ref.GetPtr()), bytes);
            };
            if(MM3D::WidescreenProbe::LocalLayoutPane(draw.shader,draw.swizzle,draw.vertices,draw.textures,
                                                      layout_row(10),layout_row(11),layout_row(12)) ||
               (MM3D::NativeMenuRate::scene==MM3D::NativeMenuRate::Scene::Notebook &&
                MM3D::WidescreenProbe::NotebookFadeBatch(draw,layout_row)) ||
               photo_frame || MM3D::WidescreenProbe::TatlGlow(draw,glow_hash))
                wide_bypass=false;
        }
    }
    // All three lens passes must cover the same full viewport. Compressing
    // only the stencil masks leaves visible-state strips beside the purple cover.
    wide_bypass |= lens_kind.has_value();
    const float wide_scale=wide_top && !wide_bypass?MM3D::Widescreen::HorizontalScale:1.f;
    // Depth testing is a provisional world-draw filter, not a verified camera identity.
    // Keep zoom independent of the widescreen checkbox and exclude shadow/offscreen layouts.
    const auto& depth = regs.framebuffer.output_merger;
    const bool zoom_world = MM3D::Widescreen::supported_layout.load() &&
        !shadow_rendering && using_color_fb && !wide_bypass &&
        MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(), wide_viewport.GetHeight()) &&
        depth.depth_test_enable != 0 &&
        depth.depth_test_func != Pica::FramebufferRegs::CompareFunc::Always &&
        depth.depth_test_func != Pica::FramebufferRegs::CompareFunc::Never;
    const float zoom_scale = zoom_world ?
        1.f / std::clamp(MM3D::Widescreen::camera_zoom_out.load(), 1.f, 1.5f) : 1.f;
    if(vs_data.clip_scale_x != zoom_scale || vs_data.clip_scale_y != wide_scale * zoom_scale) {
        vs_data.clip_scale_x = zoom_scale;
        vs_data.clip_scale_y = wide_scale * zoom_scale;
        vs_data_dirty = true;
    }
    if(wide_top) ++MM3D::Widescreen::frame_corrected_draws;
    MM3D::Textures::hide_current_draw = false;
    mm3d_draw_profiles.clear();
    panel_excluded = false;
    panel_draw_identities.clear();
    std::optional<std::array<float,4>> native_uv_bounds;
    if (accelerate) {
        Pica::VertexLoader loader(memory, regs.pipeline);
        Pica::AttributeBuffer input{}, defaults{};
        float min_x=1.f,min_y=1.f,max_x=0.f,max_y=0.f;
        const u32 attr_reg=regs.vs.GetRegisterForAttribute(1); // conventional texture0 input
        for (u32 i=vertex_info.vs_input_index_min; i<=vertex_info.vs_input_index_max; ++i) {
            loader.LoadVertex(regs.pipeline.vertex_attributes.GetPhysicalBaseAddress(), i, i, input, defaults);
            min_x=std::min(min_x,input[attr_reg][0].ToFloat32()); min_y=std::min(min_y,input[attr_reg][1].ToFloat32());
            max_x=std::max(max_x,input[attr_reg][0].ToFloat32()); max_y=std::max(max_y,input[attr_reg][1].ToFloat32());
        }
        if (max_x>=min_x && max_y>=min_y) {
            native_uv_bounds=std::array{min_x,min_y,max_x,max_y};
            MM3D::Profiles::SetDrawTexcoordBounds(min_x,min_y,max_x,max_y);
        }
    } else if (!vertex_batch.empty()) {
        float min_x=1.f,min_y=1.f,max_x=0.f,max_y=0.f;
        for (const auto& v:vertex_batch) { min_x=std::min(min_x,v.tex_coord0.x); min_y=std::min(min_y,v.tex_coord0.y); max_x=std::max(max_x,v.tex_coord0.x); max_y=std::max(max_y,v.tex_coord0.y); }
        if(max_x>=min_x && max_y>=min_y)native_uv_bounds=std::array{min_x,min_y,max_x,max_y};
        MM3D::Profiles::SetDrawTexcoordBounds(min_x,min_y,max_x,max_y);
    }
    MM3D::Minimap::marker_draw=false;
#endif
    SyncTextureUnits(framebuffer);
    SyncUtilityTextures(framebuffer);
#ifdef ENABLE_MM3D_PRESENTATION
    const bool use_pause=pause_draw[0]||pause_draw[1]||pause_draw[2]||pause_draw[3];
    const auto inventory_owner=MM3D::InventoryInterpolation::Owner(MM3D::guest_frames.load(),
        MM3D::LinkPoseCapture::interpolation_generation.load());
    const bool padded_scene_copy=[&] {
        if(!MM3D::CameraMidpoint::PresentPairs() || !replay_geometry || shadow_rendering ||
           !using_color_fb || use_pause ||
           !MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) ||
           pica.vs_setup.GetProgramCodeHash()!=0x89b1ab98da3d9241ULL ||
           pica.vs_setup.GetSwizzleDataHash()!=0x6f0b398b1fc186a9ULL)return false;
        const auto frame=MM3D::guest_frames.load();
        const auto& row=pica.vs_setup.uniforms.f[3];
        const bool ortho=row.x.ToFloat32()==0 && row.y.ToFloat32()==0 &&
            row.z.ToFloat32()==0 && row.w.ToFloat32()==1;
        const auto& blend=pipeline_info.state.blending;
        const auto& textures=regs.texturing.main_config;
        const unsigned texture_mask=unsigned(textures.texture0_enable)|
            (unsigned(textures.texture1_enable)<<1)|(unsigned(textures.texture2_enable)<<2);
        using BF=Pica::FramebufferRegs::BlendFactor;
        const bool opaque=blend.blend_enable && blend.src_color_blend_factor==BF::One &&
            blend.dst_color_blend_factor==BF::Zero &&
            blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add && blend.color_write_mask==15;
        if(!MM3D::ScreenShrink::native_normalized.load() || !ortho || !opaque ||
           regs.pipeline.num_vertices!=4 || texture_mask!=1 || !native_uv_bounds ||
           !midpoint_scene_clear.Pending(frame) ||
           midpoint_scene_clear.target!=regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress() ||
           pipeline_info.state.depth_stencil.depth_test_enable ||
           regs.framebuffer.output_merger.alpha_test.enable ||
           regs.texturing.texture0.type!=Pica::TexturingRegs::TextureConfig::Texture2D ||
           !midpoint_scene_copies.PaddedTextureContains(frame,
               regs.texturing.texture0.GetPhysicalAddress(),regs.texturing.texture0.width,
               regs.texturing.texture0.height,
               regs.texturing.texture0_format==Pica::TexturingRegs::TextureFormat::RGBA8))return false;
        const auto stages=regs.texturing.GetTevStages();
        for(unsigned i=0;i<stages.size();++i) {
            const auto& stage=stages[i];
            if(stage.sources_raw!=(i?0x0fff0fffU:0x0ee30ee3U) || stage.modifiers_raw ||
               stage.ops_raw || stage.scales_raw || stage.const_color!=(i?0xffffffffU:0U))return false;
        }
        MM3D::CameraMidpoint::Matrix projection{},model=MM3D::CameraMidpoint::Identity();
        for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c) {
            projection[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
            if(r<3)model[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
        }
        return MM3D::CameraMidpoint::NormalizedShrinkMesh(projection,model,*native_uv_bounds);
    }();
    // This texture already contains the widescreen-corrected scene and HUD.
    // A second clip correction squeezes only native frames: midpoint replay
    // omits this redundant copy. Keep both presentations at the same width.
    if(padded_scene_copy && (vs_data.clip_scale_x!=1.f || vs_data.clip_scale_y!=1.f)) {
        vs_data.clip_scale_x=vs_data.clip_scale_y=1.f;
        vs_data_dirty=true;
    }
    using AtlasBF=Pica::FramebufferRegs::BlendFactor;
    const auto& atlas_blend=pipeline_info.state.blending;
    const bool atlas_supported=!shadow_rendering &&
        !pipeline_info.state.depth_stencil.stencil_test_enable && !write_depth_fb &&
        (!pipeline_info.state.depth_stencil.depth_test_enable ||
         pipeline_info.state.depth_stencil.depth_compare_op==Pica::FramebufferRegs::CompareFunc::Always) &&
        atlas_blend.blend_enable && atlas_blend.src_color_blend_factor==AtlasBF::SourceAlpha &&
        atlas_blend.dst_color_blend_factor==AtlasBF::OneMinusSourceAlpha &&
        atlas_blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add &&
        (atlas_blend.color_write_mask&7)==7 && regs.lighting.disable.Value()!=0 &&
        regs.texturing.texture0.type==Pica::TexturingRegs::TextureConfig::Texture2D;
    std::erase_if(mm3d_draw_profiles,[&](const auto& p){
        if(p.atlas_selection && !atlas_supported) { ++MM3D::prompt_unsupported; return true; }
        return false;
    });
    MM3D::Atlas::Uniforms guest_regions;
    // Overlapping guest groups use the first match, so the same pixels are never drawn twice.
    std::erase_if(mm3d_draw_profiles,[&](const auto& p){
        if(!p.atlas_selection || p.presentation) return false;
        MM3D::Atlas::Uniforms mask;
        if(!MM3D::Atlas::Build(p,mask) || MM3D::Atlas::Overlaps(guest_regions,mask)) {++MM3D::prompt_unsupported;return true;}
        auto combined=guest_regions;
        for(int i=0;i<mask.info[0];++i) if(!MM3D::Atlas::Add(combined,mask.regions[i])) {++MM3D::prompt_unsupported;return true;}
        guest_regions=combined;return false;
    });
    // The two tagged shapes come from the Hud2 hook. A layout batch may
    // contain several sprites; enable the variant if any descriptor uses one.
    int hud_flags=0;
    const auto photo_interior=[&](const auto& x,const auto& y) {
        const auto vp=fb_helper.Viewport();
        const auto px=layout_row(0),py=layout_row(1);
        const float sx=vp.width*.5f*vs_data.clip_scale_x;
        const float sy=vp.height*.5f*vs_data.clip_scale_y*(vs_data.flip_viewport?-1.f:1.f);
        return MM3D::WidescreenProbe::PhotoInterior(x,y,vp.x+vp.width*.5f+sx*px[0],
            vp.y+vp.height*.5f+sy*py[0],sx*px[2],sy*py[3]);
    };
    if(photo_frame) {
        guest_regions.hud.shape[0]=photo_interior(layout_row(photo_frame+1),layout_row(photo_frame+2));
        guest_regions.hud.shape[1]=guest_regions.hud.shape[0];
        hud_flags|=MM3D::Atlas::PhotoFrameMask;
    }
    const auto& tex0=regs.texturing.texture0;
    if(dungeon_map_candidate && dungeon_window && using_color_fb &&
       MM3D::NativeMenuRate::scene==MM3D::NativeMenuRate::Scene::Map &&
       regs.texturing.main_config.texture0_enable && !(tex0.width==128 && tex0.height==64)) {
        // ScreenDraw verifies the rotated native 400x240 projection. Map the
        // fixed parchment bounds into the same Vulkan viewport as the floor.
        const auto vp=fb_helper.Viewport();
        const float dx=-vp.height*vs_data.clip_scale_y*(vs_data.flip_viewport?-1.f:1.f)/400.f;
        const float dy=-vp.width*vs_data.clip_scale_x/240.f;
        const auto fx=[&](float y){return vp.x+vp.width*.5f+(y-120.f)*dy;};
        const auto fy=[&](float x){return vp.y+vp.height*.5f+(x-200.f)*dx;};
        const auto [l,r,t,b]=*dungeon_window;
        const float width=MM3D::DungeonMapInterpolation::edge_fade.load();
        const float top=std::max(0.f,t),bottom=std::min(240.f,b);
        if(width>0 && dx!=0 && dy!=0 && r>l && bottom>top) {
            guest_regions.hud.shape[0]={std::min(fx(top),fx(bottom)),std::min(fy(l),fy(r)),
                                        std::max(fx(top),fx(bottom)),std::max(fy(l),fy(r))};
            guest_regions.hud.shape[1]={1.f/std::abs(width*dy),1.f/std::abs(width*dx),0,0};
            hud_flags|=16384;
        }
    }
    const auto count=unsigned(regs.pipeline.num_vertices);
    const bool arrow_sheet=tex0.width==512 && tex0.height==512 &&
        regs.texturing.texture0_format==Pica::TexturingRegs::TextureFormat::ETC1A4;
    const bool notebook_pictograms=tex0.width==256 && tex0.height==128 &&
        regs.texturing.texture0_format==Pica::TexturingRegs::TextureFormat::RGBA4 &&
        MM3D::NativeMenuRate::scene==MM3D::NativeMenuRate::Scene::Notebook;
    if(using_color_fb && regs.texturing.main_config.texture0_enable && (arrow_sheet || notebook_pictograms) &&
       count && count<=96 && count%6==0 && pica.vs_setup.GetProgramCodeHash()==0x9b343fea686d98e0ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0xac22b79e29209c01ULL) {
        const auto& rows=pica.vs_setup.uniforms.f;
        for(unsigned q=0;q<count/6;++q) {
            const float uv=rows[10+4*q].z.ToFloat32();
            if(!(uv>=10+4*(count/6) && uv<=94) || uv!=std::floor(uv))continue;
            const auto& u=rows[unsigned(uv)];
            const auto& v=rows[unsigned(uv)+1];
            if(notebook_pictograms) {
                // The location pennant is a 16px Pictogram frame, beside the clock and below digit 0.
                if(u.y.ToFloat32()==96.f/256 && v.y.ToFloat32()==80.f/128 &&
                   u.w.ToFloat32()==16.f/256 && v.z.ToFloat32()==16.f/128)
                    hud_flags|=MM3D::Atlas::NotebookFlagMask;
                continue;
            }
            const auto near=[](float unit,float texels){return std::abs(unit*512-texels)<.02f;};
            if(near(u.w.ToFloat32(),42) && near(v.z.ToFloat32(),42) && near(v.y.ToFloat32(),252)) {
                if(near(u.y.ToFloat32(),0))hud_flags|=MM3D::Atlas::FireArrowMask;
                if(near(u.y.ToFloat32(),42))hud_flags|=MM3D::Atlas::IceArrowMask;
            }
        }
    }
    if(using_color_fb && regs.texturing.main_config.texture0_enable &&
       tex0.width==512 && tex0.height==256 &&
       regs.texturing.texture0_format==Pica::TexturingRegs::TextureFormat::ETC1A4 && count<=16*6 && count%6==0 &&
       pica.vs_setup.GetProgramCodeHash()==0x9b343fea686d98e0ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0xac22b79e29209c01ULL) {
        const auto& rows=pica.vs_setup.uniforms.f;
        for(unsigned q=0;q<count/6;++q) {
            const float row=rows[10+q*4].z.ToFloat32();
            if(!(row>=0 && row<95) || row!=std::floor(row))continue;
            const auto& u=rows[unsigned(row)];
            const auto& v=rows[unsigned(row)+1];
            const float x=u.y.ToFloat32(),width=u.w.ToFloat32();
            const float quad_width=rows[11+q*4].w.ToFloat32();
            const float quad_height=rows[12+q*4].z.ToFloat32();
            int icon_cell=0;
            if(x==456.f/512 && MM3D::ItemShadow::MatchesCell(MM3D::ItemShadow::Rupee,width,v.z.ToFloat32())) {
                for(int gem=0;gem<3;++gem)
                    if(v.y.ToFloat32()==(24+18*gem)/256.f)icon_cell=256<<gem;
            } else if(x==456.f/512 && v.y.ToFloat32()==96.f/256 &&
                      MM3D::ItemShadow::MatchesCell(MM3D::ItemShadow::Key,width,v.z.ToFloat32())) {
                icon_cell=8192;
            } else if(x==488.f/512 && std::abs(width*512-24)<.02f &&
                      std::abs(v.z.ToFloat32()*256-24)<.02f) {
                // Effect, ready and spent share a column with no gutter between cells.
                for(int state=0;state<3;++state)
                    if(v.y.ToFloat32()==(112+24*state)/256.f)icon_cell=65536<<state;
            }
            if(icon_cell) {
                hud_flags|=icon_cell;
                using Config=Pica::TexturingRegs::TextureConfig;
                const auto linear=[&](Config::TextureFilter filter) {
                    return hud_sampling_override>=0 ? hud_sampling_override==Config::Linear :
                        res_cache.ResolveFilter(filter)==Config::Linear;
                };
                if(linear(tex0.mag_filter))hud_flags|=2048;
                if(linear(tex0.min_filter))hud_flags|=4096;
            }
            if((x==MM3D::HudAppearance::RingTag || x==MM3D::HudAppearance::TrackTag || x==MM3D::HudAppearance::ShadowTag) && width==1) {
                hud_flags|=1;
                auto& extent=guest_regions.hud.meter_extent[unsigned(x/2)-1];
                extent[0]=quad_width;
                extent[1]=quad_height;
            }
            if(x>=MM3D::HudAppearance::HeartTag && x<MM3D::HudAppearance::HeartTag+64 && width==12.f/512.f)hud_flags|=2;
            if((x>=-2.11f && x<-.89f) || (x>=-5.11f && x<-3.89f)) {
                const float height=v.z.ToFloat32();
                if(width>0 && width<=1.2f && height>0 && height<=1.61f) {
                    hud_flags|=8;
                    const unsigned fill=x<-3?1:0;
                    guest_regions.hud.fill_uv[fill]={x,v.y.ToFloat32(),width,height};
                    auto& extent=guest_regions.hud.meter_extent[fill];
                    extent[2]=quad_width/width;
                    extent[3]=quad_height/height;
                }
            }
            if(count==6 && x==472.f/512.f && width==8.f/512.f &&
               v.y.ToFloat32()==0 && v.z.ToFloat32()==8.f/256.f)hud_flags|=4;
        }
    }
    if(using_color_fb && regs.texturing.main_config.texture0_enable && count && count<=16*6 && count%6==0 &&
       tex0.width==512 && tex0.height==256 &&
       pica.vs_setup.GetProgramCodeHash()==0x9b343fea686d98e0ULL) {
        const auto& rows=pica.vs_setup.uniforms.f;
        for(unsigned q=0;q<count/6;++q) {
            const float row=rows[10+4*q].z.ToFloat32();
            if(!(row>=0&&row<95)||row!=std::floor(row))continue;
            const auto& u=rows[unsigned(row)];const auto& v=rows[unsigned(row)+1];
            namespace Shadow=MM3D::ItemShadow;
            const float tagged=u.y.ToFloat32()-Shadow::UVTag;
            if(!(tagged>=0&&tagged<float(Shadow::Count)))continue;
            const auto icon=static_cast<Shadow::Icon>(unsigned(tagged));
            const float width=u.w.ToFloat32(),height=v.z.ToFloat32();
            if(!Shadow::MatchesCell(icon,width,height))continue;
            guest_regions.hud.icon_shadow[icon]={tagged-float(icon),v.y.ToFloat32(),
                width*float(tex0.width),Shadow::Get().blur};
            hud_flags|=128;
        }
    }
    if(MM3D::NativeMenuRate::scene==MM3D::NativeMenuRate::Scene::FileSelect &&
       count>0 && count<=16*6 && count%6==0 && regs.texturing.main_config.texture0_enable &&
       pica.vs_setup.GetProgramCodeHash()==0x9b343fea686d98e0ULL) {
        const auto& rows=pica.vs_setup.uniforms.f;
        for(unsigned q=0;q<count/6;++q) {
            const float descriptor=rows[10+q*4].z.ToFloat32();
            if(!(descriptor>=0 && descriptor<95) || descriptor!=std::floor(descriptor))continue;
            const auto& uv=rows[unsigned(descriptor)];
            if(uv.w.ToFloat32()!=1.f)continue;
            const float tag=uv.y.ToFloat32();
            if(tag==MM3D::FileParticles::UVTag) {
                const auto particles=MM3D::FileParticles::Get();
                const auto time=MM3D::guest_frame_time_us.load();
                const float width=std::abs(rows[11+q*4].w.ToFloat32());
                auto& second=guest_regions.secondary_particles;
                file_particle_animation[0].Update(particles[0],time);
                file_particle_animation[1].Update(particles[1],time);
                file_particle_animation[0].Prepare(guest_regions.regions,guest_regions.hud,particles[0],width);
                file_particle_animation[1].Prepare(second.regions,second,particles[1],width,MM3D::FileParticles::MaxParticles);
                guest_regions.BuildParticleGrid();
                hud_flags|=16;
            } else if(tag==MM3D::FileSelectShading::ShadowTag) {
                hud_flags|=32;
            } else if(tag==MM3D::FileSelectShading::KeyboardShadowTag) {
                namespace K=MM3D::NameKeyboard;
                guest_regions.hud.shape[2]={(K::Right-K::Left)/K::Feather,(K::Bottom-K::Top)/K::Feather,0,0};
                hud_flags|=32;
            } else if(tag==MM3D::FileSelectShading::VignetteTag) {
                const auto v=MM3D::FileSelectShading::Get();
                guest_regions.hud.shape[0]={v.width,v.height,v.strength,v.bottom_right};
                guest_regions.hud.shape[1]={v.softness,MM3D::FileSelectShading::BottomRightDefault,0,0};
                hud_flags|=64;
            }
        }
    } else if(MM3D::NativeMenuRate::scene != MM3D::NativeMenuRate::Scene::FileSelect)file_particle_animation={};
    if(hud_flags&15) {
        auto& style=guest_regions.hud;
        const auto meter=MM3D::MagicBorder::DrawStyle();
        style.meter={meter.enabled && meter.opacity>0?meter.thickness:0.f,meter.roundness,
                     float(framebuffer->Scale()),meter.shadow_softness};
        style.softness[3]=meter.softness;
        if(hud_flags&2) {
            const auto hearts=MM3D::HudAppearance::DrawStyle();
            for(unsigned i=0;i<hearts.layers.size();++i) {
                const auto& c=hearts.layers[i];
                style.shape[i]={c.x,c.y,c.width,c.height};
                style.colors[i]={c.color[0],c.color[1],c.color[2],c.enabled?c.opacity:-1.f};
                style.softness[i]=c.softness;
            }
            style.pigment={hearts.pigment[0],hearts.pigment[1],hearts.pigment[2],hearts.brightness};
        }
    }
    if (pica.IsIndexedDraw() && using_color_fb && !shadow_rendering && !hud_flags) {
        const auto fade = MM3D::DekuAimFade::Amount(MM3D::guest_frames.load(),
                                                   MM3D::LinkPoseCapture::interpolation_generation.load());
        if (fade && MM3D::NativeMenuRate::scene == MM3D::NativeMenuRate::Scene::Other &&
            MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(), wide_viewport.GetHeight())) {
            const auto& pipeline = regs.pipeline;
            const auto address = pipeline.vertex_attributes.GetPhysicalBaseAddress() + pipeline.index_array.offset;
            if (MM3D::DekuAimFade::BodyDraw(memory, address, count, pipeline.index_array.format != 0))
                hud_flags |= int(fade) << MM3D::Atlas::DekuFadeShift;
        }
    }
    guest_regions.info[3]=hud_flags;
    const bool had_atlas=atlas_uniforms.info[3]||atlas_uniforms.info[0]>0||atlas_uniforms.info[2]||atlas_uniforms.pause[0]||atlas_uniforms.pause[1]||atlas_uniforms.pause[2]||atlas_uniforms.pause[3];
    guest_regions.pause=pause_draw;
    guest_regions.info[2]=padded_scene_copy?1:0;
    atlas_uniforms=guest_regions;
    atlas_uniforms.info[1]=1; // Original pass keeps everything outside the selected regions.
    fs_data_dirty |= had_atlas || guest_regions.info[0]>0 || use_pause || padded_scene_copy || hud_flags;
#endif

    // Sync and bind the shader
    pipeline_cache.UseFragmentShader(regs, user_config
#ifdef ENABLE_MM3D_PRESENTATION
        , guest_regions.info[0]>0 || use_pause || padded_scene_copy || hud_flags
#endif
    );

    // Sync the LUTs within the texture buffer
    SyncAndUploadLUTs();
    SyncAndUploadLUTsLF();
#ifdef ENABLE_MM3D_PRESENTATION
    if (MM3D::Trace::active.load() || MM3D::CameraCapture::active.load()) {
        MM3D::Trace::Uniforms observed{};
        if (accelerate) {
            for (unsigned slot = 0; slot < 96; ++slot) {
                const auto& value = pica.vs_setup.uniforms.f[slot];
                observed[slot] = {value.x.ToFloat32(), value.y.ToFloat32(),
                                  value.z.ToFloat32(), value.w.ToFloat32()};
            }
        }
        if(!shadow_rendering && using_color_fb) {
            MM3D::CameraCapture::Observe(MM3D::guest_frames.load(), pica.vs_setup.GetProgramCodeHash(),
                pica.vs_setup.GetSwizzleDataHash(), regs.pipeline.num_vertices, accelerate,
                wide_viewport.GetWidth(), wide_viewport.GetHeight(),
                u32(regs.framebuffer.output_merger.depth_color_mask), observed,
                {.vertex_base=regs.pipeline.vertex_attributes.GetPhysicalBaseAddress(),
                 .first_vertex=accelerate ? vertex_info.vs_input_index_min : 0,
                 .last_vertex=accelerate ? vertex_info.vs_input_index_max : 0,
                 .index_offset=is_indexed ? u32(regs.pipeline.index_array.offset) : 0,
                 .topology=u32(regs.pipeline.triangle_topology.Value()),
                 .indexed=is_indexed, .index16=is_indexed && regs.pipeline.index_array.format!=0,
                 .valid=accelerate});
        }
        MM3D::Trace::Observe(MM3D::guest_frames.load(), pica.vs_setup.GetProgramCodeHash(),
            pica.vs_setup.GetSwizzleDataHash(), regs.pipeline.num_vertices, accelerate, observed,
            std::span<const u32>(pica.vs_setup.GetProgramCode()).first(
                std::min<u32>(pica.vs_setup.GetBiggestProgramSize(), Pica::MAX_PROGRAM_CODE_LENGTH)));
    }
#endif
#ifdef ENABLE_MM3D_PRESENTATION
    const bool glare_blend=[&] {
        using BF=Pica::FramebufferRegs::BlendFactor;
        const auto& blend=pipeline_info.state.blending;
        const auto& depth=pipeline_info.state.depth_stencil;
        const auto& texture=regs.texturing.main_config;
        return (glare_material || world_glare_material) && !shadow_rendering && using_color_fb &&
            MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
            blend.blend_enable && blend.src_color_blend_factor==BF::SourceAlpha &&
            blend.dst_color_blend_factor==BF::One && blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add &&
            blend.color_write_mask==15 && !depth.depth_write_enable &&
            !depth.stencil_test_enable && texture.texture0_enable && !texture.texture1_enable && !texture.texture2_enable;
    }();
    const bool glare_candidate = glare_blend && glare_material && !pipeline_info.state.depth_stencil.depth_test_enable;
    const bool world_glare = glare_blend && world_glare_material && pipeline_info.state.depth_stencil.depth_test_enable;
    const auto read_effect_memory=[&](u32 address,void* out,unsigned size) {
        const auto memory_ref=memory.GetPhysicalRef(address);
        if(memory_ref.GetSize()<size)return false;
        std::memcpy(out,memory_ref.GetPtr(),size);return true;
    };
    MM3D::GpuInterpolation::Snapshot gpu_effect_inputs;
    if(accelerate && MM3D::CameraMidpoint::ReplayEnabled() &&
       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL &&
       regs.pipeline.num_vertices<=MM3D::GpuInterpolation::Snapshot::Limit &&
       regs.vs.GetRegisterForAttribute(0)==0 &&
       pipeline_info.state.blending.src_color_blend_factor==Pica::FramebufferRegs::BlendFactor::SourceAlpha &&
       (world_glare || (regs.vs.max_input_attribute_index==2 &&
         ((regs.vs.GetRegisterForAttribute(1)==3 && regs.vs.GetRegisterForAttribute(2)==4) ||
          (regs.vs.GetRegisterForAttribute(1)==1 && regs.vs.GetRegisterForAttribute(2)==4) ||
          (regs.vs.GetRegisterForAttribute(1)==4 && regs.vs.GetRegisterForAttribute(2)==1))) ||
        (regs.vs.max_input_attribute_index==3 && regs.vs.GetRegisterForAttribute(1)==1 &&
         regs.vs.GetRegisterForAttribute(2)==3 && regs.vs.GetRegisterForAttribute(3)==4) ||
        (regs.vs.max_input_attribute_index==4 && regs.vs.GetRegisterForAttribute(1)==3 &&
         regs.vs.GetRegisterForAttribute(2)==4 && regs.vs.GetRegisterForAttribute(3)==5 &&
         regs.vs.GetRegisterForAttribute(4)==6))) {
        // SetupVertexArray already flushed native vertex ranges. Snapshot only
        // small effect candidates; retain the exact CPU decoder/cache ordering.
        gpu_effect_inputs.Capture(regs,is_indexed,pica.input_default_attributes,
            read_effect_memory);
    }
    // The original PICA palette is still available when vertices ran on the CPU.
    // Capture both methods so actor poses can be correlated with their actual draws.
    if(MM3D::LinkPoseCapture::Recording() && !shadow_rendering && using_color_fb &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL) {
        MM3D::LinkPoseCapture::Draw sample;
        sample.frame=MM3D::guest_frames.load();sample.vertices=regs.pipeline.num_vertices;
        sample.vertex_base=regs.pipeline.vertex_attributes.GetPhysicalBaseAddress();
        sample.index_offset=is_indexed?u32(regs.pipeline.index_array.offset):0;
        for(unsigned bone=0;bone<10;++bone)for(unsigned i=0;i<12;++i)
            sample.palette[bone][i]=pica.vs_setup.uniforms.f[20+bone*3+i/4][i%4].ToFloat32();
        MM3D::LinkPoseCapture::Observe(std::move(sample));
    }
#endif
#ifdef ENABLE_MM3D_PRESENTATION
    if(MM3D::EffectCapture::Recording(MM3D::guest_frames.load()) && !shadow_rendering && using_color_fb &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight())) {
        MM3D::EffectCapture::Draw d;
        d.frame=MM3D::guest_frames.load();d.shader=pica.vs_setup.GetProgramCodeHash();
        d.swizzle=pica.vs_setup.GetSwizzleDataHash();d.vertices=regs.pipeline.num_vertices;
        d.base=regs.pipeline.vertex_attributes.GetPhysicalBaseAddress();
        d.offset=is_indexed?u32(regs.pipeline.index_array.offset):0;
        d.indexed=is_indexed;d.accelerated=accelerate;
        d.textures={regs.texturing.texture0.GetPhysicalAddress(),regs.texturing.texture1.GetPhysicalAddress(),regs.texturing.texture2.GetPhysicalAddress()};
        const auto& b=pipeline_info.state.blending;
        d.state={unsigned(b.blend_enable),unsigned(b.src_color_blend_factor.Value()),unsigned(b.dst_color_blend_factor.Value()),
            unsigned(b.color_blend_eq.Value()),unsigned(b.color_write_mask),
            unsigned(pipeline_info.state.depth_stencil.depth_test_enable),unsigned(pipeline_info.state.depth_stencil.stencil_test_enable)};
        d.depth_write=bool(pipeline_info.state.depth_stencil.depth_write_enable);
        const auto& native_fb=regs.framebuffer.framebuffer;
        d.framebuffer=native_fb.GetColorBufferPhysicalAddress();
        d.framebuffer_width=native_fb.GetWidth();d.framebuffer_height=native_fb.GetHeight();
        d.framebuffer_format=unsigned(native_fb.color_format.Value());
        const auto& texture_units=regs.texturing.main_config;
        d.texture_mask=unsigned(texture_units.texture0_enable)|
            (unsigned(texture_units.texture1_enable)<<1)|(unsigned(texture_units.texture2_enable)<<2);
        const auto& texture0=regs.texturing.texture0;
        d.texture0_sampling={texture0.width.Value(),texture0.height.Value(),
            unsigned(texture0.mag_filter.Value()),unsigned(texture0.min_filter.Value())};
        d.hud_sampling_override = hud_sampling_override;
        d.sampling_override=unsigned(Settings::values.texture_sampling.GetValue());
        d.alpha_blend={unsigned(b.src_alpha_blend_factor.Value()),unsigned(b.dst_alpha_blend_factor.Value()),
            unsigned(b.alpha_blend_eq.Value())};
        const auto& merger=regs.framebuffer.output_merger;
        d.alpha_test={unsigned(merger.alpha_test.enable),unsigned(merger.alpha_test.func.Value()),unsigned(merger.alpha_test.ref)};
        const auto& stencil_state=pipeline_info.state.depth_stencil;
        const auto& dynamic=pipeline_info.dynamic_info;
        d.stencil={unsigned(stencil_state.stencil_test_enable),unsigned(stencil_state.stencil_compare_op.Value()),
            dynamic.stencil_reference,dynamic.stencil_compare_mask,dynamic.stencil_write_mask,
            unsigned(stencil_state.stencil_fail_op.Value()),unsigned(stencil_state.stencil_depth_fail_op.Value()),
            unsigned(stencil_state.stencil_pass_op.Value())};
        d.clip_scale={vs_data.clip_scale_x,vs_data.clip_scale_y};
        const bool small_stencil=stencil_state.stencil_test_enable && d.vertices<=144;
        if((small_stencil || dungeon_map_candidate || iris_draw) && !accelerate && vertex_batch.size()<=4096) {
            for(const auto& vertex:vertex_batch)
                d.clip_positions.push_back({vertex.position.x,vertex.position.y,vertex.position.z,vertex.position.w});
        }
        if(dungeon_map_candidate || iris_draw)
            for(const auto& vertex:vertex_batch)d.clip_uvs.push_back({vertex.tex_coord0.x,vertex.tex_coord0.y});
        if(dungeon_map_candidate) {
            const auto stamp=MM3D::DungeonMapInterpolation::CurrentStamp(d.frame,
                MM3D::LinkPoseCapture::interpolation_generation.load());
            if(stamp)d.dungeon_map_ownership=stamp->ownership;
            if(dungeon_map_identity)d.dungeon_map_identity=*dungeon_map_identity;
            d.dungeon_map_gates=1u|(dungeon_map_identity?2u:0u)|(cpu_interpolation?4u:0u)|
                (MM3D::CameraMidpoint::PresentPairs()?512u:0u);
        }
        d.blend_constant=merger.blend_const.raw;
        const auto stages=regs.texturing.GetTevStages();
        for(unsigned i=0;i<stages.size();++i)
            d.tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,stages[i].ops_raw,
                stages[i].const_color,stages[i].scales_raw};
        for(unsigned r=0;r<96;++r)for(unsigned c=0;c<4;++c)d.uniforms[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
        // Capture full ripple and four-attribute debris strips, including
        // Majora's hundred-fragment burst (600 submitted vertices).
        const bool particle_strip=d.vertices<=768 &&
            regs.pipeline.triangle_topology==Pica::PipelineRegs::TriangleTopology::Strip &&
            regs.vs.GetRegisterForAttribute(0)==0 &&
            ((regs.vs.max_input_attribute_index==2 && regs.vs.GetRegisterForAttribute(1)==3 &&
              regs.vs.GetRegisterForAttribute(2)==4) ||
             (regs.vs.max_input_attribute_index==3 && regs.vs.GetRegisterForAttribute(1)==1 &&
              regs.vs.GetRegisterForAttribute(2)==3 && regs.vs.GetRegisterForAttribute(3)==4));
        // Preserve the geometry of the pirate's 27-drop draws even when their
        // input layout or topology is precisely what the runtime decoder rejects.
        const bool blood_batch=accelerate && is_indexed && d.vertices==162 && d.texture_mask==1 &&
            texture0.width==32 && texture0.height==32 && MM3D::BurstParticleInterpolation::BombMaterial(d.tev);
        const unsigned cpu_capture_limit=(particle_strip||blood_batch)?768u:144u;
        MM3D::GpuInterpolation::Snapshot diagnostic_inputs;
        if(blood_batch && !gpu_effect_inputs.Ready())
            diagnostic_inputs.Capture(regs,is_indexed,pica.input_default_attributes,read_effect_memory);
        const auto& snapshot=gpu_effect_inputs.Ready()?gpu_effect_inputs:diagnostic_inputs;
        const bool gpu_batch=blood_batch && snapshot.Ready();
        if((gpu_batch || (cpu_interpolation && pica.CanReplayCpuVertices())) &&
           d.shader==0x89b1ab98da3d9241ULL && d.vertices<=cpu_capture_limit &&
           (dungeon_map_candidate || glare_candidate || small_stencil || (b.blend_enable && b.src_color_blend_factor==Pica::FramebufferRegs::BlendFactor::SourceAlpha &&
           (pipeline_info.state.depth_stencil.depth_test_enable || d.vertices==4)))) {
            const MM3D::GpuInterpolation::View replay{
                gpu_batch ? snapshot.Inputs() : pica.GetCpuVertexReplay().Inputs(),
                gpu_batch ? snapshot.Order() : pica.GetCpuVertexReplay().Order()};
            if(replay.Inputs().size()<=cpu_capture_limit && replay.Order().size()<=cpu_capture_limit) {
                d.cpu_topology=unsigned(regs.pipeline.triangle_topology.Value());
                d.cpu_attribute_count=unsigned(regs.vs.max_input_attribute_index)+1;
                for(unsigned a=0;a<16;++a)d.cpu_input_registers[a]=regs.vs.GetRegisterForAttribute(a);
                d.cpu_inputs.resize(replay.Inputs().size());
                for(std::size_t i=0;i<replay.Inputs().size();++i)
                    for(unsigned a=0;a<16;++a)for(unsigned c=0;c<4;++c)
                        d.cpu_inputs[i][a][c]=replay.Inputs()[i][a][c].ToFloat32();
                d.cpu_order=replay.Order();
            }
        }
        if(accelerate && d.shader==0x89b1ab98da3d9241ULL && d.vertices<=144 &&
           (dungeon_map_candidate || glare_candidate || small_stencil || (b.blend_enable && b.src_color_blend_factor==Pica::FramebufferRegs::BlendFactor::SourceAlpha &&
           (pipeline_info.state.depth_stencil.depth_test_enable || d.vertices==4)))) {
            const auto& attributes=regs.pipeline.vertex_attributes;
            for(unsigned i=0;i<12;++i)d.formats[i]={unsigned(attributes.GetFormat(i)),
                attributes.GetNumElements(i),regs.vs.GetRegisterForAttribute(i)};
            unsigned total=0;
            for(const auto& loader:attributes.attribute_loaders) {
                if(!loader.component_count || !loader.byte_count ||
                   vertex_info.vs_input_index_max<vertex_info.vs_input_index_min)continue;
                const u64 address=u64(attributes.GetPhysicalBaseAddress())+loader.data_offset+
                    u64(vertex_info.vs_input_index_min)*loader.byte_count;
                const u64 size=(u64(vertex_info.vs_input_index_max)-vertex_info.vs_input_index_min+1)*loader.byte_count;
                if(address>0xffffffff || !size || size>4096 || total+size>8192)continue;
                const auto src=memory.GetPhysicalRef(static_cast<PAddr>(address));
                if(src.GetSize()<size)continue;
                MM3D::EffectCapture::Buffer buffer;
                buffer.first=vertex_info.vs_input_index_min;buffer.last=vertex_info.vs_input_index_max;
                buffer.stride=loader.byte_count;
                for(unsigned i=0;i<loader.component_count && i<12;++i)buffer.components.push_back(loader.GetComponent(i));
                buffer.bytes.assign(src.GetPtr(),src.GetPtr()+size);total+=unsigned(size);
                d.buffers.push_back(std::move(buffer));
            }
        }
        if(dungeon_map_candidate)dungeon_map_capture=std::move(d);
        else MM3D::EffectCapture::Observe(std::move(d));
    }
#endif
    UploadUniforms(accelerate);
#ifdef ENABLE_MM3D_PRESENTATION
    if (MM3D::Textures::hide_current_draw) {
        MM3D::Textures::hidden.fetch_add(1);
        return true;
    }
    if (MM3D::draw_probe.Hide(MM3D::guest_frames.load(), pica.vs_setup.GetProgramCodeHash(),
                              regs.pipeline.num_vertices, accelerate)) {
        return true;
    }
#endif

    // CPU geometry must be uploaded outside recording scopes: Map can drain
    // batches or submit work. Retain immutable offsets for both target draws.
    struct CpuDraw { u32 offset{}, count{}; std::array<u32,4> sample_offsets{}; bool phased{}; };
    unsigned sample_slot=0;
    CpuDraw native_cpu_draw{}, midpoint_cpu_draw{}, particle_previous_cpu_draw{};
    bool use_midpoint_cpu_draw = false;
#ifdef ENABLE_MM3D_PRESENTATION
    CpuDraw gpu_particle_draw{}, gpu_previous_particle_draw{};
    bool use_gpu_particle_draw=false;
    const auto upload_gpu_inputs=[&](const std::vector<Pica::AttributeBuffer>& inputs) -> CpuDraw {
        const auto packed=MM3D::GpuInterpolation::Snapshot::Pack(regs,inputs,gpu_effect_inputs.Order());
        if(!packed)return {};
        using Vertex=MM3D::GpuInterpolation::Snapshot::PackedVertex;
        const auto stride=Common::AlignUp(unsigned(sizeof(Vertex)),instance.GetMinVertexStrideAlignment());
        const auto bytes=stride*unsigned(packed->size());
        const auto [dst,offset,unused]=stream_buffer.Map(bytes,16);
        for(unsigned i=0;i<packed->size();++i)std::memcpy(dst+i*stride,(*packed)[i].data(),sizeof(Vertex));
        stream_buffer.Commit(bytes);
        return {offset,u32(packed->size())};
    };
#endif
    const auto upload_cpu_draw = [&](const std::vector<HardwareVertex>& vertices, [[maybe_unused]] bool resample=true,
                                     [[maybe_unused]] bool fading_old_tile=false) {
        CpuDraw draw;
        draw.count = static_cast<u32>(vertices.size());
        if (!draw.count) return draw;
        const u32 bytes = draw.count * sizeof(HardwareVertex);
        const auto upload=[&](const std::vector<HardwareVertex>& data){
            const auto [dst,offset,invalidated]=stream_buffer.Map(bytes,sizeof(HardwareVertex));
            std::memcpy(dst,data.data(),bytes);stream_buffer.Commit(bytes);return offset;
        };
#ifdef ENABLE_MM3D_PRESENTATION
        if(resample && &vertices!=&vertex_batch && vertices.size()==vertex_batch.size() &&
           (samples>1 || phase_for(0)!=.5f)) {
            std::vector<HardwareVertex> phased(vertices.size());
            for(unsigned slot=0;slot<samples;++slot) {
                const float phase=phase_for(slot),weight=2*(1-phase);
                if(phase==.5f){draw.sample_offsets[slot]=upload(vertices);continue;}
                for(size_t i=0;i<vertices.size();++i) {
                    const auto& a=vertex_batch[i];const auto& b=vertices[i];
                    auto& out=phased[i];out=b;
                    out.position=a.position+(b.position-a.position)*weight;
                    out.color=a.color+(b.color-a.color)*weight;
                    out.tex_coord0=a.tex_coord0+(b.tex_coord0-a.tex_coord0)*weight;
                    out.tex_coord1=a.tex_coord1+(b.tex_coord1-a.tex_coord1)*weight;
                    out.tex_coord2=a.tex_coord2+(b.tex_coord2-a.tex_coord2)*weight;
                    if(fading_old_tile) {
                        out.tex_coord0=b.tex_coord0;
                        out.color.w=b.color.w*weight; // The old cell has zero weight at the native endpoint.
                    }
                    out.tex_coord0_w=MM3D::InterpolationRate::Sample(a.tex_coord0_w,b.tex_coord0_w,phase);
                    out.view=a.view+(b.view-a.view)*weight;
                }
                draw.sample_offsets[slot]=upload(phased);
            }
            draw.phased=true;draw.offset=draw.sample_offsets[0];return draw;
        }
#endif
        draw.offset=upload(vertices);
        return draw;
    };
    if (cpu_interpolation) native_cpu_draw = upload_cpu_draw(vertex_batch);

#ifdef ENABLE_MM3D_PRESENTATION
    // Apply exactly once at the world-to-screen-space boundary, before the
    // native HUD draw and before its midpoint replay. Never blur menu geometry.
    const int bloom_strength=MM3D::Bloom::effective_intensity.load(std::memory_order_relaxed);
    const ScenePostProcess::Options post_options{MM3D::Fxaa::enabled.load(std::memory_order_relaxed),
                                                bloom_strength / 100.f,
                                                MM3D::ColorGrading::current.load(std::memory_order_relaxed)};
    const bool post_enabled = post_options.Enabled();
    const bool capture_world=pause_world_frame && !pause_world_queued &&
        *pause_world_frame==MM3D::guest_frames.load(std::memory_order_relaxed);
    const bool post_target=(post_enabled || capture_world) && using_color_fb && !shadow_rendering &&
        MM3D::NativeMenuRate::scene.load()==MM3D::NativeMenuRate::Scene::Other &&
        MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight());
    const bool depth_target=dof_depth && framebuffer->depth_id && framebuffer->depth_level==0 &&
        framebuffer->Format(SurfaceType::Color)==VideoCore::PixelFormat::RGBA8 &&
        framebuffer->Format(SurfaceType::Depth)==VideoCore::PixelFormat::D24S8;
    // Only a continuous run of recognized perspective world draws qualifies for
    // the no-HUD transfer path. An intervening write to that target disarms it.
    bool clean_world_draw=false;
    if((post_target || depth_target) && !use_pause && !inventory_owner &&
       !MM3D::FileSelectInterpolation::Owner(MM3D::guest_frames.load(),MM3D::LinkPoseCapture::interpolation_generation.load()) &&
       framebuffer->color_id && framebuffer->color_level==0) {
        const auto frame=MM3D::guest_frames.load();
        if(effects_scene.frame!=frame)effects_scene={.frame=frame};
        const auto shader=pica.vs_setup.GetProgramCodeHash(),swizzle=pica.vs_setup.GetSwizzleDataHash();
        const bool world=shader==0x89b1ab98da3d9241ULL&&swizzle==0x6f0b398b1fc186a9ULL;
        const bool layout=shader==0x9b343fea686d98e0ULL&&swizzle==0xac22b79e29209c01ULL;
        MM3D::CameraMidpoint::Matrix projection{};
        if(world)for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)
            projection[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
        const auto& fb=regs.framebuffer.framebuffer;
        const auto vp=fb_helper.Viewport();
        const bool screen=layout || (world&&projection[3]==std::array<double,4>{0,0,0,1});
        const bool overlay_boundary=screen && effects_scene.color==fb.GetColorBufferPhysicalAddress() &&
            !write_depth_fb && !pipeline_info.state.depth_stencil.stencil_test_enable &&
            !midpoint_scene_copies.Contains(frame,regs.texturing.texture0.GetPhysicalAddress());
        auto scene_model=MM3D::CameraMidpoint::Identity();
        if(world)for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
            scene_model[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
        const auto& tex=regs.texturing.main_config;
        const unsigned textures=unsigned(tex.texture0_enable)|(unsigned(tex.texture1_enable)<<1)|
            (unsigned(tex.texture2_enable)<<2);
        const bool sky=MM3D::CameraMidpoint::SkyDome(regs.pipeline.num_vertices,projection,scene_model,textures);
        const bool sky_only = post_target && bloom_strength > 0 && MM3D::Bloom::sky_only.load(std::memory_order_relaxed);
        if (sky_only && sky && world && write_depth_fb) {
            effects_scene.sky_color = fb.GetColorBufferPhysicalAddress();
            effects_scene.sky_references = {};
            effects_scene.sky_depth.reset();
        }
        // Visit the native world and each interpolated camera sample at the same draw boundary.
        const auto visit_world_targets = [&](const Common::Rectangle<u32>& rect, auto&& process) {
            const vk::Rect2D region{{int(rect.left),int(rect.bottom)}, {rect.GetWidth(),rect.GetHeight()}};
            if (!scene_post_process)
                scene_post_process = std::make_unique<ScenePostProcess>(instance,scheduler,renderpass_cache,update_queue);
            const auto size = res_cache.GetSurface(framebuffer->color_id).RealExtent();
            ScenePostProcess::DepthInput depth{};
            Surface* surface = nullptr;
            if (sky_only && framebuffer->depth_id && framebuffer->depth_level == 0 &&
                framebuffer->Format(SurfaceType::Depth) == VideoCore::PixelFormat::D24S8) {
                surface = &res_cache.GetSurface(framebuffer->depth_id);
            }
            if (sky_only && effects_scene.sky_depth && (!surface || surface->Image() != effects_scene.sky_references[0].depth))
                surface = res_cache.FindCachedSurface(*effects_scene.sky_depth);
            if (surface) {
                const auto extent = surface->RealExtent();
                if (extent.width == size.width && extent.height == size.height)
                    depth = {surface->Image(), surface->DepthView(), surface->Aspect()};
                if (depth.view && effects_scene.sky_color) effects_scene.sky_depth = *surface;
            }
            process(0, framebuffer->Images()[0], framebuffer->ImageView(SurfaceType::Color),
                    vk::Extent2D{size.width,size.height}, region, depth, static_cast<MM3D::PromptLayer*>(nullptr));
            for (unsigned slot = 0; midpoint_world_frame == frame && slot < samples; ++slot) {
                auto* layer = SampleLayer(slot, false);
                if (!layer || !layer->Visible()) continue;
                layer->PrepareForSampling();
                ScenePostProcess::DepthInput layer_depth{};
                if (sky_only) layer_depth = {layer->Attachments()[1], layer->DepthSampleView(),
                    vk::ImageAspectFlagBits::eDepth | vk::ImageAspectFlagBits::eStencil};
                process(slot+1, layer->Image(), layer->View(), vk::Extent2D{layer->Width(),layer->Height()},
                        region, layer_depth, layer);
            }
        };
        if (sky_only && effects_scene.sky_color == fb.GetColorBufferPhysicalAddress() && world && write_depth_fb &&
            MM3D::CameraMidpoint::WorldProjection(projection) && !MM3D::CameraMidpoint::SkyProjection(projection)) {
            // Sky, clouds and celestial sprites have finished. This terrain draw is still pending.
            visit_world_targets(fb_helper.DrawRect(), [&](unsigned slot, auto image, auto view, auto size,
                                                         auto region, auto depth, auto*) {
                effects_scene.sky_references[slot] = scene_post_process->CaptureSky(slot, image, view, size, region, depth);
            });
            effects_scene.sky_color = 0;
        }
        const bool skip_dome = sky && (sky_only || regs.pipeline.num_vertices == 288);
        if(world && write_depth_fb && !skip_dome && MM3D::CameraMidpoint::WorldProjection(projection) &&
           ((depth_target && !effects_scene.applied) || (post_target && !effects_scene.post_processed))) {
            if(depth_target) {
                using CF=Pica::FramebufferRegs::CompareFunc;
                const auto compare=regs.framebuffer.output_merger.depth_test_func.Value();
                effects_scene.transform=MM3D::DepthOfField::Decode(projection,fs_data.depth_scale,fs_data.depth_offset,
                    regs.rasterizer.depthmap_enable==Pica::RasterizerRegs::WBuffering,
                    compare==CF::GreaterThan||compare==CF::GreaterThanOrEqual);
                if(effects_scene.transform) {
                    effects_scene.transform->projection[0]*=vs_data.clip_scale_x;
                    effects_scene.transform->projection[1]*=vs_data.clip_scale_y*(vs_data.flip_viewport?-1.f:1.f);
                    effects_scene.transform->projection[2]*=vs_data.clip_scale_x;
                    effects_scene.transform->projection[3]*=vs_data.clip_scale_y*(vs_data.flip_viewport?-1.f:1.f);
                }
            }
            effects_scene.viewport={float(vp.x),float(vp.y),float(vp.width),float(vp.height)};
            effects_scene.region=fb_helper.DrawRect();
            effects_scene.color=fb.GetColorBufferPhysicalAddress();effects_scene.depth=fb.GetDepthBufferPhysicalAddress();
        } else if(overlay_boundary && depth_target && !effects_scene.applied && effects_scene.transform &&
                  effects_scene.depth==fb.GetDepthBufferPhysicalAddress()) {
            effects_scene.applied=true;
            auto& color=res_cache.GetSurface(framebuffer->color_id);
            auto& depth=res_cache.GetSurface(framebuffer->depth_id);
            const auto size=color.RealExtent(),depth_size=depth.RealExtent();
            const auto rect=fb_helper.DrawRect();
            if(size.width==depth_size.width&&size.height==depth_size.height && vp.x==0&&vp.y==0 &&
               effects_scene.viewport==std::array<float,4>{0,0,float(vp.width),float(vp.height)}) {
                if(!depth_of_field)depth_of_field=std::make_unique<MM3D::SceneEffects>(
                    instance,scheduler,renderpass_cache,update_queue);
                const auto options=MM3D::DepthOfField::Get();
                depth_of_field->Process(0,{color.Image(),depth.Image(),color.FramebufferView(),depth.DepthView(),
                    depth.Aspect(),size.width,size.height,{0,0,int(rect.right),int(rect.top)},float(framebuffer->Scale()),effects_scene.viewport},
                    *effects_scene.transform,options,MM3D::AmbientOcclusion::Get());
                for(unsigned slot=0;midpoint_world_frame==frame && slot<samples;++slot) {
                    const auto source=SampleLayer(slot,false);
                    if(!source||!source->Visible())continue;
                    auto& layer=*source;const auto attachments=layer.Attachments();
                    depth_of_field->Process(slot+1,{attachments[0],attachments[1],layer.View(),layer.DepthSampleView(),
                        vk::ImageAspectFlagBits::eDepth|vk::ImageAspectFlagBits::eStencil,layer.Width(),layer.Height(),
                        {0,0,std::min(int(layer.Width()),int(rect.right)),std::min(int(layer.Height()),int(rect.top))},
                        float(framebuffer->Scale()),effects_scene.viewport},*effects_scene.transform,options,MM3D::AmbientOcclusion::Get());
                }
            }
        }
        if(overlay_boundary && post_enabled && post_target && !effects_scene.post_processed &&
           (!sky_only || post_options.NeedsSceneCopy() || effects_scene.sky_depth)) {
            effects_scene.post_processed = true;
            visit_world_targets(effects_scene.region, [&](unsigned slot, auto image, auto view, auto size,
                                                          auto region, auto depth, MM3D::PromptLayer* layer) {
                auto options = post_options;
                const auto& ref = effects_scene.sky_references[slot];
                const bool have_sky = sky_only && ref.view && ref.color == image && ref.size == size &&
                                      ref.region == region && depth.view && ref.depth == depth.image;
                if (sky_only && !have_sky) options.bloom = 0;
                if (!options.Enabled()) return;
                if (!scene_post_process->Prepare(image, view, size, region, options,
                                                 have_sky ? &ref : nullptr, &depth)) return;
                if (layer) {
                    if (!layer->Begin(size.width, size.height)) return;
                    scene_post_process->Composite(renderpass_cache.GetRenderpass(VideoCore::PixelFormat::RGBA8,
                        VideoCore::PixelFormat::D24S8, false), region, options);
                    layer->End();
                } else {
                    renderpass_cache.BeginRendering(framebuffer, effects_scene.region);
                    scene_post_process->Composite(framebuffer->RenderPass(), region, options);
                }
            });
        }
        if(capture_world && post_target && world && MM3D::CameraMidpoint::WorldProjection(projection) &&
           effects_scene.color==fb.GetColorBufferPhysicalAddress() && (write_depth_fb || pause_world_address==effects_scene.color)) {
            clean_world_draw=true;
            pause_world_address=effects_scene.color;
            pause_world_region=effects_scene.region;
        }
        if(overlay_boundary && post_target && capture_world)
            QueuePauseWorld(res_cache.GetSurface(framebuffer->color_id),effects_scene.region);
    } else if((!post_enabled && !MM3D::DepthOfField::enabled.load()&&!MM3D::AmbientOcclusion::enabled.load()) || inventory_owner)
        effects_scene={};
    if(capture_world && !clean_world_draw && !pause_world_queued && using_color_fb &&
       pause_world_address && pause_world_address==regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress())
        pause_world_frame.reset();
#endif

    // Begin rendering
    // Mapping indices may submit work and end an open pass. In batched mode
    // upload once before beginning the native pass, then reuse for its replays.
    if (accelerate && is_indexed && scheduler.ReplayBatchingEnabled()) SetupIndexArray();
    Scheduler::NativeDrawScope native_draw_scope{scheduler,
        (accelerate || cpu_interpolation) && !shadow_rendering};
    const auto draw_rect = fb_helper.DrawRect();
    renderpass_cache.BeginRendering(framebuffer, draw_rect);

    // Configure viewport and scissor
    const auto viewport = fb_helper.Viewport();
    pipeline_info.dynamic_info.viewport = Common::Rectangle<s32>{
        viewport.x,
        viewport.y,
        viewport.x + viewport.width,
        viewport.y + viewport.height,
    };
    pipeline_info.dynamic_info.scissor = draw_rect;
#ifdef ENABLE_MM3D_PRESENTATION
    auto guest_profile = std::find_if(mm3d_draw_profiles.begin(),mm3d_draw_profiles.end(),
        [](const auto& p){return !p.presentation && !p.atlas_selection && p.id == "@preview";});
    if (guest_profile == mm3d_draw_profiles.end())
        guest_profile = std::find_if(mm3d_draw_profiles.begin(),mm3d_draw_profiles.end(),
            [](const auto& p){return !p.presentation && !p.atlas_selection;});
    const auto transform_viewport=[&](const MM3D::Profiles::Profile& transform) {
        // Diagnostic screen-space transform; shader animation and guest data stay intact.
        // Preserve viewport orientation, including flipped/negative-height viewports.
        auto& bounds = pipeline_info.dynamic_info.viewport;
        const s32 dx = bounds.right - bounds.left;
        const s32 dy = bounds.bottom - bounds.top;
        if (std::abs(dx) >= 2 && std::abs(dy) >= 2) {
            const float scale = std::clamp(transform.scale, .0001f, 2.f);
            const s32 width = static_cast<s32>(dx * scale);
            const s32 height = static_cast<s32>(dy * scale);
            const s32 cx = bounds.left + dx / 2 + static_cast<s32>(dx * std::clamp(transform.y,-1.f,1.f));
            const s32 cy = bounds.top + dy / 2 + static_cast<s32>(dy * std::clamp(transform.x,-1.f,1.f));
            bounds.left = cx - width / 2;
            bounds.top = cy - height / 2;
            bounds.right = bounds.left + width;
            bounds.bottom = bounds.top + height;
            // Crop follows the transformed draw. Display X/Y are rotated relative to PICA X/Y.
            const auto& crop = transform.crop;
            auto& scissor = pipeline_info.dynamic_info.scissor;
            const s32 min_x = std::min(bounds.left,bounds.right), min_y = std::min(bounds.top,bounds.bottom);
            const s32 size_x = std::abs(bounds.right-bounds.left), size_y = std::abs(bounds.bottom-bounds.top);
            const s32 left = std::clamp<s32>(min_x+size_x*(1.f-crop[3]),scissor.left,scissor.right);
            const s32 right = std::clamp<s32>(min_x+size_x*(1.f-crop[1]),left,scissor.right);
            const s32 bottom = std::clamp<s32>(min_y+size_y*crop[0],scissor.bottom,scissor.top);
            const s32 top = std::clamp<s32>(min_y+size_y*crop[2],bottom,scissor.top);
            scissor = {u32(left),u32(top),u32(right),u32(bottom)};
            MM3D::Textures::scaled_draws.fetch_add(1);
        }
    };
    if (guest_profile != mm3d_draw_profiles.end()) transform_viewport(*guest_profile);
    MM3D::draw_probe.ObserveScissor(MM3D::guest_frames.load(),
        pica.vs_setup.GetProgramCodeHash(), regs.pipeline.num_vertices,
        pipeline_info.dynamic_info.scissor.left, pipeline_info.dynamic_info.scissor.top,
        pipeline_info.dynamic_info.scissor.right, pipeline_info.dynamic_info.scissor.bottom);
    if(guest_regions.info[0]>0 || padded_scene_copy) pipeline_cache.BindPipeline(pipeline_info,true);
#endif

    // Every replay must use the same geometry path as the original draw. CPU
    // shader output is already a triangle list in vertex_batch; do not route it
    // through the accelerated path's guest attribute/index bindings.
    const auto draw_batch = [&](std::optional<u32> vertex_count_limit = {}) -> bool {
        if (vertex_count_limit == 0) return true;
        if (accelerate) {
#ifdef ENABLE_MM3D_PRESENTATION
            if(use_gpu_particle_draw && gpu_particle_draw.count) {
                const auto native_layout=pipeline_info.state.vertex_layout;
                pipeline_info.state.vertex_layout=InterpolatedInputLayout();
                // Attribute conversion/emulation is part of the generated VS
                // key. Select its float-input variant as well as the layout.
                const bool ready=SetupVertexShader() && pipeline_cache.BindPipeline(pipeline_info,true);
                pipeline_info.state.vertex_layout=native_layout;
                SetupVertexShader();
                if(!ready)return AccelerateDrawBatchInternal(is_indexed, vertex_count_limit);
                auto draw=gpu_particle_draw;
                if(draw.phased)draw.offset=draw.sample_offsets[sample_slot];
                scheduler.Record([buffer=stream_buffer.Handle(),draw](vk::CommandBuffer cmdbuf) {
                    cmdbuf.bindVertexBuffers(0,buffer,draw.offset);
                    cmdbuf.draw(draw.count,1,0,0);
                });
                return true;
            }
#endif
            return AccelerateDrawBatchInternal(is_indexed, vertex_count_limit);
        }
        if (!pipeline_cache.BindPipeline(pipeline_info, true)) {
            return false;
        }
        if (cpu_interpolation) {
            auto draw = use_midpoint_cpu_draw ? midpoint_cpu_draw : native_cpu_draw;
            if(draw.phased)draw.offset=draw.sample_offsets[sample_slot];
            if (vertex_count_limit) draw.count = std::min(draw.count, *vertex_count_limit);
            scheduler.Record([buffer = stream_buffer.Handle(), draw](vk::CommandBuffer cmdbuf) {
                cmdbuf.bindVertexBuffers(0, buffer, draw.offset);
                cmdbuf.draw(draw.count, 1, 0, 0);
            });
            return true;
        }
        const u32 vertex_count = static_cast<u32>(vertex_batch.size());
        const u32 vertex_size = vertex_count * sizeof(HardwareVertex);
        const auto [buffer, offset, _] = stream_buffer.Map(vertex_size, sizeof(HardwareVertex));
        std::memcpy(buffer, vertex_batch.data(), vertex_size);
        stream_buffer.Commit(vertex_size);
        scheduler.Record([this, offset, vertex_count](vk::CommandBuffer cmdbuf) {
            cmdbuf.bindVertexBuffers(0, stream_buffer.Handle(), offset);
            cmdbuf.draw(vertex_count, 1, 0, 0);
        });
        return true;
    };
#ifdef ENABLE_MM3D_PRESENTATION
    if(MM3D::CameraMidpoint::suppress_transform_feedback.load() &&
       MM3D::CameraMidpoint::PresentPairs() && replay_geometry && !shadow_rendering &&
       using_color_fb && !use_pause &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL) {
        using namespace MM3D::CameraMidpoint;
        Matrix projection{},model=Identity();
        for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)
            projection[i][j]=pica.vs_setup.uniforms.f[i][j].ToFloat32();
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<4;++j)
            model[i][j]=pica.vs_setup.uniforms.f[20+i][j].ToFloat32();
        const auto& blend=pipeline_info.state.blending;
        const auto& textures=regs.texturing.main_config;
        using BF=Pica::FramebufferRegs::BlendFactor;
        if(blend.blend_enable && blend.src_color_blend_factor==BF::SourceAlpha &&
           blend.dst_color_blend_factor==BF::OneMinusSourceAlpha &&
           blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add &&
           blend.color_write_mask==15 && !pipeline_info.state.depth_stencil.stencil_test_enable &&
           TransformationFeedback(projection,model,
               midpoint_scene_copies.PreviousContains(MM3D::guest_frames.load(),
                   regs.texturing.texture0.GetPhysicalAddress()),regs.pipeline.num_vertices,
               unsigned(textures.texture0_enable)|(unsigned(textures.texture1_enable)<<1)|
                   (unsigned(textures.texture2_enable)<<2))) {
            vertex_batch.clear();return true;
        }
    }
#endif
    const bool succeeded = draw_batch();
    native_draw_scope.End();

#ifdef ENABLE_MM3D_PRESENTATION
    const bool midpoint_title_logo=[&] {
        if(!MM3D::CameraMidpoint::ReplayEnabled() ||
           pica.vs_setup.GetProgramCodeHash()!=0x89b1ab98da3d9241ULL ||
           pica.vs_setup.GetSwizzleDataHash()!=0x6f0b398b1fc186a9ULL)return false;
        auto camera=MM3D::CameraMidpoint::Identity();
        MM3D::CameraMidpoint::Matrix projection{};
        for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)
            projection[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
        for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
            camera[r][c]=pica.vs_setup.uniforms.f[70+r][c].ToFloat32();
        return MM3D::CameraMidpoint::TitleLogoCamera(camera,projection);
    }();
    // Immediate replay retains the original draw's geometry/textures. Only this
    // private diagnostic target gets a different camera; the guest target stays native.
    // Depth-disabled/always-pass perspective draws include sky and translucent
    // effects. Keep their native depth/blending state and original draw order;
    // perspective + verified shader identify this path, not depth testing alone.
    std::optional<MM3D::EffectCapture::MapReplay> map_trace;
    std::optional<MM3D::LinkPoseCapture::Replay> skeleton_trace;
    if(MM3D::LinkPoseCapture::Recording() &&
       MM3D::LinkPoseCapture::SampleReplay(MM3D::guest_frames.load(), regs.pipeline.num_vertices) &&
       !shadow_rendering && using_color_fb &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight())) {
        skeleton_trace.emplace();auto& t=*skeleton_trace;
        t.frame=MM3D::guest_frames.load();t.vertices=regs.pipeline.num_vertices;
        t.vertex_base=regs.pipeline.vertex_attributes.GetPhysicalBaseAddress();
        t.index_offset=is_indexed?u32(regs.pipeline.index_array.offset):0;
        t.gates=(MM3D::CameraMidpoint::ReplayEnabled()?1u:0u)|(replay_world?2u:0u)|
            (succeeded?4u:0u)|(MM3D::Widescreen::supported_layout.load()?8u:0u)|16u|32u|
            ((pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
              pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL)?64u:0u)|
            ((!pipeline_info.state.depth_stencil.stencil_test_enable || midpoint_stencil_frame==t.frame)?128u:0u)|
            (!guest_regions.info[0]?256u:0u)|(!use_pause?512u:0u)|
            ((viewport.x==0 && viewport.y==0 && viewport.width>0 && viewport.height>0)?1024u:0u)|
            (!midpoint_title_logo?2048u:0u);
        t.flags=(cpu_interpolation?32u:0u)|(accelerate?64u:0u);
        for(unsigned i=0;i<12;++i)t.camera[i]=pica.vs_setup.uniforms.f[70+i/4][i%4].ToFloat32();
    }
    if(MM3D::EffectCapture::Recording(MM3D::guest_frames.load()) &&
       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL) {
        MM3D::CameraMidpoint::Matrix p{};
        for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)p[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
        if(MM3D::WorldMapInterpolation::Projection(p)) {
            map_trace.emplace();auto& t=*map_trace;
            t.frame=MM3D::guest_frames.load();t.texture=regs.texturing.texture0.GetPhysicalAddress();
            t.vertices=regs.pipeline.num_vertices;
            t.owner=MM3D::InventoryInterpolation::Owner(t.frame,MM3D::LinkPoseCapture::interpolation_generation.load(),true);
            t.flags=(pica.CanReplayCpuVertices()?4u:0u)|(cpu_interpolation?32u:0u)|
                (use_pause?64u:0u)|(succeeded?128u:0u);
            t.gates=(MM3D::CameraMidpoint::ReplayEnabled()?1u:0u)|(replay_world?2u:0u)|
                (MM3D::Widescreen::supported_layout.load()?4u:0u)|(!shadow_rendering&&using_color_fb?8u:0u)|
                (MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight())?16u:0u)|
                ((!pipeline_info.state.depth_stencil.stencil_test_enable||midpoint_stencil_frame==t.frame)?32u:0u)|
                (!guest_regions.info[0]?64u:0u)|
                (viewport.x==0&&viewport.y==0&&viewport.width>0&&viewport.height>0?128u:0u);
        }
    }
    if(MM3D::CameraMidpoint::ReplayEnabled() && !midpoint_title_logo && replay_world && succeeded &&
       MM3D::Widescreen::supported_layout.load() && !shadow_rendering && using_color_fb &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL &&
       (!pipeline_info.state.depth_stencil.stencil_test_enable ||
        midpoint_stencil_frame==MM3D::guest_frames.load()) && !guest_regions.info[0] &&
       !use_pause && viewport.x==0 && viewport.y==0 && viewport.width>0 && viewport.height>0) {
        MM3D::InterpolationPerformance::Scope performance_replay{MM3D::InterpolationPerformance::Part::Replay};
        using namespace MM3D::CameraMidpoint;
        const auto now=std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        const auto cpu=MM3D::CameraLive::GetSnapshot();
        Matrix camera=Identity(),projection{};
        for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)
            projection[i][j]=pica.vs_setup.uniforms.f[i][j].ToFloat32();
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<4;++j)
            camera[i][j]=pica.vs_setup.uniforms.f[70+i][j].ToFloat32();
        bool matches=cpu.valid && now>=cpu.sampled_at_ms && now-cpu.sampled_at_ms<=100;
        double direction_length=0,direction_dot=0;
        for(unsigned i=0;i<3;++i) {
            matches &= std::abs(camera[i][3]-cpu.eye[i])<1.;
            const double direction=cpu.target[i]-cpu.eye[i];
            direction_length+=direction*direction;direction_dot-=direction*camera[i][2];
        }
        matches &= direction_length>1e-6 && direction_dot/std::sqrt(std::max(direction_length,1e-6))>.9999;
        const bool valid_transform=Rigid(camera) && WorldProjection(projection);
        const auto epoch=generation.load();
        if(epoch!=midpoint_generation || midpoint_width!=unsigned(viewport.width) || midpoint_height!=unsigned(viewport.height)) {
            midpoint_scene_clear.Reset();
            midpoint_history.Reset();world_map_history.Reset();glare_cpu_history={};world_glare_history={};dungeon_map_history.Reset();forest_particle_history.Reset();snow_history.Reset();fire_impact_history.Reset();leaf_particle_history.Reset();moth_history.Reset();message_history.Reset();message_glyphs={};message_override.reset();item_slide_history.Reset();item_slide_override.reset();file_select_history.Reset();file_select_override.reset();inventory_history.Reset();banner_history.Reset();magic_meter_history.Reset();heart_history.Reset();countdown_history.Reset();perfect_history.Reset();lens_history.Reset();letterbox_history.Reset();iris_history={};inventory_override.reset();torch_history.Reset();water_particle_history.Reset();water_model_history.Reset();moving_effect_history.Reset();mirror_projection_history.Reset();splash_cpu_history.Reset();burst_particle_history.Reset();spark_history.Reset();firework_history.Reset();chest_particle_history.Reset();sword_trail_history.Reset();shockwave_history.Reset();bubble_history.Reset();ice_particle_history.Reset();midpoint_target_frame.reset();midpoint_world_frame.reset();midpoint_opaque_world_frame.reset();midpoint_stencil_frame.reset();midpoint_generation=epoch;
            link_history.Reset();song_history.Reset();fire_effect_history.Reset();garo_flame_history.Reset();song_overrides.reset();fire_effect_overrides.reset();link_frame.reset();link_overrides={};
            midpoint_width=unsigned(viewport.width);midpoint_height=unsigned(viewport.height);
        }
        using CF=Pica::FramebufferRegs::CompareFunc;
        const auto compare=regs.framebuffer.output_merger.depth_test_func.Value();
        const bool valid_depth=!regs.framebuffer.output_merger.depth_test_enable ||
            compare==CF::Always || compare==CF::LessThan || compare==CF::LessThanOrEqual ||
            compare==CF::GreaterThan || compare==CF::GreaterThanOrEqual;
        if(valid_transform && valid_depth) {
            if(skeleton_trace)skeleton_trace->gates|=4096;
            if(map_trace)map_trace->gates|=256;
            // Sample both accepted and rejected cameras together. Title/attract
            // rendering can mix cameras; rejection counters alone cannot tell
            // an auxiliary draw from a stale CPU snapshot. Bound trace volume.
            if(MM3D::InputLatency::Active()) {
                static std::uint64_t trace_frame=~std::uint64_t{};
                static unsigned trace_draws[2]{};
                const auto frame=MM3D::guest_frames.load();
                if(trace_frame!=frame) { trace_frame=frame;trace_draws[0]=trace_draws[1]=0; }
                if(frame%30<2 && trace_draws[matches?1:0]++<24) {
                    LOG_INFO(Render_Vulkan,
                        "Camera match trace frame={} vertices={} matches={} cpu_valid={} age={} base={:08x} eye={},{},{} target={},{},{} camera={},{},{},{};{},{},{},{};{},{},{},{} lens={},{},{},{}",
                        frame,regs.pipeline.num_vertices,matches,cpu.valid,now-cpu.sampled_at_ms,cpu.base,
                        cpu.eye[0],cpu.eye[1],cpu.eye[2],cpu.target[0],cpu.target[1],cpu.target[2],
                        camera[0][0],camera[0][1],camera[0][2],camera[0][3],
                        camera[1][0],camera[1][1],camera[1][2],camera[1][3],
                        camera[2][0],camera[2][1],camera[2][2],camera[2][3],
                        projection[0][0],projection[1][1],projection[2][2],projection[2][3]);
                }
            }
            bool fallback=false;
            const auto map_owner=MM3D::InventoryInterpolation::Owner(MM3D::guest_frames.load(),
                MM3D::LinkPoseCapture::interpolation_generation.load(),true);
            auto map_model_view=MM3D::CameraMidpoint::Identity();
            for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
                map_model_view[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
            const bool map_camera=world_map_history.Recognize(MM3D::guest_frames.load(),
                map_owner,epoch,camera,projection,map_model_view);
            const auto map_half=world_map_history.Apply(MM3D::guest_frames.load(),now,
                map_owner,epoch,camera,projection,map_model_view,native_preview.load());
            // Map geometry already contains its current view transform. The
            // private projection applies the halfway camera/lens to every map
            // material; its shared skeleton must not interpolate it a second time.
            Matrix selected;
            if(map_camera) {
                fallback=!map_half;
                selected=map_half.value_or(projection);
                if(map_trace) {
                    map_trace->flags|=1u|(map_half?2u:0u);
                    for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)
                        map_trace->uniform_delta=std::max(map_trace->uniform_delta,float(std::abs(selected[r][c]-projection[r][c])));
                }
            } else {
                selected=midpoint_history.Preview(MM3D::guest_frames.load(),now,
                    camera,projection,matches,native_preview.load(),fallback);
            }
            if(skeleton_trace)skeleton_trace->flags|=(matches?1u:0u)|(fallback?2u:0u)|
                (map_camera?4u:0u)|(native_preview.load()?8u:0u);
            {
                auto& layer=prompt_layers["@camera_midpoint"];
                if(!layer) {
                    layer=std::make_unique<MM3D::PromptLayer>(instance,scheduler,renderpass_cache,true);
                    layer->profile.id="@camera_midpoint";layer->profile.source_top=true;
                    layer->profile.scale=.42f;layer->profile.x=.26f;layer->profile.y=-.26f;
                }
                const auto frame=MM3D::guest_frames.load();
                if(midpoint_target_frame!=frame) {
                    layer->NextFrame(midpoint_background());
                    midpoint_target_frame=frame;
                    midpoint_frame_interpolated=false;
                    if(midpoint_fade_frame!=frame) {
                        if(const auto fade=prompt_layers.find("@camera_midpoint_fade");fade!=prompt_layers.end())
                            fade->second->NextFrame();
                    }
                }
                const auto saved=pipeline_info;
                midpoint_projection=selected;
                const MM3D::LinkPoseCapture::LivePose* zora_head = nullptr;
                if(MM3D::LinkPoseCapture::Enabled() && !map_camera) {
                    const auto link_epoch=MM3D::LinkPoseCapture::interpolation_generation.load();
                    if(link_epoch!=link_generation) {
                        link_history.Reset();song_history.Reset();fire_effect_history.Reset();garo_flame_history.Reset();leaf_particle_history.Reset();moth_history.Reset();message_history.Reset();message_glyphs={};message_override.reset();item_slide_history.Reset();item_slide_override.reset();file_select_history.Reset();file_select_override.reset();inventory_history.Reset();banner_history.Reset();magic_meter_history.Reset();heart_history.Reset();countdown_history.Reset();perfect_history.Reset();lens_history.Reset();letterbox_history.Reset();iris_history={};inventory_override.reset();torch_history.Reset();water_particle_history.Reset();water_model_history.Reset();moving_effect_history.Reset();mirror_projection_history.Reset();splash_cpu_history.Reset();burst_particle_history.Reset();spark_history.Reset();firework_history.Reset();chest_particle_history.Reset();sword_trail_history.Reset();shockwave_history.Reset();bubble_history.Reset();ice_particle_history.Reset();song_overrides.reset();fire_effect_overrides.reset();link_frame.reset();link_generation=link_epoch;
                    }
                    if(link_frame!=frame) {
                        link_poses=MM3D::LinkPoseCapture::ForFrame(frame);link_frame=frame;
                    }
                    MM3D::LinkInterpolation::Palette palette;
                    for(unsigned bone=0;bone<10;++bone) {
                        palette[bone]=Identity();
                        for(unsigned i=0;i<12;++i)
                            palette[bone][i/4][i%4]=pica.vs_setup.uniforms.f[20+bone*3+i/4][i%4].ToFloat32();
                    }
                    // Sample consecutive frames of the verified song effect during
                    // an explicit timing trace, before midpoint uniforms are applied.
                    if(MM3D::InputLatency::Active() && frame%10<3) {
                        bool song_effect=false;
                        for(const auto& pose:link_poses) {
                            if(pose.signature!=0x04e3fb346228fd20ull ||
                               pose.pose.bones.size()!=4 || pose.bind.size()!=4)continue;
                            std::vector<MM3D::LinkPoseMath::Matrix> bones;
                            for(const auto& bone:pose.pose.bones)
                                bones.push_back(MM3D::LinkPoseMath::Expand(bone));
                            if(MM3D::LinkInterpolation::ResolvePalette(palette[0],pose,bones,Identity()))
                                song_effect=true;
                        }
                        if(song_effect) {
                            const auto& blend=pipeline_info.state.blending;
                            LOG_INFO(Render_Vulkan,
                                "Song effect draw frame={} vertices={} shader={:016x} swizzle={:016x} textures={:08x},{:08x},{:08x} blend={} src={} dst={} equation={}",
                                frame,regs.pipeline.num_vertices,pica.vs_setup.GetProgramCodeHash(),
                                pica.vs_setup.GetSwizzleDataHash(),regs.texturing.texture0.GetPhysicalAddress(),
                                regs.texturing.texture1.GetPhysicalAddress(),regs.texturing.texture2.GetPhysicalAddress(),
                                unsigned(blend.blend_enable),unsigned(blend.src_color_blend_factor.Value()),
                                unsigned(blend.dst_color_blend_factor.Value()),unsigned(blend.color_blend_eq.Value()));
                            const auto& uniforms=pica.vs_setup.uniforms.f;
                            for(unsigned index=0;index<uniforms.size();++index) {
                                const auto& v=uniforms[index];
                                LOG_INFO(Render_Vulkan,"Song effect uniform frame={} vertices={} index={} value={},{},{},{}",
                                    frame,regs.pipeline.num_vertices,index,v.x.ToFloat32(),v.y.ToFloat32(),
                                    v.z.ToFloat32(),v.w.ToFloat32());
                            }
                        }
                    }
                    std::optional<double> shrine_height_ratio;
                    song_overrides.reset();fire_effect_overrides.reset();
                    if(pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
                       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL) {
                        MM3D::SongEffectInterpolation::Values values{};
                        for(unsigned r=0;r<MM3D::SongEffectInterpolation::Rows.size();++r)for(unsigned c=0;c<4;++c)
                            values[r][c]=pica.vs_setup.uniforms.f[MM3D::SongEffectInterpolation::Rows[r]][c].ToFloat32();
                        const auto& blend=pipeline_info.state.blending;
                        using BF=Pica::FramebufferRegs::BlendFactor;
                        const bool portal=MM3D::SongEffectInterpolation::BossEntrance(regs.pipeline.num_vertices,values);
                        const auto& textures=regs.texturing.main_config;
                        const unsigned texture_mask=unsigned(textures.texture0_enable) |
                            (unsigned(textures.texture1_enable)<<1) | (unsigned(textures.texture2_enable)<<2);
                        if(blend.blend_enable && blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add &&
                           blend.color_write_mask==15 && pipeline_info.state.depth_stencil.depth_test_enable &&
                           !pipeline_info.state.depth_stencil.stencil_test_enable) {
                            namespace Fire=MM3D::FireEffectInterpolation;
                            Fire::Tev tev{};const auto stages=regs.texturing.GetTevStages();
                            for(unsigned i=0;i<6;++i)tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,
                                stages[i].ops_raw,stages[i].const_color,stages[i].scales_raw};
                            if (regs.pipeline.num_vertices == 96 && texture_mask == 7 &&
                                blend.src_color_blend_factor == BF::SourceAlpha &&
                                blend.dst_color_blend_factor == BF::One &&
                                !pipeline_info.state.depth_stencil.depth_write_enable &&
                                tev == Fire::ShrineWall::Material) {
                                const auto half = fire_effect_history.shrine_walls.Apply(
                                    frame, values, camera, palette[0]);
                                if (half && !fallback && !native_preview.load()) {
                                    fire_effect_overrides = half->uv;
                                    shrine_height_ratio = half->height_ratio;
                                }
                            } else if(const auto kind=Fire::Identify(regs.pipeline.num_vertices,texture_mask,
                                    unsigned(blend.src_color_blend_factor.Value()),unsigned(blend.dst_color_blend_factor.Value()),
                                    pipeline_info.state.depth_stencil.depth_write_enable,values,tev)) {
                                fire_effect_overrides=fire_effect_history.Apply(frame,{
                                    regs.texturing.texture0.GetPhysicalAddress(),
                                    textures.texture1_enable?regs.texturing.texture1.GetPhysicalAddress():0u,
                                    textures.texture2_enable?regs.texturing.texture2.GetPhysicalAddress():0u,epoch,*kind},
                                    values,!fallback && !native_preview.load());
                            }
                        }
                        const auto* waterfall=MM3D::SongEffectInterpolation::WoodfallWater(regs.pipeline.num_vertices,values,texture_mask);
                        const bool epona=MM3D::SongEffectInterpolation::EponaSingleTexture(regs.pipeline.num_vertices,values,texture_mask).has_value();
                        const auto* moon=MM3D::SongEffectInterpolation::MoonEffect(regs.pipeline.num_vertices,values,texture_mask);
                        namespace Bay=MM3D::GreatBayWaterInterpolation;
                        const auto bay=Bay::Identify(regs.pipeline.num_vertices,texture_mask,values);
                        auto coastal=MM3D::CoastalWaterInterpolation::Identify(regs.pipeline.num_vertices,texture_mask,values);
                        bool bay_material=false,coastal_material=false;
                        if(bay || coastal) {
                            Bay::Tev tev{};const auto stages=regs.texturing.GetTevStages();
                            for(unsigned i=0;i<6;++i)tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,
                                stages[i].ops_raw,stages[i].const_color,stages[i].scales_raw};
                            if(bay)bay_material=Bay::MatchesMaterial(*bay,unsigned(blend.src_color_blend_factor.Value()),
                                unsigned(blend.dst_color_blend_factor.Value()),
                                pipeline_info.state.depth_stencil.depth_write_enable,tev);
                            if(coastal)coastal=MM3D::CoastalWaterInterpolation::IdentifyMaterial(
                                regs.pipeline.num_vertices,texture_mask,values,
                                unsigned(blend.src_color_blend_factor.Value()),unsigned(blend.dst_color_blend_factor.Value()),
                                pipeline_info.state.depth_stencil.depth_write_enable,tev);
                            coastal_material=coastal.has_value();
                        }
                        if((coastal_material || bay_material || (MM3D::SongEffectInterpolation::Recognized(regs.pipeline.num_vertices,values,texture_mask) &&
                           (!moon || (!pipeline_info.state.depth_stencil.depth_write_enable &&
                            unsigned(blend.color_blend_eq.Value())==moon->equation &&
                            blend.dst_color_blend_factor==(moon->additive?BF::One:BF::OneMinusSourceAlpha))) &&
                           (!epona || (!pipeline_info.state.depth_stencil.depth_write_enable && blend.dst_color_blend_factor==BF::One)) &&
                           (!waterfall || (texture_mask==waterfall->texture_mask &&
                            !pipeline_info.state.depth_stencil.depth_write_enable &&
                            blend.dst_color_blend_factor==(waterfall->additive?BF::One:BF::OneMinusSourceAlpha))) &&
                           (!portal || (textures.texture0_enable && textures.texture1_enable && textures.texture2_enable &&
                            !pipeline_info.state.depth_stencil.depth_write_enable && blend.dst_color_blend_factor==BF::One)) &&
                           blend.src_color_blend_factor==BF::SourceAlpha &&
                           (blend.dst_color_blend_factor==BF::One || blend.dst_color_blend_factor==BF::OneMinusSourceAlpha))) &&
                           blend.blend_enable &&
                           (blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add || (moon && moon->equation==2)) &&
                           pipeline_info.state.depth_stencil.depth_test_enable &&
                           !pipeline_info.state.depth_stencil.stencil_test_enable && blend.color_write_mask==15) {
                            song_overrides=song_history.Apply(frame,{
                                regs.pipeline.vertex_attributes.GetPhysicalBaseAddress(),
                                regs.texturing.texture0.GetPhysicalAddress(),(epona || (coastal_material && !(texture_mask&2)))?0u:regs.texturing.texture1.GetPhysicalAddress(),
                                (epona || (coastal_material && !(texture_mask&4)))?0u:regs.texturing.texture2.GetPhysicalAddress(),unsigned(blend.dst_color_blend_factor.Value())|(texture_mask<<8)|(unsigned(blend.color_blend_eq.Value())<<16)|(coastal_material?1u<<24:0u),
                                regs.pipeline.num_vertices,is_indexed?u32(regs.pipeline.index_array.offset):0},
                                values,!fallback && !native_preview.load(),texture_mask,coastal_material?coastal:std::nullopt);
                        }
                    }
                    {
                        MM3D::InterpolationPerformance::Scope performance_skeleton{MM3D::InterpolationPerformance::Part::Skeleton};
                        link_overrides=link_history.Apply(frame,now,camera,palette,link_poses,
                            !fallback && !native_preview.load(),regs.pipeline.num_vertices);
                        if (shrine_height_ratio && !link_overrides[0]) {
                            auto wall = palette[0];
                            for (unsigned r = 0; r < 3; ++r)
                                wall[r][1] *= *shrine_height_ratio;
                            link_overrides[0] = wall;
                        }
                        if (cpu_interpolation && regs.pipeline.num_vertices == 1800 &&
                            !fallback && !native_preview.load() && MM3D::LinkPoseCapture::interpolate_actors)
                            zora_head = MM3D::LinkInterpolation::ZoraHeadHistory::Owner(palette, link_poses);
                        if(skeleton_trace) {
                            skeleton_trace->poses=unsigned(link_poses.size());
                            for(unsigned slot=0;slot<link_overrides.size();++slot)if(link_overrides[slot]) {
                                skeleton_trace->overrides|=1u<<slot;
                                float delta=0;
                                for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
                                    delta=std::max(delta,float(std::abs((*link_overrides[slot])[r][c]-palette[slot][r][c])));
                                if(delta>1e-5f)skeleton_trace->changed|=1u<<slot;
                                skeleton_trace->uniform_delta=std::max(skeleton_trace->uniform_delta,delta);
                            }
                        }
                    }
                    if(MM3D::InputLatency::Active() && frame%10<3 &&
                       (regs.pipeline.num_vertices==4 || regs.pipeline.num_vertices==18 ||
                        regs.pipeline.num_vertices==24)) {
                        for(const auto& pose:link_poses) {
                            if(pose.signature!=0x09e2df0cf6765f8eull)continue;
                            const bool glow=MM3D::LinkInterpolation::FairyGlow(palette[0],pose,regs.pipeline.num_vertices);
                            if(!glow && !MM3D::LinkInterpolation::Identify(palette[0],pose))continue;
                            const auto output=link_overrides[0].value_or(palette[0]);
                            LOG_INFO(Render_Vulkan,
                                "Fairy alignment frame={} instance={:08x} vertices={} glow={} cpu_match={} fallback={} override={} camera={},{},{} native={},{},{} output={},{},{}",
                                frame,pose.pose.instance,regs.pipeline.num_vertices,glow,matches,fallback,
                                bool(link_overrides[0]),camera[0][3],camera[1][3],camera[2][3],
                                palette[0][0][3],palette[0][1][3],palette[0][2][3],
                                output[0][3],output[1][3],output[2][3]);
                        }
                    }
                    if(MM3D::InputLatency::Active() && frame%10==0 &&
                       regs.pipeline.num_vertices==1284 &&
                       std::any_of(link_poses.begin(),link_poses.end(),[](const auto& pose) {
                           return pose.signature==0x79937db4f6cb5c95ull;
                       })) {
                        const auto scale=[](const auto& m) {
                            return std::sqrt(m[0][0]*m[0][0]+m[1][0]*m[1][0]+m[2][0]*m[2][0]);
                        };
                        for(const auto& pose:link_poses)if(pose.signature==0x79937db4f6cb5c95ull) {
                            for(unsigned bone=0;bone<pose.pose.bones.size();++bone)
                                LOG_INFO(Render_Vulkan,"Deku pipe skeleton frame={} instance={} bone={} scale={}",
                                    frame,pose.pose.instance,bone,scale(MM3D::LinkPoseMath::Expand(pose.pose.bones[bone])));
                        }
                        for(unsigned slot=0;slot<6;++slot)
                            LOG_INFO(Render_Vulkan,
                                "Deku pipe interpolation frame={} slot={} fallback={} comparison={} override={} scale={} midpoint_scale={}",
                                frame,slot,fallback,native_preview.load(),bool(link_overrides[slot]),
                                scale(palette[slot]),link_overrides[slot]?scale(*link_overrides[slot]):-1.0);
                    }
                }
                // The mirror face is a projected texture on opaque walls.
                // Its world-space projector is independent of the wall model
                // and camera; interpolate it once and share it across receivers.
                {
                    using BF = Pica::FramebufferRegs::BlendFactor;
                    const auto& blend = pipeline_info.state.blending;
                    const auto& depth = pipeline_info.state.depth_stencil;
                    const auto& tex = regs.texturing.main_config;
                    if (!map_camera && depth.depth_test_enable && depth.depth_write_enable &&
                        !depth.stencil_test_enable && blend.color_write_mask == 15 &&
                        (!blend.blend_enable ||
                         (blend.src_color_blend_factor == BF::One &&
                          blend.dst_color_blend_factor == BF::Zero &&
                          blend.color_blend_eq == Pica::FramebufferRegs::BlendEquation::Add))) {
                        namespace M = MM3D::MirrorProjectionInterpolation;
                        const unsigned mask = unsigned(tex.texture0_enable) |
                            (unsigned(tex.texture1_enable) << 1) | (unsigned(tex.texture2_enable) << 2);
                        if (mask == 3) {
                            M::Sample sample{Identity(), fs_data.const_color[2].w};
                            for (unsigned r = 0; r < 3; ++r) for (unsigned c = 0; c < 4; ++c)
                                sample.projection[r][c] = pica.vs_setup.uniforms.f[14 + r][c].ToFloat32();
                            M::Tev tev{};
                            const auto stages = regs.texturing.GetTevStages();
                            for (unsigned i = 0; i < 6; ++i)
                                tev[i] = {stages[i].sources_raw, stages[i].modifiers_raw,
                                    stages[i].ops_raw, stages[i].const_color, stages[i].scales_raw};
                            if (M::Recognized(mask, tev, sample.projection)) {
                                const auto half = mirror_projection_history.Apply(frame,
                                    {regs.texturing.texture1.GetPhysicalAddress(), epoch}, sample);
                                if (half && !fallback && !native_preview.load()) {
                                    mirror_projection_override = half;
                                    fs_data_dirty = true;
                                }
                            }
                        }
                    }
                }
                std::optional<MM3D::ShopCursor::Vec> old_slot;
                float slot_phase=0;
                if(!native_preview.load() && MM3D::ShopCursor::Recent(frame)) {
                    auto model=Identity();
                    for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
                        model[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
                    if(const auto change=MM3D::ShopCursor::Resolve(frame,
                            MM3D::LinkPoseCapture::interpolation_generation.load(),Multiply(camera,model))) {
                        // Interpolate the pulse normally. Anchor the bracket at
                        // one accepted item on every generated presentation.
                        auto half=link_overrides[0].value_or(model);
                        MM3D::ShopCursor::Vec delta{};
                        for(unsigned r=0;r<3;++r) {
                            half[r][3]=model[r][3];
                            for(unsigned c=0;c<3;++c)
                                delta[r]+=float(camera[c][r])*change->world[c];
                        }
                        link_overrides[0]=half;
                        old_slot=delta;
                        slot_phase=change->phase;
                    }
                }
                // Water impacts use independent model instances, not actor bones.
                // Recover their world transforms so camera movement is applied
                // once by the ordinary midpoint projection on both CPU and GPU.
                {
                    using BF=Pica::FramebufferRegs::BlendFactor;
                    const auto& blend=pipeline_info.state.blending;
                    const auto& depth=pipeline_info.state.depth_stencil;
                    const auto& tex=regs.texturing.main_config;
                    const unsigned count=regs.pipeline.num_vertices;
                    if((count==120 || count==192 || count==288) && !map_camera &&
                       blend.blend_enable && blend.src_color_blend_factor==BF::SourceAlpha &&
                       blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add &&
                       blend.color_write_mask==15 && depth.depth_test_enable &&
                       !depth.depth_write_enable && !depth.stencil_test_enable) {
                        namespace W=MM3D::WaterModelInterpolation;
                        W::Sample sample{};auto model=Identity();
                        for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
                            model[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
                        sample.model=MM3D::CameraMidpoint::Multiply(camera,model);
                        for(unsigned r=0;r<6;++r)for(unsigned c=0;c<4;++c)
                            sample.uv[r][c]=pica.vs_setup.uniforms.f[MM3D::SongEffectInterpolation::Rows[r]][c].ToFloat32();
                        const unsigned mask=unsigned(tex.texture0_enable)|(unsigned(tex.texture1_enable)<<1)|
                            (unsigned(tex.texture2_enable)<<2);
                        W::Tev tev{};const auto stages=regs.texturing.GetTevStages();
                        for(unsigned i=0;i<6;++i)tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,
                            stages[i].ops_raw,stages[i].const_color,stages[i].scales_raw};
                        if(const auto kind=W::Identify(count,mask,unsigned(blend.dst_color_blend_factor.Value()),sample.uv,tev)) {
                            const auto alpha_stage=W::Patterns[*kind].alpha_stage;
                            sample.alpha=float(tev[alpha_stage][3]>>24)/255.f;
                            const auto half=water_model_history.Apply(frame,
                                {regs.texturing.texture0.GetPhysicalAddress(),
                                 tex.texture1_enable?regs.texturing.texture1.GetPhysicalAddress():0u,
                                 tex.texture2_enable?regs.texturing.texture2.GetPhysicalAddress():0u,epoch,*kind},sample);
                            if(half && !fallback && !native_preview.load()) {
                                link_overrides[0]=MM3D::CameraMidpoint::Multiply(MM3D::CameraMidpoint::InverseRigid(camera),half->model);
                                song_overrides=half->uv;
                                water_model_alpha_override=std::pair{alpha_stage,half->alpha};fs_data_dirty=true;
                            }
                        }
                    }
                }
                // Moving flame and wake layers need per-instance histories;
                // sharing only texture addresses would mix nearby enemies.
                {
                    using BF=Pica::FramebufferRegs::BlendFactor;
                    const auto& blend=pipeline_info.state.blending;
                    const auto& depth=pipeline_info.state.depth_stencil;
                    const unsigned count=regs.pipeline.num_vertices;
                    const bool effect_quad=count==6 && regs.texturing.texture0.width==64 &&
                        regs.texturing.texture0.height==64 && regs.vs.max_input_attribute_index==2 &&
                        regs.vs.GetRegisterForAttribute(0)==0 && regs.vs.GetRegisterForAttribute(1)==4 &&
                        regs.vs.GetRegisterForAttribute(2)==1;
                    const bool alpha_song=count==90 && blend.dst_color_blend_factor==BF::OneMinusSourceAlpha;
                    if((effect_quad || count==96 || count==12 || count==24 || count==30 || count==60 || count==90 || count==144 || count==180 || count==324) && !map_camera &&
                       blend.blend_enable && blend.src_color_blend_factor==BF::SourceAlpha &&
                       (blend.dst_color_blend_factor==BF::One || alpha_song) &&
                       blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add &&
                       blend.color_write_mask==15 && depth.depth_test_enable &&
                       !depth.depth_write_enable && !depth.stencil_test_enable) {
                        namespace E=MM3D::MovingEffectInterpolation;
                        E::Sample sample{};auto model=Identity();
                        for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
                            model[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
                        sample.model=Multiply(camera,model);
                        for(unsigned r=0;r<6;++r)for(unsigned c=0;c<4;++c)
                            sample.uv[r][c]=pica.vs_setup.uniforms.f[MM3D::SongEffectInterpolation::Rows[r]][c].ToFloat32();
                        const auto& tex=regs.texturing.main_config;
                        const unsigned mask=unsigned(tex.texture0_enable)|(unsigned(tex.texture1_enable)<<1)|(unsigned(tex.texture2_enable)<<2);
                        E::Tev tev{};const auto stages=regs.texturing.GetTevStages();
                        for(unsigned i=0;i<6;++i)tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,
                            stages[i].ops_raw,stages[i].const_color,stages[i].scales_raw};
                        const auto kind=E::Identify(count,mask,sample.uv,tev);
                        const auto mesh=kind?E::MeshIndex(*kind,pica.vs_setup.uniforms.f[90][1].ToFloat32()):std::nullopt;
                        if (mesh && E::AlphaBlend(*kind) == alpha_song &&
                           (*kind != E::RanchUfo || regs.texturing.texture0.GetPhysicalAddress() ==
                                                    regs.texturing.texture1.GetPhysicalAddress())) {
                            if(E::AnimatedColors(*kind))for(unsigned stage=0;stage<6;++stage)for(unsigned c=0;c<4;++c)
                                sample.colors[stage][c]=fs_data.const_color[stage][c];
                            const auto half=moving_effect_history.Apply(frame,
                                {tex.texture0_enable?regs.texturing.texture0.GetPhysicalAddress():0u,
                                 tex.texture1_enable?regs.texturing.texture1.GetPhysicalAddress():0u,
                                 tex.texture2_enable?regs.texturing.texture2.GetPhysicalAddress():0u,epoch,*kind,*mesh},sample);
                            if(half && !fallback && !native_preview.load()) {
                                if(!E::PoundRing(*kind) && (effect_quad || E::Mirrored(*kind) || !link_overrides[0]))link_overrides[0]=Multiply(InverseRigid(camera),half->model);
                                if (*kind == E::RanchUfo)
                                    fire_effect_overrides = half->uv; // full UV rotation and pivot
                                else if (!effect_quad && mask)
                                    song_overrides = half->uv;
                                if(E::AnimatedColors(*kind)){moving_effect_colors=half->colors;fs_data_dirty=true;}
                            }
                        }
                    }
                }
                if (cpu_interpolation || gpu_effect_inputs.Ready()) {
                    MM3D::InterpolationPerformance::Scope cpu_replay_timing{
                        MM3D::InterpolationPerformance::Part::CpuVertexReplay};
                    const MM3D::GpuInterpolation::View effect_replay{
                        accelerate?gpu_effect_inputs.Inputs():pica.GetCpuVertexReplay().Inputs(),
                        accelerate?gpu_effect_inputs.Order():pica.GetCpuVertexReplay().Order()};
                    // Override only verified particle input layouts. Work
                    // on a copy; the native draw and its replay cache stay intact.
                    std::vector<Pica::AttributeBuffer> particle_inputs, particle_previous_inputs;
                    bool phase_particle_motion=false,phase_flame_tiles=false;
                    std::optional<Matrix> moth_override;
                    const auto& blend = pipeline_info.state.blending;
                    using BF = Pica::FramebufferRegs::BlendFactor;
                    if (world_glare && !map_camera) {
                        auto model = Identity();
                        for (unsigned r = 0; r < 3; ++r)
                            for (unsigned c = 0; c < 4; ++c)
                                model[r][c] = pica.vs_setup.uniforms.f[20 + r][c].ToFloat32();
                        // Only the world-space strip carries the live corners.
                        // Its companion draw uses the same texture with a local transform.
                        if (Near(Multiply(camera, model), Identity(), .001)) {
                            const auto& inputs = effect_replay.Inputs();
                            const auto sample = MM3D::GlareInterpolation::DecodeWorld(
                                inputs.size(), effect_replay.Order(), fs_data.const_color[1][3],
                                [&](unsigned i, unsigned a, unsigned c) { return inputs[i][a][c].ToFloat32(); });
                            if (sample) {
                                const auto half = world_glare_history.Apply(frame,
                                    {regs.texturing.texture0.GetPhysicalAddress(),
                                     regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(), epoch}, *sample);
                                if (half && !fallback && !native_preview.load() && !link_overrides[0]) {
                                    particle_inputs = inputs;
                                    phase_particle_motion = true;
                                    for (unsigned i = 0; i < half->points.size(); ++i)
                                        for (unsigned c = 0; c < 3; ++c)
                                            particle_inputs[i][0][c] = Pica::f24::FromFloat32(half->points[i][c]);
                                    auto& colors = moving_effect_colors.emplace();
                                    for (unsigned stage = 0; stage < colors.size(); ++stage)
                                        for (unsigned c = 0; c < 4; ++c)
                                            colors[stage][c] = fs_data.const_color[stage][c];
                                    colors[1][3] = half->alpha;
                                    fs_data_dirty = true;
                                }
                            }
                        }
                    }
                    if(regs.pipeline.num_vertices==54 && !map_camera &&
                       regs.pipeline.triangle_topology==Pica::PipelineRegs::TriangleTopology::Strip &&
                       regs.vs.max_input_attribute_index==4 && regs.vs.GetRegisterForAttribute(0)==0 &&
                       regs.vs.GetRegisterForAttribute(1)==3 && regs.vs.GetRegisterForAttribute(2)==4 &&
                       regs.vs.GetRegisterForAttribute(3)==5 && regs.vs.GetRegisterForAttribute(4)==6 &&
                       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
                       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL &&
                       blend.blend_enable && blend.src_color_blend_factor==BF::SourceAlpha &&
                       blend.dst_color_blend_factor==BF::One && blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add &&
                       blend.color_write_mask==15 && pipeline_info.state.depth_stencil.depth_test_enable &&
                       !pipeline_info.state.depth_stencil.depth_write_enable && !pipeline_info.state.depth_stencil.stencil_test_enable &&
                       regs.texturing.main_config.texture0_enable && regs.texturing.main_config.texture1_enable &&
                       regs.texturing.main_config.texture2_enable) {
                        namespace G=MM3D::GaroFlameInterpolation;
                        namespace F=MM3D::FireEffectInterpolation;
                        F::Values uv{};F::Tev tev{};const auto stages=regs.texturing.GetTevStages();
                        for(unsigned r=0;r<6;++r) {
                            for(unsigned c=0;c<4;++c)uv[r][c]=pica.vs_setup.uniforms.f[F::Rows[r]][c].ToFloat32();
                            tev[r]={stages[r].sources_raw,stages[r].modifiers_raw,stages[r].ops_raw,stages[r].const_color,stages[r].scales_raw};
                        }
                        const auto& replay=effect_replay;
                        if(F::Identify(54,7,6,1,false,uv,tev)==4u) {
                            std::vector<G::Vertex> inputs(replay.Inputs().size());
                            for(unsigned i=0;i<inputs.size();++i)for(unsigned a=0;a<5;++a)for(unsigned c=0;c<4;++c)
                                inputs[i][a][c]=replay.Inputs()[i][a][c].ToFloat32();
                            if(const auto ribbon=G::Decode(inputs,replay.Order())) {
                                auto model=Identity();
                                for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)model[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
                                const auto half=garo_flame_history.Apply(frame,{
                                    regs.texturing.texture0.GetPhysicalAddress(),regs.texturing.texture1.GetPhysicalAddress(),
                                    regs.texturing.texture2.GetPhysicalAddress(),epoch},*ribbon,Multiply(camera,model));
                                if(half && !fallback && !native_preview.load() && !link_overrides[0]) {
                                    particle_inputs=replay.Inputs();
                                    for(unsigned i=0;i<20;++i)for(unsigned c=0;c<3;++c)
                                        particle_inputs[half->indices[i]][0][c]=Pica::f24::FromFloat32(half->points[i][c]);
                                }
                            }
                        }
                    }
                    if(regs.pipeline.triangle_topology==Pica::PipelineRegs::TriangleTopology::Strip &&
                       regs.pipeline.num_vertices<=768 && effect_replay.Inputs().size()<=513 &&
                       regs.vs.max_input_attribute_index==2 && regs.vs.GetRegisterForAttribute(0)==0 &&
                       regs.vs.GetRegisterForAttribute(1)==3 && regs.vs.GetRegisterForAttribute(2)==4 &&
                       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
                       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL &&
                       blend.blend_enable && blend.src_color_blend_factor==BF::SourceAlpha &&
                       blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add && blend.color_write_mask==15 &&
                       pipeline_info.state.depth_stencil.depth_test_enable &&
                       !pipeline_info.state.depth_stencil.depth_write_enable &&
                       !pipeline_info.state.depth_stencil.stencil_test_enable && regs.texturing.main_config.texture0_enable &&
                       !regs.texturing.main_config.texture1_enable && !regs.texturing.main_config.texture2_enable) {
                        namespace Ice=MM3D::IceParticleInterpolation;
                        Ice::Tev tev{};
                        const auto stages=regs.texturing.GetTevStages();
                        for(unsigned i=0;i<stages.size();++i)
                            tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,stages[i].ops_raw,
                                stages[i].const_color,stages[i].scales_raw};
                        const auto kind=Ice::Material(tev);
                        // Water-freeze circles and mist use additive blending. Enemy freeze
                        // particles with the same geometry also use ordinary alpha blending.
                        const bool water_freeze=(kind==Ice::Kind::FreezeMist && regs.texturing.texture0.width==128 &&
                            regs.texturing.texture0.height==128) || (kind==Ice::Kind::FreezeShard &&
                            regs.texturing.texture0.width==32 && regs.texturing.texture0.height==32);
                        const bool additive=blend.dst_color_blend_factor==BF::One;
                        const bool alpha_blend=blend.dst_color_blend_factor==BF::OneMinusSourceAlpha;
                        const bool ice=(additive && (kind==Ice::Kind::Breath || water_freeze)) ||
                            (alpha_blend && (kind==Ice::Kind::Pop || kind==Ice::Kind::FreezeMist ||
                                             kind==Ice::Kind::FreezeShard));
                        const bool wart_pop=(alpha_blend || additive) && MM3D::BubbleInterpolation::PopMaterial(tev);
                        if(ice || wart_pop) {
                            const auto& replay=effect_replay;
                            std::vector<Ice::Vertex> inputs(replay.Inputs().size());
                            for(unsigned i=0;i<inputs.size();++i)for(unsigned a=0;a<3;++a)for(unsigned c=0;c<4;++c)
                                inputs[i][a][c]=replay.Inputs()[i][a][c].ToFloat32();
                            const auto quads=wart_pop?MM3D::BubbleInterpolation::Decode(inputs,replay.Order(),true):
                                Ice::Decode(inputs,replay.Order(),kind);
                            if(quads) {
                                std::vector<Ice::Quad> previous_tiles;
                                const auto texture=regs.texturing.texture0.GetPhysicalAddress();
                                const auto half=wart_pop?bubble_history.Apply(frame,{texture,epoch},*quads,true):
                                    ice_particle_history.Apply(frame,texture,epoch,kind,*quads,&previous_tiles);
                                if(half && !fallback && !native_preview.load()) {
                                    const auto write=[&](auto& inputs,const auto& samples) {
                                        inputs=replay.Inputs();
                                        for(const auto& q:samples)for(unsigned v=0;v<4;++v) {
                                            for(unsigned c=0;c<3;++c)
                                                inputs[q.indices[v]][0][c]=Pica::f24::FromFloat32(q.vertices[v][0][c]);
                                            inputs[q.indices[v]][1][3]=Pica::f24::FromFloat32(q.vertices[v][1][3]);
                                            for(unsigned c=0;c<2;++c)
                                                inputs[q.indices[v]][2][c]=Pica::f24::FromFloat32(q.vertices[v][2][c]);
                                        }
                                    };
                                    write(particle_inputs,*half);
                                    if(!previous_tiles.empty())write(particle_previous_inputs,previous_tiles);
                                }
                            }
                        }
                    }
                    const bool burst_flame = regs.vs.max_input_attribute_index == 4 &&
                        regs.vs.GetRegisterForAttribute(3) == 5 && regs.vs.GetRegisterForAttribute(4) == 6 &&
                        regs.texturing.main_config.texture1_enable && regs.texturing.main_config.texture2_enable &&
                        blend.dst_color_blend_factor == BF::One;
                    const bool burst_sprite = regs.vs.max_input_attribute_index == 2 &&
                        !regs.texturing.main_config.texture1_enable && !regs.texturing.main_config.texture2_enable &&
                        blend.dst_color_blend_factor == BF::OneMinusSourceAlpha;
                    if ((burst_flame || burst_sprite) &&
                        pica.vs_setup.GetProgramCodeHash() == 0x89b1ab98da3d9241ULL &&
                        pica.vs_setup.GetSwizzleDataHash() == 0x6f0b398b1fc186a9ULL &&
                        regs.pipeline.triangle_topology == Pica::PipelineRegs::TriangleTopology::Strip &&
                        regs.pipeline.num_vertices <= 768 && effect_replay.Inputs().size() <= 513 &&
                        regs.vs.GetRegisterForAttribute(0) == 0 && regs.vs.GetRegisterForAttribute(1) == 3 &&
                        regs.vs.GetRegisterForAttribute(2) == 4 && regs.texturing.main_config.texture0_enable &&
                        blend.blend_enable && blend.src_color_blend_factor == BF::SourceAlpha &&
                        blend.color_blend_eq == Pica::FramebufferRegs::BlendEquation::Add && blend.color_write_mask == 15 &&
                        pipeline_info.state.depth_stencil.depth_test_enable &&
                        !pipeline_info.state.depth_stencil.depth_write_enable &&
                        !pipeline_info.state.depth_stencil.stencil_test_enable) {
                        const auto& replay = effect_replay;
                        const unsigned attributes = burst_flame ? 5 : 3;
                        std::vector<MM3D::BurstParticleInterpolation::Vertex> inputs(replay.Inputs().size());
                        for (unsigned i = 0; i < inputs.size(); ++i)
                            for (unsigned a = 0; a < attributes; ++a)
                                for (unsigned c = 0; c < 4; ++c)
                                    inputs[i][a][c] = replay.Inputs()[i][a][c].ToFloat32();
                        std::array<std::array<u32,5>,6> burst_tev{};
                        const auto stages=regs.texturing.GetTevStages();
                        for(unsigned i=0;i<6;++i)burst_tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,
                            stages[i].ops_raw,stages[i].const_color,stages[i].scales_raw};
                        if (const auto quads = MM3D::BurstParticleInterpolation::Decode(inputs, replay.Order(), attributes,
                            MM3D::BurstParticleInterpolation::BombMaterial(burst_tev),
                            regs.texturing.texture0.width == 256 && regs.texturing.texture0.height == 32)) {
                            const auto kind = quads->front().kind;
                            // One hit can submit several blood clouds with the same texture.
                            // Each cloud keeps its own index buffer across guest frames.
                            const u32 blood_buffer = is_indexed && MM3D::BurstParticleInterpolation::IsBlood(kind)
                                ? regs.pipeline.vertex_attributes.GetPhysicalBaseAddress() + regs.pipeline.index_array.offset
                                : 0u;
                            const auto half = burst_particle_history.Apply(frame, {
                                regs.texturing.texture0.GetPhysicalAddress(),
                                burst_flame ? regs.texturing.texture1.GetPhysicalAddress() : 0u,
                                burst_flame ? regs.texturing.texture2.GetPhysicalAddress() : 0u,
                                epoch, static_cast<u32>(kind), blood_buffer}, *quads);
                            if (half && !fallback && !native_preview.load()) {
                                phase_particle_motion = MM3D::BurstParticleInterpolation::IsBlood(kind) ||
                                    kind == MM3D::BurstParticleInterpolation::Kind::GalleryScore;
                                particle_inputs = replay.Inputs();
                                for (const auto& q : *half)
                                    for (unsigned v = 0; v < 4; ++v)
                                        for (unsigned a = 0; a < attributes; ++a)
                                            for (unsigned c = 0; c < 4; ++c)
                                                particle_inputs[q.indices[v]][a][c] = Pica::f24::FromFloat32(q.vertices[v][a][c]);
                            }
                        }
                    }
                    if(regs.pipeline.triangle_topology==Pica::PipelineRegs::TriangleTopology::Strip &&
                       regs.pipeline.num_vertices<=384 && effect_replay.Inputs().size()<=257 &&
                       regs.vs.max_input_attribute_index==2 && regs.vs.GetRegisterForAttribute(0)==0 &&
                       regs.vs.GetRegisterForAttribute(1)==3 && regs.vs.GetRegisterForAttribute(2)==4 &&
                       pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
                       pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL &&
                       blend.blend_enable && blend.src_color_blend_factor==BF::SourceAlpha &&
                       blend.dst_color_blend_factor==BF::OneMinusSourceAlpha &&
                       blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add && blend.color_write_mask==15 &&
                       pipeline_info.state.depth_stencil.depth_test_enable &&
                       !pipeline_info.state.depth_stencil.depth_write_enable &&
                       !pipeline_info.state.depth_stencil.stencil_test_enable && regs.texturing.main_config.texture0_enable &&
                       !regs.texturing.main_config.texture1_enable && !regs.texturing.main_config.texture2_enable) {
                        MM3D::SnowInterpolation::Tev tev{};
                        const auto stages=regs.texturing.GetTevStages();
                        for(unsigned i=0;i<stages.size();++i)
                            tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,stages[i].ops_raw,
                                stages[i].const_color,stages[i].scales_raw};
                        if(MM3D::SnowInterpolation::Material(tev)) {
                            const auto& replay=effect_replay;
                            std::vector<MM3D::SnowInterpolation::Vertex> inputs(replay.Inputs().size());
                            for(unsigned i=0;i<inputs.size();++i)for(unsigned a=0;a<3;++a)for(unsigned c=0;c<4;++c)
                                inputs[i][a][c]=replay.Inputs()[i][a][c].ToFloat32();
                            if(const auto quads=MM3D::SnowInterpolation::Decode(inputs,replay.Order())) {
                                const auto half=snow_history.Apply(frame,{regs.texturing.texture0.GetPhysicalAddress(),epoch},*quads);
                                if(half && !fallback && !native_preview.load()) {
                                    particle_inputs=replay.Inputs();
                                    for(const auto& q:*half)for(unsigned v=0;v<4;++v) {
                                        for(unsigned c=0;c<3;++c)
                                            particle_inputs[q.indices[v]][0][c]=Pica::f24::FromFloat32(q.vertices[v][0][c]);
                                        particle_inputs[q.indices[v]][1][3]=Pica::f24::FromFloat32(q.vertices[v][1][3]);
                                    }
                                }
                            }
                        }
                    }
                    if (regs.pipeline.triangle_topology == Pica::PipelineRegs::TriangleTopology::Strip &&
                        regs.pipeline.num_vertices <= 768 &&
                        effect_replay.Inputs().size() <= 513 &&
                        regs.vs.max_input_attribute_index == 2 &&
                        regs.vs.GetRegisterForAttribute(0) == 0 &&
                        regs.vs.GetRegisterForAttribute(1) == 3 &&
                        regs.vs.GetRegisterForAttribute(2) == 4 &&
                        blend.blend_enable && blend.src_color_blend_factor == BF::SourceAlpha &&
                        blend.dst_color_blend_factor == BF::One &&
                        blend.color_blend_eq == Pica::FramebufferRegs::BlendEquation::Add &&
                        blend.color_write_mask == 15 && pipeline_info.state.depth_stencil.depth_test_enable &&
                        !pipeline_info.state.depth_stencil.stencil_test_enable) {
                        const auto& replay = effect_replay;
                        std::vector<MM3D::ForestParticleInterpolation::Vertex> inputs(replay.Inputs().size());
                        for (unsigned i = 0; i < inputs.size(); ++i)
                            for (unsigned a = 0; a < 3; ++a)
                                for (unsigned c = 0; c < 4; ++c)
                                    inputs[i][a][c] = replay.Inputs()[i][a][c].ToFloat32();
                        std::optional<std::vector<MM3D::ForestParticleInterpolation::Quad>> half;
                        std::vector<MM3D::ForestParticleInterpolation::Quad> old_flame_tiles;
                        auto quads = MM3D::ForestParticleInterpolation::Decode(inputs, replay.Order());
                        if (!quads) quads = MM3D::ForestParticleInterpolation::Decode(inputs, replay.Order(), true);
                        if (quads) {
                            const auto& textures=regs.texturing.main_config;
                            const auto kind = MM3D::ForestParticleInterpolation::Kind(quads->front().vertices[0]);
                            const bool balloon = kind == 5;
                            if (kind < 3 || (textures.texture0_enable && !textures.texture1_enable &&
                                !textures.texture2_enable && !pipeline_info.state.depth_stencil.depth_write_enable &&
                                (!balloon || (regs.texturing.texture0.width == 16 && regs.texturing.texture0.height == 16 &&
                                 pica.vs_setup.GetProgramCodeHash() == 0x89b1ab98da3d9241ULL &&
                                 pica.vs_setup.GetSwizzleDataHash() == 0x6f0b398b1fc186a9ULL))))
                                half = forest_particle_history.Apply(frame,
                                    regs.texturing.texture0.GetPhysicalAddress(), epoch, *quads);
                        } else if (pica.vs_setup.GetProgramCodeHash() == 0x89b1ab98da3d9241ULL &&
                                   pica.vs_setup.GetSwizzleDataHash() == 0x6f0b398b1fc186a9ULL) {
                            const MM3D::WaterParticleInterpolation::Key key{
                                regs.texturing.texture0.GetPhysicalAddress(),
                                regs.texturing.texture1.GetPhysicalAddress(),
                                regs.texturing.texture2.GetPhysicalAddress(), epoch};
                            const auto& textures = regs.texturing.main_config;
                            const auto sparks = textures.texture0_enable && !textures.texture1_enable &&
                                !textures.texture2_enable && !pipeline_info.state.depth_stencil.depth_write_enable
                                ? MM3D::SparkInterpolation::Decode(inputs, replay.Order()) : std::nullopt;
                            const auto ribbon = textures.texture0_enable && !textures.texture1_enable &&
                                !textures.texture2_enable && !pipeline_info.state.depth_stencil.depth_write_enable
                                ? MM3D::SwordTrailInterpolation::Decode(inputs, replay.Order()) : std::nullopt;
                            const auto& tev0 = regs.texturing.tev_stage0;
                            const auto& tev1 = regs.texturing.tev_stage1;
                            const bool shockwave_material = tev0.modifiers_raw == 0 &&
                                ((tev0.sources_raw == 0x0ee00e30 && tev0.ops_raw == 0x10001 && tev0.scales_raw == 0) ||
                                 (tev0.sources_raw == 0x0ee00ee3 && tev0.ops_raw == 0 && tev0.scales_raw == 2 &&
                                  tev1.sources_raw == 0x0eee0efe && tev1.modifiers_raw == 0 &&
                                  tev1.ops_raw == 1 && tev1.scales_raw == 0));
                            const auto shockwaves = shockwave_material && textures.texture0_enable && !textures.texture1_enable &&
                                !textures.texture2_enable && !pipeline_info.state.depth_stencil.depth_write_enable
                                ? MM3D::ShockwaveInterpolation::Decode(inputs, replay.Order()) : std::nullopt;
                            std::array<std::array<u32,5>,6> firework_tev{};
                            const auto stages=regs.texturing.GetTevStages();
                            for(unsigned i=0;i<stages.size();++i)
                                firework_tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,stages[i].ops_raw,
                                    stages[i].const_color,stages[i].scales_raw};
                            const bool bubble_material = tev0.sources_raw == 0x0ee00ee3 &&
                                tev0.modifiers_raw == 0 && tev0.ops_raw == 0 && tev0.scales_raw == 2 &&
                                tev1.sources_raw == 0x0eee0efe && tev1.modifiers_raw == 0 &&
                                tev1.ops_raw == 1 && tev1.scales_raw == 0;
                            const auto bubbles = bubble_material && textures.texture0_enable && !textures.texture1_enable &&
                                !textures.texture2_enable && !pipeline_info.state.depth_stencil.depth_write_enable
                                ? MM3D::BubbleInterpolation::Decode(inputs, replay.Order()) : std::nullopt;
                            const auto fireworks=MM3D::FireworkInterpolation::Material(firework_tev)&&
                                textures.texture0_enable&&!textures.texture1_enable&&!textures.texture2_enable&&
                                !pipeline_info.state.depth_stencil.depth_write_enable
                                ?MM3D::FireworkInterpolation::Decode(inputs,replay.Order()):std::nullopt;
                            const auto chest_particles=MM3D::ChestParticleInterpolation::Material(firework_tev)&&
                                textures.texture0_enable&&!textures.texture1_enable&&!textures.texture2_enable&&
                                !pipeline_info.state.depth_stencil.depth_write_enable
                                ?MM3D::ChestParticleInterpolation::Decode(inputs,replay.Order()):std::nullopt;
                            const auto fire_impact_kind=MM3D::FireImpactInterpolation::Material(firework_tev);
                            const bool gibdo_flame=fire_impact_kind==MM3D::FireImpactInterpolation::Kind::GibdoFlame;
                            const bool valid_atlas=!gibdo_flame ||
                                (regs.texturing.texture0.width==256 && regs.texturing.texture0.height==128);
                            const auto fire_impact=valid_atlas && textures.texture0_enable&&!textures.texture1_enable&&
                                !textures.texture2_enable&&!pipeline_info.state.depth_stencil.depth_write_enable
                                ?MM3D::FireImpactInterpolation::Decode(inputs,replay.Order(),fire_impact_kind):std::nullopt;
                            if(fire_impact) {
                                half=fire_impact_history.Apply(frame,regs.texturing.texture0.GetPhysicalAddress(),
                                    epoch,fire_impact_kind,*fire_impact,&old_flame_tiles);
                                phase_particle_motion=gibdo_flame;
                                phase_flame_tiles=!old_flame_tiles.empty();
                            } else if(fireworks) {
                                half=firework_history.Apply(frame,
                                    {regs.texturing.texture0.GetPhysicalAddress(),epoch},*fireworks);
                            } else if (chest_particles) {
                                half=chest_particle_history.Apply(frame,
                                    {regs.texturing.texture0.GetPhysicalAddress(),epoch},*chest_particles);
                            } else if (sparks) {
                                half = spark_history.Apply(frame,
                                    {regs.texturing.texture0.GetPhysicalAddress(), epoch}, *sparks);
                            } else if (bubbles) {
                                half = bubble_history.Apply(frame,
                                    {regs.texturing.texture0.GetPhysicalAddress(), epoch}, *bubbles,
                                    MM3D::BubbleInterpolation::Material(firework_tev) &&
                                    MM3D::BubbleInterpolation::SwimmingBatch(*bubbles));
                            } else if (shockwaves) {
                                phase_particle_motion=true;
                                half = shockwave_history.Apply(frame,
                                    {regs.texturing.texture0.GetPhysicalAddress(), epoch}, *shockwaves);
                            } else if (ribbon) {
                                auto model_view = Identity();
                                for (unsigned r = 0; r < 3; ++r) for (unsigned c = 0; c < 4; ++c)
                                    model_view[r][c] = pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
                                const auto trail = sword_trail_history.Apply(frame,
                                    {regs.texturing.texture0.GetPhysicalAddress(), epoch}, *ribbon,
                                    MM3D::LinkPoseMath::Multiply(camera, model_view));
                                if (trail && !fallback && !native_preview.load() && !link_overrides[0]) {
                                    particle_inputs = replay.Inputs();
                                    for (unsigned i = 0; i < trail->indices.size(); ++i) {
                                        const auto index = trail->indices[i];
                                        for (unsigned c = 0; c < 3; ++c)
                                            particle_inputs[index][0][c] = Pica::f24::FromFloat32(trail->vertices[i][0][c]);
                                        particle_inputs[index][1][3] = Pica::f24::FromFloat32(trail->vertices[i][1][3]);
                                    }
                                }
                            } else if (const auto drops = MM3D::WaterParticleInterpolation::DecodeDrops(inputs, replay.Order())) {
                                half = water_particle_history.ApplyDrops(frame, key, *drops);
                            } else if (const auto rings = MM3D::WaterParticleInterpolation::DecodeRipples(inputs, replay.Order())) {
                                const auto mesh = water_particle_history.ApplyRipples(frame, key, *rings);
                                if (mesh && !fallback && !native_preview.load()) {
                                    particle_inputs = replay.Inputs();
                                    for (unsigned v = 0; v < rings->indices.size(); ++v) {
                                        const auto index = rings->indices[v];
                                        for (unsigned c = 0; c < 3; ++c)
                                            particle_inputs[index][0][c] = Pica::f24::FromFloat32(mesh->points[v][c]);
                                        particle_inputs[index][1][3] = Pica::f24::FromFloat32(mesh->colors[v][3]);
                                    }
                                }
                            }
                        }
                        const auto splash_tev=regs.texturing.GetTevStages();
                        if(regs.texturing.main_config.texture0_enable && !regs.texturing.main_config.texture1_enable &&
                           !regs.texturing.main_config.texture2_enable && !pipeline_info.state.depth_stencil.depth_write_enable &&
                           splash_tev[0].sources_raw==249564899 && splash_tev[0].modifiers_raw==2 &&
                           splash_tev[0].ops_raw==0 && splash_tev[0].scales_raw==2 &&
                           splash_tev[1].sources_raw==250482430 && splash_tev[1].ops_raw==1 &&
                           splash_tev[2].sources_raw==249564976 && splash_tev[2].modifiers_raw==32 && splash_tev[2].ops_raw==8) {
                            if(const auto splash=MM3D::SplashInterpolation::Decode(inputs,replay.Order())) {
                                const auto mid=splash_cpu_history.Apply(frame,regs.texturing.texture0.GetPhysicalAddress(),epoch,splash->sprite);
                                if(mid && !fallback && !native_preview.load()) {
                                    particle_inputs=replay.Inputs();
                                    for(unsigned i=0;i<4;++i) {
                                        const auto at=splash->indices[i];
                                        for(unsigned c=0;c<3;++c)particle_inputs[at][0][c]=Pica::f24::FromFloat32(mid->sprite.points[i][c]);
                                        particle_inputs[at][1][3]=Pica::f24::FromFloat32(mid->sprite.colors[i][3]);
                                    }
                                    if(mid->blend) {
                                        particle_previous_inputs=particle_inputs;
                                        for(unsigned i=0;i<4;++i)for(unsigned c=0;c<2;++c)
                                            particle_previous_inputs[splash->indices[i]][2][c]=Pica::f24::FromFloat32(mid->old_uv[i][c]);
                                    }
                                }
                            }
                        }
                        if (half && !fallback && !native_preview.load()) {
                            const auto write=[&](auto& dest,const auto& quads) {
                                dest=replay.Inputs();
                                for(const auto& q:quads)for(unsigned v=0;v<4;++v)
                                    for(unsigned a=0;a<3;++a)for(unsigned c=0;c<4;++c)
                                        dest[q.indices[v]][a][c]=Pica::f24::FromFloat32(q.vertices[v][a][c]);
                            };
                            write(particle_inputs,*half);
                            if(phase_flame_tiles)write(particle_previous_inputs,old_flame_tiles);
                        }
                    }
                    if(regs.pipeline.triangle_topology==Pica::PipelineRegs::TriangleTopology::Strip &&
                       regs.pipeline.num_vertices<=768 && effect_replay.Inputs().size()<=513 &&
                       regs.vs.max_input_attribute_index==3 && regs.vs.GetRegisterForAttribute(0)==0 &&
                       regs.vs.GetRegisterForAttribute(1)==1 && regs.vs.GetRegisterForAttribute(2)==3 &&
                       regs.vs.GetRegisterForAttribute(3)==4 && blend.blend_enable &&
                       blend.src_color_blend_factor==BF::SourceAlpha && blend.dst_color_blend_factor==BF::OneMinusSourceAlpha &&
                       blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add && blend.color_write_mask==15 &&
                       pipeline_info.state.depth_stencil.depth_test_enable && !pipeline_info.state.depth_stencil.depth_write_enable &&
                       !pipeline_info.state.depth_stencil.stencil_test_enable && regs.texturing.main_config.texture0_enable &&
                       !regs.texturing.main_config.texture1_enable && !regs.texturing.main_config.texture2_enable) {
                        const auto& replay=effect_replay;
                        std::vector<MM3D::LeafParticleInterpolation::Vertex> inputs(replay.Inputs().size());
                        for(unsigned i=0;i<inputs.size();++i)for(unsigned a=0;a<4;++a)for(unsigned c=0;c<4;++c)
                            inputs[i][a][c]=replay.Inputs()[i][a][c].ToFloat32();
                        if(const auto leaves=MM3D::LeafParticleInterpolation::Decode(inputs,replay.Order())) {
                            const auto half=leaf_particle_history.Apply(frame,
                                {regs.texturing.texture0.GetPhysicalAddress(),epoch},*leaves);
                            if(half && !fallback && !native_preview.load()) {
                                particle_inputs=replay.Inputs();
                                for(const auto& q:*half)for(unsigned k=0;k<4;++k)
                                    for(unsigned a=0;a<2;++a)for(unsigned c=0;c<3;++c)
                                        particle_inputs[q.indices[k]][a][c]=Pica::f24::FromFloat32(q.vertices[k][a][c]);
                            }
                        }
                    }
                    if(regs.pipeline.triangle_topology==Pica::PipelineRegs::TriangleTopology::Shader &&
                       regs.pipeline.num_vertices==12 && effect_replay.Inputs().size()==6 &&
                       regs.vs.max_input_attribute_index==2 && regs.vs.GetRegisterForAttribute(0)==0 &&
                       regs.vs.GetRegisterForAttribute(1)==1 && regs.vs.GetRegisterForAttribute(2)==4 &&
                       blend.blend_enable && blend.src_color_blend_factor==BF::SourceAlpha &&
                       blend.dst_color_blend_factor==BF::OneMinusSourceAlpha &&
                       blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add && blend.color_write_mask==15 &&
                       pipeline_info.state.depth_stencil.depth_test_enable && !pipeline_info.state.depth_stencil.depth_write_enable &&
                       !pipeline_info.state.depth_stencil.stencil_test_enable && regs.texturing.main_config.texture0_enable &&
                       regs.texturing.main_config.texture1_enable && !regs.texturing.main_config.texture2_enable) {
                        const auto& replay=effect_replay;
                        std::array<MM3D::MothInterpolation::Vertex,6> inputs{};
                        for(unsigned i=0;i<6;++i)for(unsigned a=0;a<3;++a)for(unsigned c=0;c<4;++c)
                            inputs[i][a][c]=replay.Inputs()[i][a][c].ToFloat32();
                        if(MM3D::MothInterpolation::Recognized(inputs,replay.Order())) {
                            auto model=Identity();
                            for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
                                model[r][c]=pica.vs_setup.uniforms.f[20+r][c].ToFloat32();
                            const auto half=moth_history.Apply(frame,{
                                regs.texturing.texture0.GetPhysicalAddress(),
                                regs.texturing.texture1.GetPhysicalAddress(),epoch},Multiply(camera,model));
                            // Projection supplies the midpoint camera. Keep the
                            // model in the current view to avoid applying it twice.
                            if(half && !fallback && !native_preview.load())
                                moth_override=Multiply(InverseRigid(camera),*half);
                        }
                    }
                    auto uniforms = pica.vs_setup.uniforms;
                    if (regs.pipeline.num_vertices == 6 &&
                        pica.vs_setup.GetProgramCodeHash() == 0x89b1ab98da3d9241ULL &&
                        pica.vs_setup.GetSwizzleDataHash() == 0x6f0b398b1fc186a9ULL &&
                        regs.pipeline.triangle_topology == Pica::PipelineRegs::TriangleTopology::Shader &&
                        regs.vs.max_input_attribute_index == 2 &&
                        regs.vs.GetRegisterForAttribute(0) == 0 &&
                        regs.vs.GetRegisterForAttribute(1) == 4 &&
                        regs.vs.GetRegisterForAttribute(2) == 1 &&
                        blend.blend_enable && blend.src_color_blend_factor == BF::SourceAlpha &&
                        blend.dst_color_blend_factor == BF::One &&
                        blend.color_blend_eq == Pica::FramebufferRegs::BlendEquation::Add &&
                        blend.color_write_mask == 15 && pipeline_info.state.depth_stencil.depth_test_enable &&
                        !pipeline_info.state.depth_stencil.stencil_test_enable) {
                        const auto& replay = effect_replay;
                        if (replay.Inputs().size() == 4) {
                            std::array<MM3D::TorchInterpolation::Vertex, 4> inputs{};
                            for (unsigned i = 0; i < 4; ++i)
                                for (unsigned a = 0; a < 3; ++a)
                                    for (unsigned c = 0; c < 4; ++c)
                                        inputs[i][a][c] = replay.Inputs()[i][a][c].ToFloat32();
                            MM3D::TorchInterpolation::Values uv{};
                            for (unsigned r = 0; r < uv.size(); ++r)
                                for (unsigned c = 0; c < 4; ++c)
                                    uv[r][c] = uniforms.f[MM3D::TorchInterpolation::Rows[r]][c].ToFloat32();
                            if (MM3D::TorchInterpolation::Recognized(inputs, replay.Order(), uv)) {
                                // Palette zero is in view space; camera is the
                                // inverse view. Recover the stationary torch origin.
                                MM3D::TorchInterpolation::Point origin{};
                                for (unsigned r = 0; r < 3; ++r) {
                                    double position = camera[r][3];
                                    for (unsigned c = 0; c < 3; ++c)
                                        position += camera[r][c] * uniforms.f[20 + c][3].ToFloat32();
                                    origin[r] = static_cast<float>(position);
                                }
                                const auto half = torch_history.Apply(frame, {
                                    regs.texturing.texture0.GetPhysicalAddress(),
                                    regs.texturing.texture1.GetPhysicalAddress(),
                                    regs.texturing.texture2.GetPhysicalAddress(), epoch}, origin, uv[3][3],
                                    MM3D::TorchInterpolation::FlickerColor(regs.texturing.GetTevStages()));
                                if (half && !fallback && !native_preview.load()) {
                                    uniforms.f[15][3] = Pica::f24::FromFloat32(half->uv[0]);
                                    uniforms.f[18][3] = Pica::f24::FromFloat32(half->uv[1]);
                                    torch_color_override = half->color;
                                }
                            }
                        }
                    }
                    for (unsigned row = 0; row < 4; ++row)
                        for (unsigned col = 0; col < 4; ++col)
                            uniforms.f[row][col] = Pica::f24::FromFloat32(float((*midpoint_projection)[row][col]));
                    for (unsigned bone = 0; bone < link_overrides.size(); ++bone) {
                        if (!link_overrides[bone]) continue;
                        for (unsigned i = 0; i < 12; ++i)
                            uniforms.f[20 + bone * 3 + i / 4][i % 4] = Pica::f24::FromFloat32(
                                float((*link_overrides[bone])[i / 4][i % 4]));
                    }
                    if(moth_override)
                        for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
                            uniforms.f[20+r][c]=Pica::f24::FromFloat32(float((*moth_override)[r][c]));
                    if (mirror_projection_override)
                        for (unsigned r = 0; r < 3; ++r) for (unsigned c = 0; c < 4; ++c)
                            uniforms.f[14 + r][c] = Pica::f24::FromFloat32(
                                float(mirror_projection_override->projection[r][c]));
                    if (song_overrides)
                        for (unsigned row = 0; row < MM3D::SongEffectInterpolation::Rows.size(); ++row)
                            uniforms.f[MM3D::SongEffectInterpolation::Rows[row]][3] =
                                Pica::f24::FromFloat32((*song_overrides)[row][3]);
                    if(fire_effect_overrides)
                        for(unsigned row=0;row<MM3D::FireEffectInterpolation::Rows.size();++row)
                            for(unsigned c=0;c<4;++c)
                                uniforms.f[MM3D::FireEffectInterpolation::Rows[row]][c]=
                                    Pica::f24::FromFloat32((*fire_effect_overrides)[row][c]);
                    if(accelerate) {
                        gpu_midpoint_uniforms.emplace();
                        for(unsigned r=0;r<96;++r)for(unsigned c=0;c<4;++c)
                            (*gpu_midpoint_uniforms)[r][c]=uniforms.f[r][c].ToFloat32();
                        const auto upload_particles=[&](const auto& inputs,bool phase_motion,bool old_tile) {
                            auto draw=upload_gpu_inputs(inputs);
                            if(!draw.count || !phase_motion || (samples==1 && phase_for(0)==.5f))return draw;
                            const auto& native=effect_replay.Inputs();
                            auto phased=inputs;
                            for(unsigned slot=0;slot<samples;++slot) {
                                const float phase=phase_for(slot);
                                auto sample=draw;
                                if(phase!=.5f) {
                                    for(unsigned i=0;i<phased.size();++i)
                                        for(unsigned a=0;a<2;++a)for(unsigned c=0;c<4;++c) {
                                            const float endpoint=old_tile && a==1 && c==3?0:native[i][a][c].ToFloat32();
                                            phased[i][a][c]=Pica::f24::FromFloat32(MM3D::InterpolationRate::Sample(
                                                endpoint,inputs[i][a][c].ToFloat32(),phase));
                                        }
                                    sample=upload_gpu_inputs(phased);
                                }
                                if(!sample.count)return CpuDraw{};
                                draw.sample_offsets[slot]=sample.offset;
                            }
                            draw.phased=true;
                            return draw;
                        };
                        if(!particle_inputs.empty())gpu_particle_draw=upload_particles(particle_inputs,phase_particle_motion,false);
                        if(gpu_particle_draw.count && !particle_previous_inputs.empty())
                            gpu_previous_particle_draw=upload_particles(particle_previous_inputs,phase_flame_tiles,phase_flame_tiles);
                    } else {
                    auto& vertices = midpoint_cpu_vertices;
                    vertices.clear();
                    vertices.reserve(vertex_batch.size());
                    pica.ReplayCpuVertices(uniforms, [&](const auto& a, const auto& b, const auto& c) {
                        AppendTriangle(vertices, a, b, c);
                    }, particle_inputs);
                    if (zora_head)
                        link_history.zora_head.Apply(frame, *zora_head, vertex_batch, vertices,
                                                     skeleton_trace ? &*skeleton_trace : nullptr);
                    if(map_trace && vertices.size()==vertex_batch.size() && !vertices.empty()) {
                        map_trace->flags|=8;
                        for(unsigned i=0;i<vertices.size();++i)for(unsigned c=0;c<4;++c)
                            map_trace->position_delta=std::max(map_trace->position_delta,
                                std::abs(vertices[i].position[c]-vertex_batch[i].position[c]));
                    }
                    if(old_slot && vertices.size()==vertex_batch.size()) {
                        midpoint_cpu_draw.count=u32(vertices.size());
                        midpoint_cpu_draw.phased=true;
                        for(unsigned slot=0;slot<samples;++slot) {
                            const float phase=phase_for(slot);
                            auto phased=uniforms;
                            for(unsigned row=0;row<96;++row)for(unsigned c=0;c<4;++c) {
                                float value=MM3D::InterpolationRate::Sample(pica.vs_setup.uniforms.f[row][c].ToFloat32(),
                                    uniforms.f[row][c].ToFloat32(),phase);
                                if(phase<slot_phase && c==3 && row>=20 && row<23)value+=(*old_slot)[row-20];
                                phased.f[row][c]=Pica::f24::FromFloat32(value);
                            }
                            vertices.clear();
                            if(!pica.ReplayCpuVertices(phased,[&](const auto& a,const auto& b,const auto& c){
                                    AppendTriangle(vertices,a,b,c);
                                }) || vertices.size()!=vertex_batch.size()) {
                                midpoint_cpu_draw=native_cpu_draw;break;
                            }
                            midpoint_cpu_draw.sample_offsets[slot]=upload_cpu_draw(vertices,false).offset;
                        }
                    } else midpoint_cpu_draw = upload_cpu_draw(vertices);
                    if(skeleton_trace && vertices.size()==vertex_batch.size() && !vertices.empty())
                        skeleton_trace->flags|=128;
                    if(!particle_previous_inputs.empty()) {
                        vertices.clear();
                        if(pica.ReplayCpuVertices(uniforms,[&](const auto& a,const auto& b,const auto& c){
                            AppendTriangle(vertices,a,b,c);
                        },particle_previous_inputs))particle_previous_cpu_draw=upload_cpu_draw(vertices,true,phase_flame_tiles);
                    }
                    use_midpoint_cpu_draw = true;
                    }
                }
                const bool reset_depth=midpoint_world_frame!=frame;
                for(sample_slot=0;sample_slot<samples;++sample_slot) {
                replay_phase=phase_for(sample_slot);
                shop_previous_offset=replay_phase<slot_phase?old_slot:std::nullopt;
                auto* target=sample_layer(layer.get(),sample_slot,false);
                fs_data_dirty=true;
                UploadUniforms(accelerate);
                const bool reverse=compare==CF::GreaterThan || compare==CF::GreaterThanOrEqual;
                {
                RenderManager::ReplayScope batching{renderpass_cache,
                    target->CanBatch(std::max<unsigned>(draw_rect.right, viewport.width),
                                    std::max<unsigned>(draw_rect.top, viewport.height)),
                    target->Attachments()};
                if(target->Begin(std::max<unsigned>(draw_rect.right,viewport.width),
                                std::max<unsigned>(draw_rect.top,viewport.height),reverse?0.f:1.f,
                                reset_depth)) {
                    midpoint_world_frame=frame;
                    // Sky is perspective geometry too, but an early screen
                    // darkener belongs behind opaque actors/scenery drawn next.
                    const auto& native_blend=pipeline_info.state.blending;
                    using BF=Pica::FramebufferRegs::BlendFactor;
                    Matrix world_model=Identity();
                    for(unsigned row=0;row<3;++row)for(unsigned col=0;col<4;++col)
                        world_model[row][col]=pica.vs_setup.uniforms.f[20+row][col].ToFloat32();
                    const auto& world_textures=regs.texturing.main_config;
                    const unsigned world_texture_mask=unsigned(world_textures.texture0_enable)|
                        (unsigned(world_textures.texture1_enable)<<1)|(unsigned(world_textures.texture2_enable)<<2);
                    if(!OpaqueSkyDome(regs.pipeline.num_vertices,projection,world_model,world_texture_mask) &&
                       pipeline_info.state.depth_stencil.depth_test_enable &&
                       native_blend.color_write_mask==15 &&
                       (!native_blend.blend_enable ||
                        (native_blend.src_color_blend_factor==BF::One &&
                         native_blend.dst_color_blend_factor==BF::Zero &&
                         native_blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add)))
                        midpoint_opaque_world_frame=frame;
                    pipeline_info.state.attachments.color=VideoCore::PixelFormat::RGBA8;
                    pipeline_info.state.attachments.depth=VideoCore::PixelFormat::D24S8;
                    pipeline_info.dynamic_info.viewport={viewport.x,viewport.y,viewport.x+viewport.width,viewport.y+viewport.height};
                    pipeline_info.dynamic_info.scissor=draw_rect;
                    pipeline_cache.BindPipeline(pipeline_info,true);
                    const auto native_bindings=binding_offsets;
                    use_gpu_particle_draw=accelerate && gpu_particle_draw.count;
                    if(accelerate && !use_gpu_particle_draw && ripple_offsets && !fallback && !native_preview.load()) {
                        binding_offsets[0]=(*ripple_offsets)[0];binding_offsets[1]=(*ripple_offsets)[1];
                    }
                    if(accelerate && !use_gpu_particle_draw && splash_offsets && !fallback && !native_preview.load()) {
                        binding_offsets[0]=(*splash_offsets)[0];binding_offsets[1]=(*splash_offsets)[1];
                        if(splash_blend) {
                            binding_offsets[2]=(*splash_offsets)[2];draw_batch();
                            binding_offsets[2]=native_bindings[2];
                        }
                    }
                    const bool midpoint_submitted=draw_batch();
                    if(skeleton_trace && midpoint_submitted)skeleton_trace->flags|=16;
                    if(use_gpu_particle_draw && gpu_previous_particle_draw.count) {
                        const auto current=gpu_particle_draw;gpu_particle_draw=gpu_previous_particle_draw;
                        draw_batch();gpu_particle_draw=current;
                    }
                    use_gpu_particle_draw=false;
                    if(cpu_interpolation && particle_previous_cpu_draw.count) {
                        const auto current=midpoint_cpu_draw;midpoint_cpu_draw=particle_previous_cpu_draw;
                        draw_batch();midpoint_cpu_draw=current;
                    }
                    binding_offsets=native_bindings;
                    target->x=viewport.x;target->y=viewport.y;
                    target->viewport_width=viewport.width;target->viewport_height=viewport.height;
                    target->End(false);++midpoint_copies;midpoint_last_draw_ms=now;
                    if(map_trace)map_trace->flags|=16;
                    const auto& scene_fb=regs.framebuffer.framebuffer;
                    midpoint_scene_copies.Begin(frame,scene_fb.GetColorBufferPhysicalAddress(),
                        scene_fb.GetWidth(),scene_fb.GetHeight(),
                        scene_fb.color_format==Pica::FramebufferRegs::ColorFormat::RGBA8);
                    if(fallback)++midpoint_fallback;
                    else midpoint_frame_interpolated=true;
                    const auto bones=std::count_if(link_overrides.begin(),link_overrides.end(),
                        [](const auto& value){return value.has_value();});
                    if(bones) {
                        ++MM3D::LinkPoseCapture::replaced_draws;
                        MM3D::LinkPoseCapture::replaced_bones.fetch_add(unsigned(bones));
                    }
                }
                }
                pipeline_info=saved;
                }
                shop_previous_offset.reset();
                sample_slot=0;replay_phase=.5f;
                pipeline_info=saved;midpoint_projection.reset();link_overrides={};song_overrides.reset();fire_effect_overrides.reset();
                if(water_model_alpha_override){water_model_alpha_override.reset();fs_data_dirty=true;}
                if(torch_color_override){torch_color_override.reset();fs_data_dirty=true;}
                if(moving_effect_colors){moving_effect_colors.reset();fs_data_dirty=true;}
                if(mirror_projection_override){mirror_projection_override.reset();fs_data_dirty=true;}
                use_midpoint_cpu_draw = false;
                gpu_midpoint_uniforms.reset();
                pica.vs_setup.uniforms_dirty=true;UploadUniforms(accelerate);
            }
        } else ++midpoint_rejected;
    }
    if(map_trace)MM3D::EffectCapture::ObserveMapReplay(*map_trace);
    if(skeleton_trace)MM3D::LinkPoseCapture::ObserveReplay(*skeleton_trace);
#endif

    // Replay verified UI draws using the same shader/uniforms/geometry. Guest target is untouched.
#ifdef ENABLE_MM3D_PRESENTATION
    for(const auto& match:mm3d_draw_profiles) {
        if(!match.atlas_selection || match.presentation) continue;
        MM3D::Atlas::Build(match,atlas_uniforms);
        atlas_uniforms.info[3]=hud_flags;atlas_uniforms.hud=guest_regions.hud;
        if (hud_flags&16) {
            atlas_uniforms.secondary_particles=guest_regions.secondary_particles;
            atlas_uniforms.particle_columns=guest_regions.particle_columns;
            atlas_uniforms.particle_rows=guest_regions.particle_rows;
        }
        fs_data_dirty=true; UploadUniforms(accelerate);
        pipeline_cache.UseFragmentShader(regs,user_config,true);
        // Uniform uploads can submit command buffers and end the current pass.
        renderpass_cache.BeginRendering(framebuffer,draw_rect);
        pipeline_info.dynamic_info.viewport={viewport.x,viewport.y,viewport.x+viewport.width,viewport.y+viewport.height};
        pipeline_info.dynamic_info.scissor=draw_rect;
        transform_viewport(match);
        pipeline_cache.BindPipeline(pipeline_info,true);
        draw_batch();
    }
    for (const auto& panel : MM3D::Profiles::Panels()) {
        const bool source_matches = viewport.x==0 && viewport.y==0 && viewport.width>0 && viewport.height>0 &&
            (panel.source_top ? s64(viewport.width)*5==s64(viewport.height)*3 :
                                s64(viewport.width)*4==s64(viewport.height)*3);
        if (!source_matches) continue;
        const bool excluded = std::any_of(panel.exclusions.begin(),panel.exclusions.end(),[&](const auto& rule) {
            return std::find(panel_draw_identities.begin(),panel_draw_identities.end(),rule)!=panel_draw_identities.end();
        });
        if (!excluded) mm3d_draw_profiles.push_back(panel);
    }
    // Manual panel experiment: replay lower-screen UI into one transparent layer.
    // Full viewport only; other render targets and partial viewports are not inferred.
    if (MM3D::Notebook::detail_preview.load() && MM3D::Notebook::transparent_copy.load() &&
        viewport.x == 0 && viewport.y == 0 && viewport.width > 0 && viewport.height > 0 &&
        s64(viewport.width)*4 == s64(viewport.height)*3) {
        if (panel_excluded) ++MM3D::Notebook::excluded_draws;
        else {
            MM3D::Profiles::Profile panel;
            panel.id = "@notebook_panel";
            panel.presentation = true;
            mm3d_draw_profiles.push_back(panel);
        }
    }
    // Keep the map's lower-screen geometry and radar sprites in a transparent
    // layer. LayoutShader controls are excluded; presentation also requires the
    // exact radar texture to have appeared in this same frame.
    const auto map_viewport=regs.rasterizer.GetViewportRect();
    if(MM3D::Minimap::LegacyCopy && MM3D::Minimap::enabled.load() && !shadow_rendering &&
       map_viewport.GetWidth()==240 && map_viewport.GetHeight()==320 &&
       (MM3D::Minimap::marker_draw || pica.vs_setup.GetProgramCodeHash()!=0xed1d199d94013c51ULL)) {
        MM3D::Profiles::Profile map;
        map.id="@minimap"; map.presentation=true;
        mm3d_draw_profiles.push_back(map);
    }
    // Reuse the verified native screen cover, with native timing/color, in a
    // separate transparent layer. Never apply a camera transform to this quad.
    if(MM3D::CameraMidpoint::ReplayEnabled() && replay_geometry && succeeded &&
       !shadow_rendering && using_color_fb && !write_depth_fb && !use_pause &&
       !pipeline_info.state.depth_stencil.stencil_test_enable && !guest_regions.info[0]) {
        const auto& textures=regs.texturing.main_config;
        const auto& merger=regs.framebuffer.output_merger;
        MM3D::CameraMidpoint::Matrix projection{};
        for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)
            projection[i][j]=pica.vs_setup.uniforms.f[i][j].ToFloat32();
        const MM3D::WidescreenProbe::Draw candidate{
            pica.vs_setup.GetProgramCodeHash(),pica.vs_setup.GetSwizzleDataHash(),
            u32(regs.pipeline.num_vertices),unsigned(wide_viewport.GetWidth()),
            unsigned(wide_viewport.GetHeight()),
            unsigned(textures.texture0_enable)|(unsigned(textures.texture1_enable)<<1)|
                (unsigned(textures.texture2_enable)<<2),
            unsigned(merger.alpha_blending.factor_source_rgb.Value())|
                (unsigned(merger.alpha_blending.factor_dest_rgb.Value())<<4)|
                (unsigned(merger.alpha_blending.blend_equation_rgb.Value())<<8)|
                (unsigned(merger.alphablend_enable)<<16),u32(merger.depth_color_mask)};
        if(MM3D::CameraMidpoint::TransitionFade(candidate,projection)) {
            const auto frame=MM3D::guest_frames.load();
            if(midpoint_fade_frame!=frame) {
                if(const auto it=prompt_layers.find("@camera_midpoint_fade");it!=prompt_layers.end())
                    it->second->NextFrame();
                midpoint_fade_frame=frame;
            }
            MM3D::Profiles::Profile fade;
            fade.id="@camera_midpoint_fade";fade.presentation=true;fade.source_top=true;
            mm3d_draw_profiles.push_back(fade);
            // A fade-only frame can still cover the last captured scene.
            midpoint_last_draw_ms=std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
        }
    }
    // Capture the reason, not just the aggregate fallback, during an explicit
    // timing trace. Limit each rejection category to one record per second.
    // Reasons: draw failed, stencil, unknown shader, layer limit, allocation, replay state.
    const auto reject_midpoint_hud = [&](unsigned reason) {
        midpoint_hud_failed=true;
        if(!MM3D::InputLatency::Active() &&
           !(MM3D::ScreenShrink::native_normalized.load() &&
             MM3D::ScreenShrink::presentation_scale.load()<1.f))return;
        const auto now=MM3D::InputLatency::Now();
        if(now-midpoint_rejection_logged[reason]<1000000)return;
        midpoint_rejection_logged[reason]=now;
        const auto& blend=pipeline_info.state.blending;
        LOG_INFO(Render_Vulkan,
            "Interpolation HUD rejection: reason={} shader={:016x} swizzle={:016x} "
            "vertices={} viewport={}x{} origin={},{} accelerated={} succeeded={} "
            "stencil={} blend={} src={} dst={} equation={} mask={} "
            "texture0={:08x} framebuffer={:08x} shrink={} normalized={} "
            "textures={} frame={} source_frame={} sources={:08x},{:08x},{:08x},{:08x} "
            "padded={:08x} texture_size={}x{} texture_format={} uv={},{},{},{}",
            reason,pica.vs_setup.GetProgramCodeHash(),pica.vs_setup.GetSwizzleDataHash(),
            u32(regs.pipeline.num_vertices),viewport.width,viewport.height,viewport.x,viewport.y,
            accelerate,succeeded,unsigned(pipeline_info.state.depth_stencil.stencil_test_enable),
            unsigned(blend.blend_enable),unsigned(blend.src_color_blend_factor.Value()),
            unsigned(blend.dst_color_blend_factor.Value()),unsigned(blend.color_blend_eq.Value()),
            unsigned(blend.color_write_mask),regs.texturing.texture0.GetPhysicalAddress(),
            regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),
            MM3D::ScreenShrink::presentation_scale.load(),MM3D::ScreenShrink::native_normalized.load(),
            unsigned(regs.texturing.main_config.texture0_enable)|
                (unsigned(regs.texturing.main_config.texture1_enable)<<1)|
                (unsigned(regs.texturing.main_config.texture2_enable)<<2),
            MM3D::guest_frames.load(),midpoint_scene_copies.frame,
            midpoint_scene_copies.addresses[0],midpoint_scene_copies.addresses[1],
            midpoint_scene_copies.addresses[2],midpoint_scene_copies.addresses[3],
            midpoint_scene_copies.padded_destination,u32(regs.texturing.texture0.width),
            u32(regs.texturing.texture0.height),unsigned(regs.texturing.texture0_format.Value()),
            native_uv_bounds?(*native_uv_bounds)[0]:-1.f,native_uv_bounds?(*native_uv_bounds)[1]:-1.f,
            native_uv_bounds?(*native_uv_bounds)[2]:-1.f,native_uv_bounds?(*native_uv_bounds)[3]:-1.f);
    };
    const auto midpoint_bloom_composite = [&] {
        using BF = Pica::FramebufferRegs::BlendFactor;
        const auto& blend = pipeline_info.state.blending;
        const auto& units = regs.texturing.main_config;
        const auto& row = pica.vs_setup.uniforms.f[3];
        return blend.blend_enable && blend.src_color_blend_factor == BF::One &&
            blend.dst_color_blend_factor == BF::One &&
            blend.color_blend_eq == Pica::FramebufferRegs::BlendEquation::Add &&
            MM3D::BloomSampling::MidpointComposite(pica.vs_setup.GetProgramCodeHash(),
                pica.vs_setup.GetSwizzleDataHash(), regs.pipeline.num_vertices,
                unsigned(units.texture0_enable) | (unsigned(units.texture1_enable) << 1) |
                    (unsigned(units.texture2_enable) << 2),
                row.x.ToFloat32()==0 && row.y.ToFloat32()==0 &&
                row.z.ToFloat32()==0 && row.w.ToFloat32()==1);
    };
    if(MM3D::CameraMidpoint::PresentPairs() &&
       !shadow_rendering &&
       using_color_fb && (!use_pause || MM3D::PhotoCapture::HasPhotoBinding(pause_draw) || inventory_owner) &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight())) {
        const auto frame=MM3D::guest_frames.load();
        if(midpoint_hud_frame!=frame) {
            midpoint_hud_frame=frame;midpoint_hud_failed=false;
            midpoint_flashback = {};
            if(const auto it=prompt_layers.find("@camera_midpoint_hud");it!=prompt_layers.end())
                it->second->NextFrame();
        }
        const auto shader=pica.vs_setup.GetProgramCodeHash();
        const auto swizzle=pica.vs_setup.GetSwizzleDataHash();
        const bool world=shader==0x89b1ab98da3d9241ULL && swizzle==0x6f0b398b1fc186a9ULL;
        const bool ortho=world && pica.vs_setup.uniforms.f[3].x.ToFloat32()==0 &&
            pica.vs_setup.uniforms.f[3].y.ToFloat32()==0 &&
            pica.vs_setup.uniforms.f[3].z.ToFloat32()==0 &&
            pica.vs_setup.uniforms.f[3].w.ToFloat32()==1;
        const bool layout=shader==0x9b343fea686d98e0ULL && swizzle==0xac22b79e29209c01ULL;
        if(cpu_interpolation && world && !ortho && !midpoint_title_logo && !replay_world)
            reject_midpoint_hud(0); // Never silently omit unsupported CPU world geometry.
        const bool fade=std::any_of(mm3d_draw_profiles.begin(),mm3d_draw_profiles.end(),
            [](const auto& p){return p.id=="@camera_midpoint_fade";});
        const auto& blend=pipeline_info.state.blending;
        const auto& textures=regs.texturing.main_config;
        using BF=Pica::FramebufferRegs::BlendFactor;
        using BE=Pica::FramebufferRegs::BlendEquation;
        const unsigned texture_mask=unsigned(textures.texture0_enable)|
            (unsigned(textures.texture1_enable)<<1)|(unsigned(textures.texture2_enable)<<2);
        const bool opaque=blend.blend_enable && blend.src_color_blend_factor==BF::One &&
            blend.dst_color_blend_factor==BF::Zero && blend.color_blend_eq==BE::Add &&
            blend.color_write_mask==15;
        const auto& color_fb = regs.framebuffer.framebuffer;
        const bool flashback_copy = [&] {
            if (!succeeded || !ortho || regs.pipeline.num_vertices != 4 || texture_mask != 1 ||
                pipeline_info.state.depth_stencil.depth_test_enable ||
                pipeline_info.state.depth_stencil.stencil_test_enable || write_depth_fb ||
                regs.framebuffer.output_merger.alpha_test.enable ||
                color_fb.GetWidth() != 512 || color_fb.GetHeight() != 400 ||
                midpoint_world_frame != frame) {
                midpoint_flashback.feedback_target.reset();
                return false;
            }
            MM3D::CameraMidpoint::CombinerStages program{};
            const auto stages = regs.texturing.GetTevStages();
            for (unsigned i = 0; i < stages.size(); ++i) {
                const auto& s = stages[i];
                program[i] = {s.sources_raw, s.modifiers_raw, s.ops_raw, s.const_color, s.scales_raw};
            }
            return midpoint_flashback.Observe(color_fb.GetColorBufferPhysicalAddress(),
                regs.texturing.texture0.width, regs.texturing.texture0.height, opaque, program);
        }();
        // A native scene copy would cover the interpolated world. Apply this
        // exact conversion at composition instead, below the text layer.
        if ((!replay_geometry && !flashback_copy) || !succeeded) reject_midpoint_hud(0);
        const bool scene_copy=MM3D::CameraMidpoint::NormalizedSceneCopy(
            MM3D::ScreenShrink::native_normalized.load(),
            midpoint_scene_copies.Contains(frame,regs.texturing.texture0.GetPhysicalAddress()) || padded_scene_copy,
            ortho,u32(regs.pipeline.num_vertices),
            texture_mask,opaque,
            pipeline_info.state.depth_stencil.stencil_test_enable);
        const auto color_address=regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress();
        const bool scene_clear=MM3D::CameraMidpoint::NormalizedSceneClear(
            MM3D::ScreenShrink::native_normalized.load(),
            midpoint_scene_copies.Contains(frame,color_address),
            ortho,u32(regs.pipeline.num_vertices),texture_mask,opaque,
            pipeline_info.state.depth_stencil.stencil_test_enable);
        if(midpoint_scene_clear.Observe(frame,color_address,scene_clear,scene_copy && succeeded))
            reject_midpoint_hud(5);
        // Accepted screen-space effects can cover an interpolated scene with a
        // native scene copy without producing a HUD rejection. Sample those
        // draws during an explicitly requested timing trace as well.
        if(MM3D::InputLatency::Active() && frame%10==0 && ortho &&
           regs.pipeline.num_vertices==4) {
            const auto& u=pica.vs_setup.uniforms.f;
            LOG_INFO(Render_Vulkan,
                "Interpolation screen quad: frame={} texture={:08x} framebuffer={:08x} "
                "scene_source={} blend={} src={} dst={} equation={} mask={} "
                "textures={} model={},{},{},{};{},{},{},{};{},{},{},{} color={},{},{},{}",
                frame,regs.texturing.texture0.GetPhysicalAddress(),
                regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),
                midpoint_scene_copies.Contains(frame,regs.texturing.texture0.GetPhysicalAddress()),
                unsigned(blend.blend_enable),unsigned(blend.src_color_blend_factor.Value()),
                unsigned(blend.dst_color_blend_factor.Value()),unsigned(blend.color_blend_eq.Value()),
                unsigned(blend.color_write_mask),
                unsigned(textures.texture0_enable)|(unsigned(textures.texture1_enable)<<1)|
                    (unsigned(textures.texture2_enable)<<2),
                u[20].x.ToFloat32(),u[20].y.ToFloat32(),u[20].z.ToFloat32(),u[20].w.ToFloat32(),
                u[21].x.ToFloat32(),u[21].y.ToFloat32(),u[21].z.ToFloat32(),u[21].w.ToFloat32(),
                u[22].x.ToFloat32(),u[22].y.ToFloat32(),u[22].z.ToFloat32(),u[22].w.ToFloat32(),
                u[8].x.ToFloat32(),u[8].y.ToFloat32(),u[8].z.ToFloat32(),u[8].w.ToFloat32());
        }
        // The compositor already fits the private world/HUD into the shrinking
        // rectangle. Copying the native scene here would cover that midpoint.
        // Preserve native screen-space draw order. Splitting bars/fades into
        // a final layer would place them above HUD drawn later by the game,
        // changing occlusion on every midpoint frame.
        // The lens mask can follow translucent sky draws. It still precedes
        // opaque scenery; sky alone must not disqualify the stencil pass.
        const bool lens_mask=lens_kind && *lens_kind<2 && midpoint_opaque_world_frame!=frame;
        if(lens_mask && replay_geometry && succeeded)midpoint_stencil_frame=frame;
        if((ortho || layout || fade || midpoint_title_logo) && !scene_copy && !scene_clear && !flashback_copy) {
            if(!replay_geometry || (pipeline_info.state.depth_stencil.stencil_test_enable &&
                              midpoint_stencil_frame!=frame && !midpoint_title_logo)) {
                reject_midpoint_hud(1);
            } else {
                MM3D::Profiles::Profile hud;
                // Background layouts and the death darkener precede opaque
                // world geometry, sometimes after perspective sky draws. Keep
                // them in the scene so later geometry covers them in native order.
                bool use_hud = midpoint_title_logo ||
                    (midpoint_opaque_world_frame == frame && midpoint_stencil_frame != frame &&
                     !midpoint_flashback.feedback_target);
                if (use_hud && ortho && !midpoint_title_logo && !write_depth_fb &&
                    blend.color_write_mask == 15 && midpoint_bloom_composite()) {
                    // The native framebuffer saturates world + bloom before the textbox
                    // blends over it. Adding bloom to a transparent HUD layer defers that
                    // clamp until presentation, brightening translucent edges every other frame.
                    const auto* hud_layer = SampleLayer(0, true);
                    use_hud = hud_layer && hud_layer->Visible(); // preserve any preceding UI
                }
                hud.id = use_hud ? "@camera_midpoint_hud" : "@camera_midpoint";
                hud.presentation=true;hud.source_top=true;
                mm3d_draw_profiles.push_back(hud);
            }
        } else if(!world && !layout) {
            // Unknown top-screen draws must not silently vanish on alternate frames.
            reject_midpoint_hud(2);
        }
    }
    // Only the private midpoint HUD receives the animated MessageWindow plate.
    // The native plate also identifies the immediately following dialogue glyph stream.
    std::optional<MM3D::MessageInterpolation::Pose> message_half;
    std::optional<MM3D::MessageInterpolation::Source> message_source;
    CpuDraw message_cpu_draw{};
    std::optional<unsigned> message_vertex_limit;
    MM3D::MessageInterpolation::RevealTrace reveal_trace;
    const auto message_frame = MM3D::guest_frames.load();
    const auto message_generation = MM3D::LinkPoseCapture::interpolation_generation.load();
    const auto message_fb = regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress();
    const auto message_vertices = u32(regs.pipeline.num_vertices);
    const bool message_plate = message_vertices == 6 && MM3D::CameraMidpoint::PresentPairs() &&
        MM3D::MessageInterpolation::Candidate(pica.vs_setup.GetProgramCodeHash(),
        pica.vs_setup.GetSwizzleDataHash(), message_vertices, pica.vs_setup.uniforms.f[10].w.ToFloat32(), true);
    if (message_glyphs.page || message_plate) {
        const auto& blend = pipeline_info.state.blending;
        const auto& depth = pipeline_info.state.depth_stencil;
        const auto& textures = regs.texturing.main_config;
        using BF = Pica::FramebufferRegs::BlendFactor;
        const bool message_draw = MM3D::CameraMidpoint::PresentPairs() && replay_geometry && succeeded &&
            !shadow_rendering && using_color_fb && !use_pause &&
            MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(), wide_viewport.GetHeight()) &&
            blend.blend_enable && blend.src_color_blend_factor == BF::SourceAlpha &&
            blend.dst_color_blend_factor == BF::OneMinusSourceAlpha &&
            blend.color_blend_eq == Pica::FramebufferRegs::BlendEquation::Add &&
            blend.color_write_mask == 15 && !depth.depth_test_enable && !depth.stencil_test_enable &&
            textures.texture0_enable && !textures.texture1_enable && !textures.texture2_enable;
        if (message_glyphs.page) {
            if (message_draw && message_frame == message_glyphs.frame && message_fb == message_glyphs.framebuffer &&
                message_generation == message_glyphs.generation &&
                pica.vs_setup.GetProgramCodeHash() == 0x9b343fea686d98e0ULL &&
                pica.vs_setup.GetSwizzleDataHash() == 0xac22b79e29209c01ULL &&
                (regs.pipeline.triangle_topology == TriangleTopology::List ||
                 regs.pipeline.triangle_topology == TriangleTopology::Shader) &&
                (accelerate || vertex_batch.size() == message_vertices)) {
                message_vertex_limit = message_glyphs.Take(message_vertices, [&](unsigned row) {
                    MM3D::DialogueReveal::Cell values{};
                    for (unsigned c=0; c<4; ++c) values[c] = pica.vs_setup.uniforms.f[row][c].ToFloat32();
                    return values;
                });
            } else message_glyphs = {};
        }
        if (message_draw && message_plate) {
            MM3D::MessageInterpolation::Values values{};
            for (unsigned r = 0; r < values.size(); ++r)
                for (unsigned c = 0; c < 4; ++c)
                    values[r][c] = pica.vs_setup.uniforms.f[r][c].ToFloat32();
            message_source=MM3D::MessageInterpolation::SourceFor(MM3D::guest_frames.load(),
                MM3D::LinkPoseCapture::interpolation_generation.load(),values);
            if (message_source && !MM3D::CameraMidpoint::native_preview.load())
                message_glyphs = MM3D::MessageInterpolation::RevealFor(*message_source, message_frame,
                    message_generation, message_fb, MM3D::EffectCapture::active.load() ? &reveal_trace : nullptr);
            message_half = message_history.Apply(MM3D::guest_frames.load(), {
                regs.texturing.texture0.GetPhysicalAddress(),
                regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),
                MM3D::LinkPoseCapture::interpolation_generation.load()}, values, message_source);
            if (MM3D::CameraMidpoint::native_preview.load() || (!midpoint_frame_interpolated && !inventory_owner))
                message_half.reset();
            if (message_half && cpu_interpolation) {
                auto uniforms = pica.vs_setup.uniforms;
                for (unsigned r = 0; r < MM3D::MessageInterpolation::Rows.size(); ++r)
                    for (unsigned c = 0; c < 4; ++c)
                        uniforms.f[MM3D::MessageInterpolation::Rows[r]][c] =
                            Pica::f24::FromFloat32((*message_half)[r][c]);
                auto& vertices = midpoint_cpu_vertices;
                vertices.clear();
                if (pica.ReplayCpuVertices(uniforms, [&](const auto& a, const auto& b, const auto& c) {
                        AppendTriangle(vertices, a, b, c);
                    }) && vertices.size() == vertex_batch.size())
                    message_cpu_draw = upload_cpu_draw(vertices);
            }
        }
    }
    std::optional<MM3D::ItemSlideInterpolation::Pose> item_slide_half;
    CpuDraw item_slide_cpu_draw{};
    if (MM3D::CameraMidpoint::PresentPairs() && replay_geometry && succeeded &&
        !shadow_rendering && using_color_fb && !use_pause &&
        MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
        !pipeline_info.state.depth_stencil.depth_test_enable &&
        !pipeline_info.state.depth_stencil.stencil_test_enable &&
        MM3D::ItemSlideInterpolation::Candidate(pica.vs_setup.GetProgramCodeHash(),
            pica.vs_setup.GetSwizzleDataHash(),regs.pipeline.num_vertices)) {
        MM3D::ItemSlideInterpolation::Values values{};
        for(unsigned r=0;r<values.size();++r)for(unsigned c=0;c<4;++c)
            values[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
        const auto frame=MM3D::guest_frames.load();
        const auto generation=MM3D::LinkPoseCapture::interpolation_generation.load();
        item_slide_half=item_slide_history.Apply(frame,{
            regs.texturing.texture0.GetPhysicalAddress(),
            regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),generation},values,
            regs.pipeline.num_vertices,MM3D::ItemSlideInterpolation::Recent(frame,generation));
        if(MM3D::CameraMidpoint::native_preview.load()||!midpoint_frame_interpolated)
            item_slide_half.reset();
        if(item_slide_half)MM3D::CursorInterpolation::Snap(*item_slide_half,values,
            MM3D::CursorInterpolation::Mask(frame,generation,values,regs.pipeline.num_vertices));
        if(item_slide_half&&cpu_interpolation) {
            auto uniforms=pica.vs_setup.uniforms;
            for(unsigned q=0;q<item_slide_half->count;++q)
                uniforms.f[11+q*4][0]=Pica::f24::FromFloat32(item_slide_half->x[q]);
            auto& vertices=midpoint_cpu_vertices;vertices.clear();
            if(pica.ReplayCpuVertices(uniforms,[&](const auto& a,const auto& b,const auto& c){
                    AppendTriangle(vertices,a,b,c);
                })&&vertices.size()==vertex_batch.size())
                item_slide_cpu_draw=upload_cpu_draw(vertices);
        }
    }
    std::optional<MM3D::FileSelectInterpolation::Pose> file_select_half;
    CpuDraw file_select_cpu_draw{};
    {
        const auto& blend=pipeline_info.state.blending;
        const auto& depth=pipeline_info.state.depth_stencil;
        const auto& textures=regs.texturing.main_config;
        const unsigned texture_mask=unsigned(textures.texture0_enable) |
            (unsigned(textures.texture1_enable)<<1) | (unsigned(textures.texture2_enable)<<2);
        if (MM3D::CameraMidpoint::PresentPairs() && replay_geometry && succeeded &&
            !shadow_rendering && using_color_fb && !use_pause &&
            MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
            !depth.depth_test_enable && !depth.stencil_test_enable && blend.color_write_mask==15 &&
            MM3D::FileSelectInterpolation::Candidate(pica.vs_setup.GetProgramCodeHash(),
                pica.vs_setup.GetSwizzleDataHash(),
                texture_mask,depth.depth_write_enable,blend.blend_enable,
                unsigned(blend.src_color_blend_factor.Value()),
                unsigned(blend.dst_color_blend_factor.Value()),
                unsigned(blend.color_blend_eq.Value()),regs.pipeline.num_vertices)) {
            MM3D::FileSelectInterpolation::Values values{};
            for(unsigned r=0;r<values.size();++r)for(unsigned c=0;c<4;++c)
                values[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
            const auto frame=MM3D::guest_frames.load();
            const auto generation=MM3D::LinkPoseCapture::interpolation_generation.load();
            const auto owner=MM3D::FileSelectInterpolation::Owner(frame,generation);
            const bool credits=MM3D::FileSelectInterpolation::CreditsLayout(values,regs.pipeline.num_vertices);
            const auto history_owner=owner?owner:(credits?regs.texturing.texture0.GetPhysicalAddress():0u);
            MM3D::FileSelectInterpolation::Tev tev{};
            const auto stages=regs.texturing.GetTevStages();
            for(unsigned i=0;i<stages.size();++i)
                tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,stages[i].ops_raw,
                    stages[i].const_color,stages[i].scales_raw};
            const MM3D::FileSelectInterpolation::Key layout_key{
                regs.texturing.texture0.GetPhysicalAddress(),
                regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),generation,history_owner};
            file_select_half=!owner && credits ? file_select_history.ApplyCredits(frame,layout_key,
                values,regs.pipeline.num_vertices,!MM3D::CameraMidpoint::native_preview.load()) :
                file_select_history.Apply(frame,layout_key,values,regs.pipeline.num_vertices,
                !MM3D::CameraMidpoint::native_preview.load(),
                owner?MM3D::FileSelectInterpolation::Motion(frame,generation,owner):std::vector<float>{},
                MM3D::FileSelectInterpolation::GlowAlpha(tev));
            if(file_select_half)MM3D::CursorInterpolation::Snap(*file_select_half,values,
                MM3D::CursorInterpolation::Mask(frame,generation,values,regs.pipeline.num_vertices));
            if(file_select_half && cpu_interpolation) {
                auto uniforms=pica.vs_setup.uniforms;
                for(unsigned q=0;q<file_select_half->count;++q) {
                    uniforms.f[11+q*4][0]=Pica::f24::FromFloat32(file_select_half->x[q]);
                    uniforms.f[12+q*4][0]=Pica::f24::FromFloat32(file_select_half->y[q]);
                    if(file_select_half->rectangles)for(unsigned row=0;row<2;++row)for(unsigned c=0;c<4;++c)
                        uniforms.f[11+q*4+row][c]=Pica::f24::FromFloat32((*file_select_half->rectangles)[q*2+row][c]);
                }
                auto& vertices=midpoint_cpu_vertices;vertices.clear();
                if(pica.ReplayCpuVertices(uniforms,[&](const auto& a,const auto& b,const auto& c){
                        AppendTriangle(vertices,a,b,c);
                    })&&vertices.size()==vertex_batch.size())
                    file_select_cpu_draw=upload_cpu_draw(vertices);
            }
        }
    }
    std::optional<MM3D::InventoryInterpolation::Pose> inventory_half;
    CpuDraw inventory_cpu_draw{};
    const bool trace_layout=MM3D::EffectCapture::Recording(MM3D::guest_frames.load()) &&
        !shadow_rendering && using_color_fb &&
        MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
        MM3D::FileSelectInterpolation::Layout(pica.vs_setup.GetProgramCodeHash(),
            pica.vs_setup.GetSwizzleDataHash(),regs.pipeline.num_vertices);
    MM3D::EffectCapture::LayoutReplay layout_trace{
        .frame=MM3D::guest_frames.load(),.texture=regs.texturing.texture0.GetPhysicalAddress(),
        .vertices=regs.pipeline.num_vertices,.owner=message_source?(*message_source)[0]:inventory_owner,
        .flags=(pica.CanReplayCpuVertices()?4u:0u)|(cpu_interpolation?32u:0u)|
            (use_pause?64u:0u)|(succeeded?128u:0u)|(message_source?256u:0u)|(message_half?512u:0u)};
    if (trace_layout) {
        layout_trace.dialogue_previous=reveal_trace.previous;
        layout_trace.dialogue_visible=reveal_trace.visible;
        layout_trace.dialogue_publication_age=reveal_trace.age;
        layout_trace.dialogue_clock_delta=reveal_trace.clock_delta;
    }
    const auto banner_owner=MM3D::BannerInterpolation::Owner(MM3D::guest_frames.load(),
        MM3D::LinkPoseCapture::interpolation_generation.load());
    const auto magic_uv=[&](unsigned row) {
        MM3D::MagicMeterInterpolation::Row result{};
        for(unsigned c=0;c<4;++c)result[c]=pica.vs_setup.uniforms.f[row][c].ToFloat32();
        return result;
    };
    const bool magic_meter=MM3D::MagicMeterInterpolation::Candidate(
        pica.vs_setup.GetProgramCodeHash(),pica.vs_setup.GetSwizzleDataHash(),
        regs.pipeline.num_vertices,pica.vs_setup.uniforms.f[10].w.ToFloat32(),magic_uv(94),magic_uv(95));
    const bool heart_pulse=MM3D::HeartInterpolation::Candidate(
        pica.vs_setup.GetProgramCodeHash(),pica.vs_setup.GetSwizzleDataHash(),
        regs.pipeline.num_vertices,pica.vs_setup.uniforms.f[10].w.ToFloat32(),magic_uv(94),magic_uv(95));
    const bool countdown=minigame_lettering_atlas && regs.texturing.texture0.width==128 && regs.pipeline.num_vertices==6;
    const bool perfect=minigame_lettering_atlas && regs.texturing.texture0.width==256;
    if((inventory_owner||banner_owner||magic_meter||heart_pulse||countdown||perfect) && MM3D::CameraMidpoint::PresentPairs() && replay_geometry && succeeded &&
       !shadow_rendering && using_color_fb && !use_pause &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight())) {
        const auto& blend=pipeline_info.state.blending;
        const auto& depth=pipeline_info.state.depth_stencil;
        const auto& textures=regs.texturing.main_config;
        if(!depth.depth_test_enable && !depth.stencil_test_enable && blend.color_write_mask==15 &&
           MM3D::FileSelectInterpolation::Candidate(pica.vs_setup.GetProgramCodeHash(),
               pica.vs_setup.GetSwizzleDataHash(),unsigned(textures.texture0_enable)|
                   (unsigned(textures.texture1_enable)<<1)|(unsigned(textures.texture2_enable)<<2),
               depth.depth_write_enable,blend.blend_enable,unsigned(blend.src_color_blend_factor.Value()),
               unsigned(blend.dst_color_blend_factor.Value()),unsigned(blend.color_blend_eq.Value()),
               regs.pipeline.num_vertices)) {
            layout_trace.flags|=1;
            MM3D::InventoryInterpolation::Values values{};
            for(unsigned r=0;r<values.size();++r)for(unsigned c=0;c<4;++c)
                values[r][c]=pica.vs_setup.uniforms.f[r][c].ToFloat32();
            MM3D::InventoryInterpolation::Tev tev{};
            const auto stages=regs.texturing.GetTevStages();
            for(unsigned i=0;i<stages.size();++i)
                tev[i]={stages[i].sources_raw,stages[i].modifiers_raw,stages[i].ops_raw,
                    stages[i].const_color,stages[i].scales_raw};
            const MM3D::FileSelectInterpolation::Key key{
                regs.texturing.texture0.GetPhysicalAddress(),
                regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),
                MM3D::LinkPoseCapture::interpolation_generation.load(),inventory_owner?inventory_owner:banner_owner};
            if(perfect) {
                inventory_half=perfect_history.Apply(MM3D::guest_frames.load(),key,values,regs.pipeline.num_vertices,tev);
            } else if(countdown) {
                // Native Go! draws its face at depth zero and its expanding echo
                // at positive depth. The signature also includes the cue's atlas cell.
                auto cue_key=key;
                const bool go=values[94][3]==1.f && values[95][1]==.375f;
                cue_key[3]=go && values[13][0]>0.f ? 2u : 1u;
                inventory_half=countdown_history.Apply(MM3D::guest_frames.load(),cue_key,values,6,tev);
            } else if(heart_pulse) {
                inventory_half=heart_history.Apply(MM3D::guest_frames.load(),
                    {key[0],key[1],key[2]},values,regs.pipeline.num_vertices,tev);
            } else if(magic_meter) {
                inventory_half=magic_meter_history.Apply(MM3D::guest_frames.load(),
                    {key[0],key[1],key[2]},values,tev);
            } else {
                inventory_half=inventory_owner?
                    inventory_history.Apply(MM3D::guest_frames.load(),key,values,regs.pipeline.num_vertices,tev):
                    banner_history.Apply(MM3D::guest_frames.load(),key,values,regs.pipeline.num_vertices,tev);
            }
            if(inventory_half) {
                layout_trace.flags|=2;
                if(trace_layout)for(unsigned r=0;r<96;++r)if(inventory_half->rows[r])
                    for(unsigned c=0;c<4;++c)layout_trace.uniform_delta=std::max(
                        layout_trace.uniform_delta,std::abs(inventory_half->values[r][c]-values[r][c]));
            }
            if(MM3D::CameraMidpoint::native_preview.load())inventory_half.reset();
            if(inventory_half)MM3D::CursorInterpolation::Snap(*inventory_half,values,
                MM3D::CursorInterpolation::Mask(MM3D::guest_frames.load(),key[2],values,regs.pipeline.num_vertices));
        }
    }
    // The checking layout may batch the stationary blackboard with the frame.
    // Keep their transforms and opacity independent as the native batch splits.
    if(MM3D::CameraMidpoint::PresentPairs() && replay_geometry && succeeded && !shadow_rendering && using_color_fb &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight()) &&
       MM3D::ShowPictograph::Recent(message_frame) && !MM3D::CameraMidpoint::native_preview.load()) {
        const auto shader=pica.vs_setup.GetProgramCodeHash(),swizzle=pica.vs_setup.GetSwizzleDataHash();
        const unsigned count=regs.pipeline.num_vertices;
        const auto& tex=regs.texturing;
        const unsigned mask=unsigned(tex.main_config.texture0_enable)|(unsigned(tex.main_config.texture1_enable)<<1)|
                            (unsigned(tex.main_config.texture2_enable)<<2);
        const auto control=magic_uv(10);
        const bool photo=count==6 && mask==1 && shader==0x9b343fea686d98e0ULL && swizzle==0xac22b79e29209c01ULL &&
            tex.texture0.width==512 && tex.texture0.height==256 && (control[1]==1 || control[1]==2) &&
            control[2]==94 && magic_uv(94)[3]==400.f/512 && magic_uv(95)[2]==240.f/256;
        const bool border=photo_frame!=0;
        const bool single_board=count==6 && mask==0 && shader==0x9b343fea686d98e0ULL &&
            swizzle==0xac22b79e29209c01ULL && control[1]==3 && control[2]==0 && control[3]<0;
        const auto sample=(photo || border || single_board)?MM3D::ShowPictograph::Sample(message_frame):std::nullopt;
        const auto buffer=regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress();
        if(sample && (photo || border)) {
            const unsigned pane=border?photo_frame:10;
            const unsigned colors=border?unsigned(magic_uv(pane)[3]):0;
            MM3D::ShowPictograph::PhotoDraw draw{magic_uv(pane+1),magic_uv(pane+2),{},fs_data.const_color[0].w};
            if(border)for(unsigned i=0;i<4;++i)draw.opacity[i]=magic_uv(colors+i)[0];
            auto half=shutter_history[border?0:unsigned(control[1])].Observe(*sample,message_frame,
                buffer,photo?tex.texture0.GetPhysicalAddress():0,draw);
            if(!sample->closing && sample->current.alpha>0 &&
               (sample->previous.y!=sample->current.y || sample->previous.alpha!=sample->current.alpha)) {
                half=draw;
                half->y[0]+=(sample->previous.y-sample->current.y)*.5f;
                const float ratio=.5f*(1+sample->previous.alpha/sample->current.alpha);
                if(photo)half->tint*=ratio;
                else for(float& opacity:half->opacity)opacity*=ratio;
            }
            if(half) {
                MM3D::InventoryInterpolation::Pose pose{};
                pose.alpha=half->tint;
                pose.rows[pane+1]=pose.rows[pane+2]=true;
                pose.values[pane+1]=half->x;pose.values[pane+2]=half->y;
                if(border)for(unsigned i=0;i<4;++i) {
                    pose.rows[colors+i]=true;pose.values[colors+i]=magic_uv(colors+i);
                    pose.values[colors+i][0]=half->opacity[i];
                }
                inventory_half=pose;
            }
        }
        if(sample && ((border && count==12) || single_board)) {
            const unsigned pane=control[3]<0?10:14;
            const float reg=-magic_uv(pane)[3];
            if(reg>=18 && reg<=95 && reg==std::floor(reg)) {
                const unsigned color=unsigned(reg);
                const auto rgba=magic_uv(color);
                if(rgba[1]==0 && rgba[2]==0 && rgba[3]==0) {
                    MM3D::ShowPictograph::PhotoDraw board{magic_uv(pane+1),magic_uv(pane+2),{rgba[0]},
                                                          fs_data.const_color[0].w};
                    // A lone black quad must match the one previously batched with this frame.
                    if(auto half=shutter_history[3].Observe(*sample,message_frame,buffer,0,board,single_board)) {
                        if(!inventory_half)inventory_half.emplace();
                        inventory_half->alpha=half->tint;
                        inventory_half->rows[color]=true;inventory_half->values[color]=rgba;
                        inventory_half->values[color][0]=half->opacity[0];
                    }
                }
            }
        }
    }
    if(inventory_half && cpu_interpolation) {
        auto uniforms=pica.vs_setup.uniforms;
        for(unsigned r=0;r<96;++r)if(inventory_half->rows[r])for(unsigned c=0;c<4;++c)
            uniforms.f[r][c]=Pica::f24::FromFloat32(inventory_half->values[r][c]);
        auto& vertices=midpoint_cpu_vertices;vertices.clear();
        if(pica.ReplayCpuVertices(uniforms,[&](const auto& a,const auto& b,const auto& c){
            AppendTriangle(vertices,a,b,c);
        }) && vertices.size()==vertex_batch.size()) {
            inventory_cpu_draw=upload_cpu_draw(vertices);
            layout_trace.flags|=8;
            if(trace_layout)for(unsigned i=0;i<vertices.size();++i)for(unsigned c=0;c<4;++c)
                layout_trace.position_delta=std::max(layout_trace.position_delta,
                    std::abs(vertices[i].position[c]-vertex_batch[i].position[c]));
        }
        else inventory_half.reset();
    }
    if((lens_kind || letterbox_kind) && MM3D::CameraMidpoint::PresentPairs() && replay_geometry && succeeded && !use_pause) {
        if(lens_kind)inventory_half=lens_history.Apply(MM3D::guest_frames.load(),
            {regs.texturing.texture0.GetPhysicalAddress(),regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),
             MM3D::LinkPoseCapture::interpolation_generation.load()},*lens_kind,lens_values);
        else inventory_half=letterbox_history.Apply(MM3D::guest_frames.load(),
            {regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),
             MM3D::LinkPoseCapture::interpolation_generation.load()},*letterbox_kind,lens_values);
        if(MM3D::CameraMidpoint::native_preview.load())inventory_half.reset();
        if(inventory_half && cpu_interpolation) {
            auto uniforms=pica.vs_setup.uniforms;
            for(unsigned r=20;r<23;++r)for(unsigned c=0;c<4;++c)
                uniforms.f[r][c]=Pica::f24::FromFloat32(inventory_half->values[r][c]);
            auto& vertices=midpoint_cpu_vertices;vertices.clear();
            if(pica.ReplayCpuVertices(uniforms,[&](const auto& a,const auto& b,const auto& c){
                AppendTriangle(vertices,a,b,c);
            }) && vertices.size()==vertex_batch.size())inventory_cpu_draw=upload_cpu_draw(vertices);
            else inventory_half.reset();
        }
    }
    CpuDraw iris_cpu_draw{};
    if(iris_draw && cpu_interpolation && succeeded && !use_pause && MM3D::CameraMidpoint::PresentPairs()) {
        MM3D::IrisInterpolation::Vertices sample(vertex_batch.size());
        for(unsigned i=0;i<sample.size();++i) {
            for(unsigned c=0;c<4;++c){sample[i].position[c]=vertex_batch[i].position[c];sample[i].color[c]=vertex_batch[i].color[c];}
            for(unsigned c=0;c<2;++c)sample[i].uv[c]=vertex_batch[i].tex_coord0[c];
        }
        const auto half=iris_history.Apply(MM3D::guest_frames.load(),
            {regs.texturing.texture0.GetPhysicalAddress(),regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),
             MM3D::LinkPoseCapture::interpolation_generation.load()},sample);
        if(half && !MM3D::CameraMidpoint::native_preview.load()) {
            auto& vertices=midpoint_cpu_vertices;vertices=vertex_batch;
            for(unsigned i=0;i<vertices.size();++i) {
                for(unsigned c=0;c<2;++c) {
                    vertices[i].position[c]=(*half)[i].position[c];
                    vertices[i].tex_coord0[c]=(*half)[i].uv[c];
                }
                for(unsigned c=0;c<4;++c)vertices[i].color[c]=(*half)[i].color[c];
            }
            iris_cpu_draw=upload_cpu_draw(vertices);
        }
    }
    CpuDraw dungeon_map_cpu_draw{};
    const auto radar_atlas=[&] {
        constexpr u32 bytes=128*64*2;
        const auto ref=memory.GetPhysicalRef(regs.texturing.texture0.GetPhysicalAddress());
        return ref && ref.GetSize()>=bytes &&
            MM3D::HudSampling::MatchesMinimap(128,64,unsigned(regs.texturing.texture0_format.Value()),
                Common::ComputeHash64(ref.GetPtr(),bytes));
    };
    if(dungeon_map_draw && cpu_interpolation && succeeded && !shadow_rendering && using_color_fb && !use_pause &&
       MM3D::Widescreen::IsTopViewport(wide_viewport.GetWidth(),wide_viewport.GetHeight())) {
        const auto& depth=pipeline_info.state.depth_stencil;
        const auto& blend=pipeline_info.state.blending;const auto& tex=regs.texturing.main_config;
        using BF=Pica::FramebufferRegs::BlendFactor;
        if(!depth.depth_test_enable&&!depth.depth_write_enable&&!depth.stencil_test_enable&&
           blend.blend_enable&&blend.src_color_blend_factor==BF::SourceAlpha&&
           blend.dst_color_blend_factor==BF::OneMinusSourceAlpha&&blend.color_write_mask==15&&
           blend.color_blend_eq==Pica::FramebufferRegs::BlendEquation::Add&&
           tex.texture0_enable&&!tex.texture1_enable&&!tex.texture2_enable && (!gameplay_radar || radar_atlas())) {
            if(dungeon_map_capture)dungeon_map_capture->dungeon_map_gates|=16;
            MM3D::DungeonMapInterpolation::Vertices sample(vertex_batch.size());
            for(unsigned i=0;i<sample.size();++i) {
                for(unsigned c=0;c<4;++c){sample[i].position[c]=vertex_batch[i].position[c];sample[i].color[c]=vertex_batch[i].color[c];}
                for(unsigned c=0;c<2;++c)sample[i].uv[c]=vertex_batch[i].tex_coord0[c];
            }
            const auto half=dungeon_map_history.Apply(MM3D::guest_frames.load(),
                {*dungeon_map_identity,regs.texturing.texture0.GetPhysicalAddress(),
                 regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),
                 MM3D::LinkPoseCapture::interpolation_generation.load()},sample,gameplay_radar);
            if(dungeon_map_capture) {
                dungeon_map_capture->dungeon_map_result=unsigned(dungeon_map_history.result);
                dungeon_map_capture->dungeon_map_mismatch=dungeon_map_history.mismatch;
                if(half)for(unsigned c=0;c<2;++c)
                    dungeon_map_capture->dungeon_map_delta[c]=(*half)[0].position[c]-sample[0].position[c];
            }
            if(half&&!MM3D::CameraMidpoint::native_preview.load()) {
                auto& vertices=midpoint_cpu_vertices;vertices=vertex_batch;
                for(unsigned i=0;i<vertices.size();++i)for(unsigned c=0;c<2;++c)vertices[i].position[c]=(*half)[i].position[c];
                dungeon_map_cpu_draw=upload_cpu_draw(vertices);
                if(dungeon_map_capture&&dungeon_map_cpu_draw.count)dungeon_map_capture->dungeon_map_gates|=32;
            }
        }
    }
    CpuDraw glare_cpu_draw{};
    std::optional<float> glare_half_alpha;
    if(glare_candidate && cpu_interpolation && succeeded && !use_pause) {
        MM3D::GlareInterpolation::ScreenSample sample;
        sample.alpha=fs_data.const_color[1].w;
        sample.vertices.resize(vertex_batch.size());
        for(unsigned i=0;i<vertex_batch.size();++i) {
            for(unsigned c=0;c<4;++c) {
                sample.vertices[i].position[c]=vertex_batch[i].position[c];
                sample.vertices[i].color[c]=vertex_batch[i].color[c];
            }
            for(unsigned c=0;c<2;++c)sample.vertices[i].uv[c]=vertex_batch[i].tex_coord0[c];
        }
        const auto half=glare_cpu_history[regs.pipeline.num_vertices==10].Apply(MM3D::guest_frames.load(),
            {regs.texturing.texture0.GetPhysicalAddress(),regs.framebuffer.framebuffer.GetColorBufferPhysicalAddress(),
             MM3D::CameraMidpoint::generation.load()},sample);
        if(half && !MM3D::CameraMidpoint::native_preview.load()) {
            auto& vertices=midpoint_cpu_vertices;vertices=vertex_batch;
            for(unsigned i=0;i<vertices.size();++i) {
                for(unsigned c=0;c<2;++c)vertices[i].position[c]=half->vertices[i].position[c];
                for(unsigned c=0;c<4;++c)vertices[i].color[c]=half->vertices[i].color[c];
            }
            glare_cpu_draw=upload_cpu_draw(vertices);glare_half_alpha=half->alpha;
        }
    }
    const float native_clip_x=vs_data.clip_scale_x,native_clip_y=vs_data.clip_scale_y;
    for (const auto& match : mm3d_draw_profiles) {
        if (!match.presentation) continue;
        // Initial atlas presentation supports the full, rotated 320x240 lower-screen viewport.
        // Do not accidentally replay top-screen uses of the same HUD atlas.
        if(match.atlas_selection && (viewport.width<=0 || viewport.height<=0 ||
            s64(viewport.width)*4!=s64(viewport.height)*3)) {++MM3D::prompt_unsupported;continue;}
        using BF = Pica::FramebufferRegs::BlendFactor;
        using BE = Pica::FramebufferRegs::BlendEquation;
        const auto& blend = pipeline_info.state.blending;
        const bool top_ui_source = match.source_top;
        const bool minimap=match.id=="@minimap";
        const bool scene_background=match.id=="@camera_midpoint";
        const bool midpoint_ui=scene_background || match.id=="@camera_midpoint_hud";
        MM3D::InterpolationPerformance::Scope performance_overlay{MM3D::InterpolationPerformance::Part::Replay,midpoint_ui};
        const bool stencil_scene=scene_background && midpoint_stencil_frame==MM3D::guest_frames.load();
        // Sun glare uses source-alpha additive color. Keep it in the ordered
        // HUD replay, with emission but no additional coverage of the world.
        const bool additive=midpoint_ui && blend.blend_enable &&
            (blend.src_color_blend_factor==BF::SourceAlpha || midpoint_bloom_composite()) &&
            blend.dst_color_blend_factor==BF::One && blend.color_blend_eq==BE::Add;
        // Bounded, read-only vertex capture for the verified glare candidate.
        // Matrix captures show fixed transforms; motion lives in these buffers.
        if(additive && accelerate && MM3D::InputLatency::Active() &&
           regs.pipeline.num_vertices==72 &&
           pica.vs_setup.GetProgramCodeHash()==0x89b1ab98da3d9241ULL &&
           pica.vs_setup.GetSwizzleDataHash()==0x6f0b398b1fc186a9ULL) {
            const auto session=MM3D::InputLatency::session.load();
            if(glare_trace_session!=session) {
                glare_trace_session=session;glare_trace_samples=0;glare_trace_frame=0;
            }
            const auto frame=MM3D::guest_frames.load();
            if(glare_trace_frame!=frame && glare_trace_samples<120) {
                glare_trace_frame=frame;++glare_trace_samples;
                const auto& attributes=regs.pipeline.vertex_attributes;
                std::string formats;
                for(unsigned i=0;i<12;++i)
                    formats+=fmt::format(" {}:{}/{}/{}",i,unsigned(attributes.GetFormat(i)),
                        attributes.GetNumElements(i),regs.vs.GetRegisterForAttribute(i));
                unsigned slot=0;
                for(const auto& loader:attributes.attribute_loaders) {
                    const auto current_slot=slot++;
                    if(!loader.component_count || !loader.byte_count)continue;
                    const u64 address=u64(attributes.GetPhysicalBaseAddress())+loader.data_offset+
                        u64(vertex_info.vs_input_index_min)*loader.byte_count;
                    const u64 size=u64(vertex_info.vs_input_index_max-vertex_info.vs_input_index_min+1)*loader.byte_count;
                    if(address>0xffffffff || size>4096 || !size)continue;
                    const auto source=memory.GetPhysicalRef(static_cast<PAddr>(address));
                    if(source.GetSize()<size)continue;
                    std::string bytes,components;
                    for(unsigned i=0;i<loader.component_count && i<12;++i)
                        components+=fmt::format(" {},",loader.GetComponent(i));
                    for(u64 i=0;i<size;++i)bytes+=fmt::format("{:02x}",source.GetPtr()[i]);
                    LOG_INFO(Render_Vulkan,
                        "Glare vertices: session={} frame={} loader={} first={} last={} stride={} components={} formats={} bytes={}",
                        session,frame,current_slot,vertex_info.vs_input_index_min,vertex_info.vs_input_index_max,
                        u32(loader.byte_count),components,formats,bytes);
                }
            }
        }
        const bool supported = !shadow_rendering &&
            (minimap || top_ui_source || (!pipeline_info.state.depth_stencil.stencil_test_enable &&
             (!pipeline_info.state.depth_stencil.depth_test_enable ||
              pipeline_info.state.depth_stencil.depth_compare_op == Pica::FramebufferRegs::CompareFunc::Always))) &&
            (stencil_scene || additive || (minimap && !blend.blend_enable) || (blend.blend_enable && blend.src_color_blend_factor == BF::SourceAlpha &&
            blend.dst_color_blend_factor == BF::OneMinusSourceAlpha && blend.color_blend_eq == BE::Add)) &&
            (stencil_scene || (blend.color_write_mask & 7) == 7) &&
            viewport.x >= 0 && viewport.y >= 0 && viewport.width > 0 && viewport.height > 0;
        if (supported) {
            if (!prompt_layers.contains(match.id) && prompt_layers.size() >= 16) {
                MM3D::prompt_unsupported.fetch_add(1);
                if(midpoint_ui)reject_midpoint_hud(3);
                continue;
            }
            auto& prompt_layer = prompt_layers[match.id];
            if (!prompt_layer) prompt_layer = std::make_unique<MM3D::PromptLayer>(instance, scheduler, renderpass_cache,midpoint_ui);
            if(scene_background && midpoint_target_frame!=MM3D::guest_frames.load()) {
                prompt_layer->NextFrame(midpoint_background());midpoint_target_frame=MM3D::guest_frames.load();
                midpoint_frame_interpolated=false;
            }
            if(scene_background) {
                prompt_layer->profile.id="@camera_midpoint";
                prompt_layer->profile.source_top=true;
                prompt_layer->profile.scale=.42f;
                prompt_layer->profile.x=.26f;prompt_layer->profile.y=-.26f;
            } else {
                prompt_layer->profile = match;
            }
            // Replay copies are placed with their own preserved source aspect.
            // Applying the scene correction here too would squeeze them twice.
            const float copy_clip_x=midpoint_ui?native_clip_x:1.f;
            const float copy_clip_y=midpoint_ui?native_clip_y:1.f;
            if(vs_data.clip_scale_x!=copy_clip_x || vs_data.clip_scale_y!=copy_clip_y) {
                vs_data.clip_scale_x=copy_clip_x; vs_data.clip_scale_y=copy_clip_y; vs_data_dirty=true;
            }
            atlas_uniforms={};
            if(match.atlas_selection) MM3D::Atlas::Build(match,atlas_uniforms);
            atlas_uniforms.info[3]=hud_flags;atlas_uniforms.hud=guest_regions.hud;
            if (hud_flags&16) {
                if (!match.atlas_selection) atlas_uniforms.regions=guest_regions.regions;
                atlas_uniforms.secondary_particles=guest_regions.secondary_particles;
                atlas_uniforms.particle_columns=guest_regions.particle_columns;
                atlas_uniforms.particle_rows=guest_regions.particle_rows;
            }
            inventory_override = midpoint_ui ? inventory_half : std::nullopt;
            if(photo_frame && inventory_override) {
                const auto& pose=*inventory_override;
                const unsigned x=photo_frame+1,y=photo_frame+2;
                atlas_uniforms.hud.shape[1]=photo_interior(pose.rows[x]?pose.values[x]:layout_row(x),
                                                          pose.rows[y]?pose.values[y]:layout_row(y));
            }
            if((hud_flags&8) && inventory_override && inventory_override->rows[94])
                atlas_uniforms.hud.fill_uv[0][2]=inventory_override->values[94][3];
            if(midpoint_ui && use_pause)atlas_uniforms.pause=pause_draw;
            item_slide_override = midpoint_ui ? item_slide_half : std::nullopt;
            file_select_override = midpoint_ui ? file_select_half : std::nullopt;
            message_override = midpoint_ui ? message_half : std::nullopt;
            if (midpoint_ui && message_cpu_draw.count) {
                midpoint_cpu_draw = message_cpu_draw;
                use_midpoint_cpu_draw = true;
            }
            if(midpoint_ui && item_slide_cpu_draw.count) {
                midpoint_cpu_draw=item_slide_cpu_draw;
                use_midpoint_cpu_draw=true;
            }
            if(midpoint_ui && file_select_cpu_draw.count) {
                midpoint_cpu_draw=file_select_cpu_draw;
                use_midpoint_cpu_draw=true;
            }
            if(midpoint_ui && inventory_cpu_draw.count) {
                midpoint_cpu_draw=inventory_cpu_draw;
                use_midpoint_cpu_draw=true;
            }
            if(midpoint_ui && iris_cpu_draw.count) {
                midpoint_cpu_draw=iris_cpu_draw;use_midpoint_cpu_draw=true;
            }
            if(midpoint_ui && dungeon_map_cpu_draw.count) {
                midpoint_cpu_draw=dungeon_map_cpu_draw;use_midpoint_cpu_draw=true;
            }
            if(midpoint_ui && additive && glare_cpu_draw.count && midpoint_frame_interpolated) {
                midpoint_cpu_draw=glare_cpu_draw;use_midpoint_cpu_draw=true;
                glare_alpha_override=glare_half_alpha;
            }
            const bool sample_hud=match.id=="@camera_midpoint_hud";
            const bool multi=sample_hud || match.id=="@camera_midpoint";
            const bool first_title_depth=midpoint_title_depth_frame!=MM3D::guest_frames.load();
            for(sample_slot=0;sample_slot<(multi?samples:1u);++sample_slot) {
            replay_phase=multi?phase_for(sample_slot):.5f;
            auto* target=multi?sample_layer(prompt_layer.get(),sample_slot,sample_hud):prompt_layer.get();
            fs_data_dirty=true; UploadUniforms(accelerate);
            pipeline_cache.UseFragmentShader(regs,user_config,match.atlas_selection || (midpoint_ui && use_pause) || hud_flags);
            const unsigned w = std::max<unsigned>(draw_rect.right, viewport.x + viewport.width);
            const unsigned h = std::max<unsigned>(draw_rect.top, viewport.y + viewport.height);
            const bool title_depth=midpoint_ui && midpoint_title_logo;
            const auto depth_compare=regs.framebuffer.output_merger.depth_test_func.Value();
            using CF=Pica::FramebufferRegs::CompareFunc;
            const bool reverse_depth=depth_compare==CF::GreaterThan || depth_compare==CF::GreaterThanOrEqual;
            const bool reset_title_depth=title_depth && first_title_depth;
            if (target->Begin(w, h,reverse_depth?0.f:1.f,reset_title_depth)) {
                if(title_depth)midpoint_title_depth_frame=MM3D::guest_frames.load();
                const auto saved = pipeline_info;
                pipeline_info.dynamic_info.viewport = {viewport.x,viewport.y,
                    viewport.x+viewport.width,viewport.y+viewport.height};
                pipeline_info.dynamic_info.scissor = draw_rect;
                pipeline_info.state.attachments.color = VideoCore::PixelFormat::RGBA8;
                pipeline_info.state.attachments.depth = midpoint_ui?VideoCore::PixelFormat::D24S8:VideoCore::PixelFormat::Invalid;
                if(!stencil_scene && !title_depth)pipeline_info.state.depth_stencil.value = 0;
                auto& copy_blend = pipeline_info.state.blending;
                if(!stencil_scene)copy_blend.color_write_mask = 15;
                // Alpha stores accumulated coverage, not brightness. An additive
                // flare contributes RGB but preserves prior coverage. Later HUD
                // or bars still attenuate it in the game's submission order.
                if(!stencil_scene) {
                    copy_blend.src_alpha_blend_factor.Assign(additive?BF::Zero:BF::One);
                    copy_blend.dst_alpha_blend_factor.Assign(additive?BF::One:BF::OneMinusSourceAlpha);
                    copy_blend.alpha_blend_eq.Assign(BE::Add);
                }
                // Block on this small diagnostic pipeline rather than publishing a skipped draw.
                pipeline_cache.BindPipeline(pipeline_info, true);
                const auto native_position=binding_offsets[0];
                if(additive && glare_vertex_offset && midpoint_frame_interpolated &&
                   !MM3D::CameraMidpoint::native_preview.load())binding_offsets[0]=*glare_vertex_offset;
                const bool replay_submitted=draw_batch(midpoint_ui ? message_vertex_limit : std::nullopt);
                if(midpoint_ui && replay_submitted && message_vertex_limit) {
                    layout_trace.dialogue_midpoint_vertices=int(*message_vertex_limit);
                    if(*message_vertex_limit < message_vertices)
                        midpoint_frame_interpolated=true;
                }
                if(dungeon_map_capture&&midpoint_ui&&replay_submitted&&dungeon_map_cpu_draw.count)
                    dungeon_map_capture->dungeon_map_gates|=64;
                if(midpoint_ui && replay_submitted && message_half &&
                   (!cpu_interpolation || (use_midpoint_cpu_draw && message_cpu_draw.count)))
                    layout_trace.flags|=1024;
                if(midpoint_ui && replay_submitted && inventory_half &&
                   (!cpu_interpolation || (use_midpoint_cpu_draw && inventory_cpu_draw.count))) {
                    layout_trace.flags|=16;
                    if(MM3D::CameraMidpoint::capture_menu_pair_at_us.load()) {
                        for(unsigned r=11;r<10+4*(regs.pipeline.num_vertices/6);r+=4) {
                            if(inventory_half->rows[r] && std::abs(inventory_half->values[r][0]-
                                pica.vs_setup.uniforms.f[r][0].ToFloat32())>1.f) {
                                MM3D::CameraMidpoint::capture_menu_motion_frame=MM3D::guest_frames.load();
                                break;
                            }
                        }
                    }
                }
                // Menus can establish the alternate frame without a moving
                // world camera. Keep the frozen scene alive on UI-only pages.
                if(midpoint_ui && inventory_owner) {
                    midpoint_generation=MM3D::CameraMidpoint::generation.load();
                    midpoint_last_draw_ms=std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count();
                }
                if(midpoint_ui && ((file_select_half && (!cpu_interpolation || file_select_cpu_draw.count)) ||
                    inventory_half || ((iris_cpu_draw.count || dungeon_map_cpu_draw.count) && replay_submitted) || (inventory_owner && message_half && (!cpu_interpolation || message_cpu_draw.count))))
                    midpoint_frame_interpolated=true;
                binding_offsets[0]=native_position;
                target->x = viewport.x; target->y = viewport.y;
                target->viewport_width = viewport.width;
                target->viewport_height = viewport.height;
                target->End(!midpoint_ui);
                pipeline_info = saved;
                if(minimap) ++MM3D::Minimap::draws;
                MM3D::prompt_replays.fetch_add(1);
            } else {
                MM3D::prompt_unsupported.fetch_add(1);
                if(midpoint_ui)reject_midpoint_hud(4);
            }
            }
            replay_phase=.5f;sample_slot=0;
        } else {
            MM3D::prompt_unsupported.fetch_add(1);
            if(midpoint_ui)reject_midpoint_hud(5);
        }
        use_midpoint_cpu_draw = false;
        if(glare_alpha_override) {glare_alpha_override.reset();fs_data_dirty=true;UploadUniforms(accelerate);}
        if (message_override || item_slide_override || file_select_override || inventory_override) {
            if(inventory_override)fs_data_dirty=true;
            inventory_override.reset();
            if(file_select_override&&file_select_override->alpha)fs_data_dirty=true;
            file_select_override.reset();
            item_slide_override.reset();
            message_override.reset();
            pica.vs_setup.uniforms_dirty = true;
            UploadUniforms(accelerate);
        }
    }
    if(dungeon_map_capture) {
        dungeon_map_capture->dungeon_map_gates|=(succeeded?8u:0u)|(midpoint_frame_interpolated?128u:0u)|
            (midpoint_hud_failed?256u:0u);
        MM3D::EffectCapture::Observe(std::move(*dungeon_map_capture));
    }
    if(trace_layout)MM3D::EffectCapture::ObserveLayoutReplay(layout_trace);
#endif
    vertex_batch.clear();
    return succeeded;
}

void RasterizerVulkan::SyncTextureUnits(const Framebuffer* framebuffer) {
    using TextureType = Pica::TexturingRegs::TextureConfig::TextureType;
#ifdef ENABLE_MM3D_PRESENTATION
    pause_draw={};
    hud_sampling_override = -1;
    minigame_lettering_atlas = false;
#endif
    const auto pica_textures = regs.texturing.GetTextures();
    const bool use_cube_heap =
        pica_textures[0].enabled && pica_textures[0].config.type == TextureType::ShadowCube;
    const auto texture_set = pipeline_cache.Acquire(use_cube_heap ? DescriptorHeapType::Texture
                                                                  : DescriptorHeapType::Texture);

    for (u32 texture_index = 0; texture_index < pica_textures.size(); ++texture_index) {
        const auto& texture = pica_textures[texture_index];

        // If the texture unit is disabled bind a null surface to it
        if (!texture.enabled) {
            switch (texture.config.type.Value()) {
            case TextureType::TextureCube:
            case TextureType::ShadowCube: {
                Surface& null_surface = res_cache.GetSurface(VideoCore::NULL_SURFACE_CUBE_ID);
                const Sampler& null_sampler = res_cache.GetSampler(VideoCore::NULL_SURFACE_CUBE_ID);
                update_queue.AddImageSampler(texture_set, texture_index, 0,
                                             null_surface.ImageView(), null_sampler.Handle());
                break;
            }
            default: {
                Surface& null_surface = res_cache.GetSurface(VideoCore::NULL_SURFACE_ID);
                const Sampler& null_sampler = res_cache.GetSampler(VideoCore::NULL_SURFACE_ID);
                update_queue.AddImageSampler(texture_set, texture_index, 0,
                                             null_surface.ImageView(), null_sampler.Handle());
                break;
            }
            }
            continue;
        }

        // Handle special tex0 configurations
        if (texture_index == 0) {
            switch (texture.config.type.Value()) {
            case TextureType::Shadow2D: {
                Surface& surface = res_cache.GetTextureSurface(texture);
                Sampler& sampler = res_cache.GetSampler(texture.config);
                surface.flags |= VideoCore::SurfaceFlagBits::ShadowSource;
                update_queue.AddImageSampler(texture_set, texture_index, 0, surface.StorageView(),
                                             sampler.Handle());
                continue;
            }
            case TextureType::ShadowCube: {
                BindShadowCube(texture, texture_set);
                continue;
            }
            case TextureType::TextureCube: {
                BindTextureCube(texture, texture_set);
                continue;
            }
            default:
                break;
            }
        }

        // Bind the texture provided by the rasterizer cache
        Surface& surface = res_cache.GetTextureSurface(texture);
        std::optional<Pica::TexturingRegs::TextureConfig::TextureFilter> filter;
#ifdef ENABLE_MM3D_PRESENTATION
        auto* corner = res_cache.GetOcarinaVignette(texture, texture_index, pica.vs_setup);
        filter = corner ? Pica::TexturingRegs::TextureConfig::Linear :
                          res_cache.GetHudFilter(surface, texture, texture_index, pica.vs_setup, &minigame_lettering_atlas);
        if (texture_index == 0 && filter) hud_sampling_override = int(*filter);
#endif
        Sampler& sampler = res_cache.GetSampler(texture.config, filter);
        const vk::ImageView color_view = framebuffer->ImageView(SurfaceType::Color);
        const bool is_feedback_loop = color_view == surface.FramebufferView();
        vk::ImageView texture_view =
            is_feedback_loop ? surface.CopyImageView() : surface.ImageView();
#ifdef ENABLE_MM3D_PRESENTATION
        if (surface.GetResScale() > 1 &&
            !surface.IsCustom() && texture.config.type == TextureType::Texture2D &&
            MM3D::BloomSampling::Matches({pica.vs_setup.GetProgramCodeHash(),
                pica.vs_setup.GetSwizzleDataHash(), unsigned(regs.pipeline.num_vertices),
                texture.config.width, texture.config.height, unsigned(texture.format),
                u32(regs.rasterizer.viewport_size_x), u32(regs.rasterizer.viewport_size_y),
                regs.framebuffer.output_merger.alphablend_enable != 0, is_feedback_loop})) {
            const auto native_view = surface.NativeSampleView();
            if (native_view != texture_view) {
                texture_view = native_view;
                MM3D::BloomSampling::bindings.fetch_add(1);
            }
        }
#endif
#ifdef ENABLE_MM3D_PRESENTATION
        if(MM3D::PauseCapture::enabled.load()&&!is_feedback_loop&&texture.config.width==512&&
           texture.config.height==256&&texture.format==Pica::TexturingRegs::TextureFormat::RGB565&&
           texture.config.type==TextureType::Texture2D) {
            for(unsigned eye=0;eye<2;++eye) {
                if(!pause_textures[eye]||pause_textures[eye]!=texture.config.GetPhysicalAddress())continue;
                const auto& image=pause_world_bound?pause_world_image:(pause_images[eye]?pause_images[eye]:pause_images[0]);
                if(image){texture_view=image->ImageView();pause_draw[texture_index]=int(pause_orientation[eye]);}
                break;
            }
        }
        if(photo_active && photo_ready && MM3D::Widescreen::Active() && !is_feedback_loop && texture.config.width==512 && texture.config.height==256 &&
           texture.format==Pica::TexturingRegs::TextureFormat::RGB565 && texture.config.type==TextureType::Texture2D) {
            for(unsigned eye=0;eye<2;++eye) {
                if(!photo_textures[eye] || photo_textures[eye]!=texture.config.GetPhysicalAddress())continue;
                const auto& image=photo_images[eye]?photo_images[eye]:photo_images[0];
                if(image){texture_view=image->ImageView();pause_draw[texture_index]=int(photo_orientation[eye])+2;}
                break;
            }
        }

#endif
#ifdef ENABLE_MM3D_PRESENTATION
        const auto texture_key = MM3D::Textures::Key(texture.config.GetPhysicalAddress(),
            texture.config.width, texture.config.height, unsigned(texture.format));
#ifndef ENABLE_MM3D_GAME_FOLDER
#if !defined(__ANDROID__)
        // Identify the guest HUD independently of HD text settings. Sample its active
        // color image so compressed custom packs follow the same path as native art.
        if (const unsigned request = MM3D::Textures::sun_request.load(std::memory_order_relaxed);
            request && texture_index == 0 && !is_feedback_loop && texture.config.width == 512 &&
            texture.config.height == 256 && texture.format == Pica::TexturingRegs::TextureFormat::ETC1A4 &&
            surface.addr == texture.config.GetPhysicalAddress() && surface.width == 512 && surface.height == 256 &&
            surface.pixel_format == VideoCore::PixelFormat::ETC1A4) {
            namespace Counter = MM3D::CounterFont;
            const int page = res_cache.IdentifyHudMapOrPhoto(surface);
            if (page >= Counter::HudClockFirst && page < Counter::WorldMapFirst)
                Vulkan::CaptureSunPreview(instance, scheduler, runtime, surface, request);
        }
#endif
        // Unlike content identities, this session-only probe follows animated buffers.
        // Include feedback reads; skip their consumer draw without modifying the image.
        if (MM3D::Textures::hide_by_address.load() && MM3D::Textures::Matches(texture_key))
            MM3D::Textures::hide_current_draw = true;
#endif
        const u32 match_width = texture.config.width;
        const u32 match_height = texture.config.height;
        if (!MM3D::ItemCursorArt::available.load(std::memory_order_relaxed) &&
            match_width==MM3D::ItemCursorArt::SheetWidth && match_height==MM3D::ItemCursorArt::SheetHeight &&
            texture.format==Pica::TexturingRegs::TextureFormat::RGBA4 && !is_feedback_loop &&
            MM3D::NativeMenuRate::scene.load()==MM3D::NativeMenuRate::Scene::FileSelect) {
            const auto ref=memory.GetPhysicalRef(texture.config.GetPhysicalAddress());
            const auto size=match_width*match_height*2;
            if(ref && ref.GetSize()>=size) MM3D::ItemCursorArt::Observe(ref.GetReadBytes<u8>(size));
        }
        if (!is_feedback_loop && !surface.IsCustom() &&
            (MM3D::Minimap::Candidate(match_width,match_height) || MM3D::Textures::WantsDetail(texture_key) || MM3D::Profiles::Candidate(match_width, match_height, unsigned(texture.format)) ||
             MM3D::Notebook::ExclusionCandidate(match_width, match_height, unsigned(texture.format)))) {
            const u64 size = u64(match_width) * match_height * surface.GetFormatBpp() / 8;
            if (match_width % 8 == 0 && match_height % 8 == 0 && size > 0 && size <= 4 * 1024 * 1024) {
                if (surface.mm3d_hash_tick != surface.ModificationTick() ||
                    surface.mm3d_hash_key != texture_key) {
                    renderpass_cache.EndRendering();
                    MM3D::InterpolationPerformance::ReadbackScope readback{
                        "presentation texture identity",texture.config.GetPhysicalAddress(),size};
                    res_cache.FlushRegion(texture.config.GetPhysicalAddress(), static_cast<u32>(size));
                    scheduler.Finish();
                    const auto ref = memory.GetPhysicalRef(texture.config.GetPhysicalAddress());
                    surface.mm3d_hash = ref && ref.GetSize() >= size
                        ? MM3D::Textures::ContentHash(ref.GetReadBytes<u8>(size)) : std::string{};
                    surface.mm3d_hash_tick = surface.ModificationTick();
                    surface.mm3d_hash_key = texture_key;
                }
                const auto map_viewport=regs.rasterizer.GetViewportRect();
                if(MM3D::Minimap::Candidate(match_width,match_height) &&
                   map_viewport.GetWidth()==240 && map_viewport.GetHeight()==320 &&
                   surface.mm3d_hash==MM3D::Minimap::RadarHash) {
                    MM3D::Minimap::marker_draw=true;
                    MM3D::Minimap::marker_seen=true;
                }
                const auto context = fmt::format(
                    "unit={} shader={:016x} swizzle={:016x} vertices={} blend={} viewport_raw={},{}",
                    texture_index, pica.vs_setup.GetProgramCodeHash(), pica.vs_setup.GetSwizzleDataHash(),
                    regs.pipeline.num_vertices, unsigned(regs.framebuffer.output_merger.alphablend_enable),
                    u32(regs.rasterizer.viewport_size_x), u32(regs.rasterizer.viewport_size_y));
                const MM3D::Profiles::Rule identity{match_width,match_height,unsigned(texture.format),surface.mm3d_hash,context};
                MM3D::Profiles::Observe(texture_key,identity);
                std::array<float,7> fade_alpha{};
                const auto fade_stages=regs.texturing.GetTevStages();
                for(size_t stage=0;stage<fade_stages.size();++stage)
                    fade_alpha[stage]=float(fade_stages[stage].const_a.Value())/255.f;
                fade_alpha[6]=float((regs.framebuffer.output_merger.blend_const.raw>>24)&255)/255.f;
                MM3D::Profiles::ObserveFade(identity,fade_alpha);
                panel_excluded |= MM3D::Notebook::Excluded(identity);
                panel_draw_identities.push_back(identity);
                if(!surface.mm3d_hash.empty() && MM3D::Textures::WantsDetail(texture_key,surface.mm3d_hash)) {
                    renderpass_cache.EndRendering();
                    MM3D::Textures::Capture(instance,scheduler,surface.Image(Type::Base),
                        instance.GetTraits(surface.pixel_format).native,surface.GetWidth(),surface.GetHeight(),
                        texture_key,vk::ImageLayout::eGeneral,true);
                }
                MM3D::Textures::hide_current_draw |= MM3D::Profiles::Hidden(identity);
                for (const auto& match : MM3D::Profiles::Match(identity))
                    if (std::none_of(mm3d_draw_profiles.begin(),mm3d_draw_profiles.end(),
                        [&](const auto& p){return p.id==match.id;})) {
                        mm3d_draw_profiles.push_back(match);
                        if (match.presentation) MM3D::prompt_matches.fetch_add(1);
                    }
            }
        }
        if (MM3D::Textures::RecordingKey(texture_key)) {
            std::span<const u8> bytes;
            const u32 width = texture.config.width;
            const u32 height = texture.config.height;
            const u64 size = u64(width) * height * surface.GetFormatBpp() / 8;
            if (MM3D::Textures::NeedsRecordingHash(texture_key) && !is_feedback_loop &&
                width % 8 == 0 && height % 8 == 0 && size > 0 && size <= 4 * 1024 * 1024) {
                MM3D::InterpolationPerformance::ReadbackScope readback{
                    "diagnostic texture recording",texture.config.GetPhysicalAddress(),size};
                // Read current guest encoded bytes, not a scaled/replaced GPU thumbnail.
                renderpass_cache.EndRendering();
                res_cache.FlushRegion(texture.config.GetPhysicalAddress(), static_cast<u32>(size));
                scheduler.Finish();
                const auto ref = memory.GetPhysicalRef(texture.config.GetPhysicalAddress());
                if (ref && ref.GetSize() >= size) bytes = ref.GetReadBytes<u8>(size);
            }
            const auto& fb = regs.framebuffer.framebuffer;
            MM3D::Textures::RecordBinding(texture_key, bytes, fmt::format(
                "size={}x{} format={} unit={} shader={:016x} swizzle={:016x} vertices={} "
                "target={:08x} depth={:08x} blend={} viewport_raw={},{} feedback={} "
                "surface={}x{} scale={} address_hide={}",
                width, height, unsigned(texture.format), texture_index,
                pica.vs_setup.GetProgramCodeHash(), pica.vs_setup.GetSwizzleDataHash(),
                regs.pipeline.num_vertices, fb.GetColorBufferPhysicalAddress(), fb.GetDepthBufferPhysicalAddress(),
                unsigned(regs.framebuffer.output_merger.alphablend_enable),
                u32(regs.rasterizer.viewport_size_x), u32(regs.rasterizer.viewport_size_y), is_feedback_loop,
                surface.GetWidth(), surface.GetHeight(), surface.GetResScale(),
                MM3D::Textures::hide_by_address.load() && MM3D::Textures::Matches(texture_key)));
        }
        if (!is_feedback_loop && surface.Aspect() == vk::ImageAspectFlagBits::eColor &&
            MM3D::Textures::Wants(texture_key)) {
            renderpass_cache.EndRendering();
            MM3D::Textures::Capture(instance, scheduler, surface.Image(Type::Base),
                instance.GetTraits(surface.pixel_format).native,
                surface.GetWidth(), surface.GetHeight(), texture_key);
        }
#endif
#ifdef ENABLE_MM3D_PRESENTATION
        if (!is_feedback_loop) {
            if (corner)
                texture_view = corner->ImageView();
            else if (auto* font = res_cache.GetHDFontSurface(surface, texture, texture_index, pica.vs_setup, filter))
                texture_view = font->ImageView();
        }
#endif
#ifdef ENABLE_MM3D_PRESENTATION
        namespace Popup = MM3D::NotebookPopups;
        if (Popup::enabled && !is_feedback_loop && texture_index == 0 &&
            MM3D::MessageInterpolation::Candidate(
                pica.vs_setup.GetProgramCodeHash(), pica.vs_setup.GetSwizzleDataHash(),
                unsigned(regs.pipeline.num_vertices), pica.vs_setup.uniforms.f[10].w.ToFloat32(),
                true)) {
            Popup::Plate bg;
            {
                std::scoped_lock guard(Popup::lock);
                bg = Popup::active;
            }
            const auto frame = MM3D::guest_frames.load();
            if (bg.pane.source[0] && frame >= bg.frame && frame - bg.frame <= 1) {
                MM3D::MessageInterpolation::Values u{};
                for (unsigned r : {10u, 11u, 12u, 13u, 94u, 95u})
                    for (unsigned c = 0; c < 4; c++)
                        u[r][c] = pica.vs_setup.uniforms.f[r][c].ToFloat32();
                if (Popup::Fits(bg, u, frame,
                                MM3D::LinkPoseCapture::interpolation_generation.load()) &&
                    u[10][2] == 94 && u[94][3] == 1 && u[95][2] == .25f && u[95][1] == 0) {
                    const auto paper = Popup::GetPaper(Settings::values.custom_textures.GetValue());
                    auto& page = notebook_pages[paper ? 1 : 0];
                    if (!page) {
                        VideoCore::SurfaceParams params{};
                        params.width = params.stride = 1024;
                        params.height = 1024;
                        params.pixel_format = VideoCore::PixelFormat::IA4;
                        params.UpdateParams();
                        const auto info = Pica::Texture::TextureInfo::FromPicaRegister(
                            texture.config, texture.format);
                        const auto ref = memory.GetPhysicalRef(texture.config.GetPhysicalAddress());
                        const u32 bytes = info.stride * (info.height / 8);
                        if (ref && info.width >= 8 && info.height >= 8 && info.width <= 2048 &&
                            info.height <= 2048 && !(info.width % 8) && !(info.height % 8) &&
                            bytes && ref.GetSize() >= bytes) {
                            const auto raw = ref.GetReadBytes<u8>(bytes);
                            // The normal message occupies the top quarter of the atlas.
                            const auto center = Pica::Texture::LookupTexture(
                                raw.data(), info.width / 2, info.height / 8, info)[3];
                            const u32 size = params.width * params.height * 4;
                            auto staging = runtime.FindStaging(size, true);
                            std::fill_n(staging.mapped.data(), size, 0);
                            for (unsigned y = 0; y < 256; y++) {
                                auto* dst = staging.mapped.data() + (1023 - y) * 4096;
                                for (unsigned x = 0; x < 1024; x++, dst += 4) {
                                    auto alpha = Pica::Texture::LookupTexture(
                                        raw.data(), x * info.width / 1024, y * info.height / 1024,
                                        info)[3];
                                    const auto mask = Popup::PaperAlpha(alpha, center);
                                    const auto ink = paper ? paper->Color(x, y, mask)
                                                           : Popup::Ink((y + .5f) / 256, mask);
                                    std::copy(ink.begin(), ink.end(), dst);
                                }
                            }
                            page = std::make_unique<Surface>(runtime, params);
                            page->Upload({staging.offset, size, params.GetRect(), 0}, staging);
                        }
                    }
                    if (page)
                        texture_view = page->ImageView();
                }
            }
        }
#endif
        update_queue.AddImageSampler(texture_set, texture_index, 0, texture_view, sampler.Handle());
    }
}

void RasterizerVulkan::SyncUtilityTextures(const Framebuffer* framebuffer) {
    const bool shadow_writing = regs.framebuffer.IsShadowRendering();
    const bool shadow_reading = regs.lighting.config0.enable_shadow;
    const auto utility_set = pipeline_cache.Acquire(DescriptorHeapType::Utility);

    // Reading and writing are mutually exclusive
    assert(!(shadow_writing && shadow_reading));

    if (shadow_writing) {
        update_queue.AddStorageImage(utility_set, 0, framebuffer->ImageView(SurfaceType::Color));
    } else if (shadow_reading) {
        const u32 shadow_texture_unit = regs.lighting.config0.shadow_selector.Value();
        const auto shadow_texture = regs.texturing.GetTextures()[shadow_texture_unit];
        Surface& shadow_surface = res_cache.GetTextureSurface(shadow_texture);
        update_queue.AddStorageImage(utility_set, 0, shadow_surface.StorageView());
    } else {
        Surface& null_surface = res_cache.GetSurface(VideoCore::NULL_SURFACE_ID);
        update_queue.AddStorageImage(utility_set, 0, null_surface.StorageView());
    }
}

void RasterizerVulkan::BindShadowCube(const Pica::TexturingRegs::FullTextureConfig& texture,
                                      vk::DescriptorSet texture_set) {
    using CubeFace = Pica::TexturingRegs::CubeFace;
    auto info = Pica::Texture::TextureInfo::FromPicaRegister(texture.config, texture.format);
    constexpr std::array faces = {
        CubeFace::PositiveX, CubeFace::NegativeX, CubeFace::PositiveY,
        CubeFace::NegativeY, CubeFace::PositiveZ, CubeFace::NegativeZ,
    };

    Sampler& sampler = res_cache.GetSampler(texture.config);

    for (CubeFace face : faces) {
        const u32 binding = static_cast<u32>(face);
        info.physical_address = regs.texturing.GetCubePhysicalAddress(face);

        const VideoCore::SurfaceId surface_id = res_cache.GetTextureSurface(info);
        Surface& surface = res_cache.GetSurface(surface_id);
        surface.flags |= VideoCore::SurfaceFlagBits::ShadowSource;
        update_queue.AddImageSampler(texture_set, 0, binding, surface.StorageView(),
                                     sampler.Handle());
    }
}

void RasterizerVulkan::BindTextureCube(const Pica::TexturingRegs::FullTextureConfig& texture,
                                       vk::DescriptorSet texture_set) {
    using CubeFace = Pica::TexturingRegs::CubeFace;
    const VideoCore::TextureCubeConfig config = {
        .px = regs.texturing.GetCubePhysicalAddress(CubeFace::PositiveX),
        .nx = regs.texturing.GetCubePhysicalAddress(CubeFace::NegativeX),
        .py = regs.texturing.GetCubePhysicalAddress(CubeFace::PositiveY),
        .ny = regs.texturing.GetCubePhysicalAddress(CubeFace::NegativeY),
        .pz = regs.texturing.GetCubePhysicalAddress(CubeFace::PositiveZ),
        .nz = regs.texturing.GetCubePhysicalAddress(CubeFace::NegativeZ),
        .width = texture.config.width,
        .levels = texture.config.lod.max_level + 1,
        .format = texture.format,
    };

    Surface& surface = res_cache.GetTextureCube(config);
    Sampler& sampler = res_cache.GetSampler(texture.config);
    update_queue.AddImageSampler(texture_set, 0, 0, surface.ImageView(), sampler.Handle());
}

#ifdef ENABLE_MM3D_PRESENTATION
void RasterizerVulkan::EndGuestFrame() {
    if (!visibility_depth_refresh_enabled) return;
    if (!visibility_depth || !visibility_depth->SourceAddress()) return;
    if (!visibility_depth_enabled || !MM3D::CameraMidpoint::ReplayEnabled()) {
        ResetVisibilityDepth();
        return;
    }
    MM3D::InterpolationPerformance::Scope timing{
        MM3D::InterpolationPerformance::Part::VisibilityRefresh};
    struct GuestMemory {
        Memory::MemorySystem& memory;
        std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
    } guest{memory};
    const auto context = MM3D::VisibilityDepth::LiveContext(
        guest, MM3D::guest_frames.load(), MM3D::CameraMidpoint::generation.load());
    if (!context || !MM3D::VisibilityDepth::CodeMatches(guest)) {
        ResetVisibilityDepth();
        return;
    }
    // Inspect only the existing GPU-owned source. Never load/create a surface,
    // clean guest memory, or retain a raw surface pointer between guest frames.
    auto* surface = res_cache.GetDirtySurface(*visibility_depth->SourceAddress(), 4);
    if (!surface) return;
    visibility_depth->Refresh(runtime, *surface, *context, MM3D::InterpolationPerformance::Now());
}

std::optional<u32> RasterizerVulkan::ReadVisibilityDepth(u32 address, const MM3D::VisibilityDepth::Context& context) {
    if (!visibility_depth_enabled || !MM3D::CameraMidpoint::ReplayEnabled()) {
        ResetVisibilityDepth();
        return {};
    }
    auto* surface = res_cache.GetDirtySurface(address, 4);
    if (!surface) { // Clean/CPU-owned memory uses the exact ordinary read.
        MM3D::InterpolationPerformance::RecordVisibilityEvent(
            MM3D::InterpolationPerformance::VisibilityEvent::CleanMemory);
        return {};
    }
    if (!visibility_depth) visibility_depth = std::make_unique<VisibilityDepthCache>(instance, scheduler);
    return visibility_depth->Read(runtime, *surface, address, context, MM3D::InterpolationPerformance::Now());
}
void RasterizerVulkan::ResetVisibilityDepth() {
    if (visibility_depth) visibility_depth->Reset();
}
void RasterizerVulkan::RequestPauseWorld(u64 frame) {
    pause_world_frame.reset();
    pause_world_address=0;
    pause_world_queued=false;
    if(Settings::values.render_3d.GetValue()==Settings::StereoRenderOption::Off)
        pause_world_frame=frame;
}

void RasterizerVulkan::QueuePauseWorld(Surface& source,const Common::Rectangle<u32>& region) {
    const u32 scale=source.GetResScale();
    if(!scale || source.pixel_format!=VideoCore::PixelFormat::RGBA8 || source.IsCustom() ||
       !instance.GetTraits(source.pixel_format).blit_support || region.GetHeight()!=400*scale ||
       (region.GetWidth()!=240*scale && region.GetWidth()!=480*scale))return;
    scheduler.GetMasterSemaphore()->Refresh();
    if(pause_world_tick && !scheduler.IsFree(pause_world_tick))return;
    constexpr u32 size=240*400*4;
    if(!pause_world_buffer) {
        const VkBufferCreateInfo info{.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=size,
                                      .usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT};
        const VmaAllocationCreateInfo alloc{
            .flags=VMA_ALLOCATION_CREATE_MAPPED_BIT|VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT,
            .usage=VMA_MEMORY_USAGE_AUTO_PREFER_HOST};
        VmaAllocationInfo mapped{};
        if(vmaCreateBuffer(instance.GetAllocator(),&info,&alloc,&pause_world_buffer,
                           &pause_world_allocation,&mapped)!=VK_SUCCESS)return;
        pause_world_pixels=static_cast<const u8*>(mapped.pMappedData);
    }
    if(!pause_world_image || pause_world_image->GetResScale()!=scale) {
        if(pause_world_image)runtime.Finish(); // A previous menu may still sample it.
        VideoCore::SurfaceParams params;
        params.width=params.stride=240;params.height=400;
        params.pixel_format=source.pixel_format;params.res_scale=scale;params.UpdateParams();
        pause_world_image=std::make_unique<Surface>(runtime,params);
    }
    // Match the display transfer's vertical flip and horizontal downsample.
    // Keep the full scaled image for the GPU and read only a native-sized copy for the guest.
    auto dest=pause_world_image->GetScaledRect();
    std::swap(dest.top,dest.bottom);
    if(!runtime.BlitTextures(source,*pause_world_image,{.src_rect=region,.dst_rect=dest}))return;
    pause_world_image->QueueColorDownload({.buffer_size=size,.texture_rect=pause_world_image->GetRect()},
                                         pause_world_buffer);
    pause_world_tick=scheduler.CurrentTick();
    pause_world_queued=true;
    scheduler.Flush();
}

bool RasterizerVulkan::TakePauseWorld(u64 frame,MM3D::PauseCapture::Display& display) {
    if(pause_world_frame!=frame || !pause_world_queued)return false;
    pause_world_frame.reset();
    scheduler.GetMasterSemaphore()->Refresh();
    if(!scheduler.IsFree(pause_world_tick) ||
       vmaInvalidateAllocation(instance.GetAllocator(),pause_world_allocation,0,VK_WHOLE_SIZE)!=VK_SUCCESS)
        return false;
    for(size_t i=0;i<display.size()/3;++i) {
        display[3*i]=pause_world_pixels[4*i+2];
        display[3*i+1]=pause_world_pixels[4*i+1];
        display[3*i+2]=pause_world_pixels[4*i];
    }
    ResetPause();
    const auto scale=pause_world_image->GetResScale();
    pause_world_bound=true;
    if(scale>1 && MM3D::PauseCapture::enabled.load())MM3D::PauseCapture::captured_scale=scale;
    return true;
}

void RasterizerVulkan::ResetPause() {
    pause_world_frame.reset();pause_world_queued=false;pause_world_bound=false;
    pause_textures={};pause_orientation={};pause_draw={};
    MM3D::PauseCapture::captured_scale=0;MM3D::PauseCapture::bound_textures=0;
}
void RasterizerVulkan::CapturePause(u32 address,unsigned eye) {
    if(eye>1)return;
    if(eye==0) {
        ResetPause();
        // Retire the previous frozen images only after all queued draws finish.
        runtime.Finish();pause_images={};
    }
    VideoCore::SurfaceParams params;
    params.addr=address;params.width=params.stride=240;params.height=400;
    params.pixel_format=VideoCore::PixelFormat::RGB8;params.is_tiled=false;params.UpdateParams();
    const auto [id,rect]=res_cache.GetSurfaceSubRect(params,VideoCore::ScaleMatch::Ignore,true);
    if(!id)return;
    Surface& source=res_cache.GetSurface(id);
    const auto scale=source.GetResScale();
    if(scale<=1||source.IsCustom()||rect.GetWidth()!=240*scale||rect.GetHeight()!=400*scale)return;
    params.addr=0;params.res_scale=scale;params.UpdateParams();
    auto image=std::make_unique<Surface>(runtime,params);
    const VideoCore::TextureCopy copy{
        .src_level=source.LevelOf(address),.dst_level=0,
        .src_offset={rect.left,rect.bottom},.dst_offset={0,0},
        .extent={240*scale,400*scale},
    };
    if(!runtime.CopyTextures(source,*image,copy)){runtime.Finish();return;}
    pause_images[eye]=std::move(image);MM3D::PauseCapture::captured_scale=scale;
}
void RasterizerVulkan::BindPause(u32 texture,unsigned eye,const MM3D::PauseCapture::Probes& probes) {
    if(eye>1 || (pause_world_bound?pause_world_image->GetResScale()<=1:!(pause_images[eye]||pause_images[0])))return;
    const auto data=memory.GetPhysicalRef(texture);
    if(!data||data.GetSize()<0x40000)return;
    const auto bytes=data.GetReadBytes<u8>(0x40000);
    const auto orientation=MM3D::PauseCapture::Orientation([&](u32 off)->std::optional<u32>{
        return u32(bytes[off])|(u32(bytes[off+1])<<8);
    },probes);
    if(!orientation)return;
    pause_textures[eye]=texture;pause_orientation[eye]=orientation;
    MM3D::PauseCapture::bound_textures=unsigned(pause_textures[0]!=0)+unsigned(pause_textures[1]!=0);
}
#endif

void RasterizerVulkan::FlushAll() {
#ifdef ENABLE_MM3D_PRESENTATION
    ResetVisibilityDepth();
    MM3D::InterpolationPerformance::ReadbackScope readback{"flush all"};
#endif
    res_cache.FlushAll();
}

void RasterizerVulkan::FlushRegion(PAddr addr, u32 size) {
#ifdef ENABLE_MM3D_PRESENTATION
    MM3D::InterpolationPerformance::ReadbackScope readback{"external memory read",addr,size};
#endif
    res_cache.FlushRegion(addr, size);
}

void RasterizerVulkan::InvalidateRegion(PAddr addr, u32 size) {
#ifdef ENABLE_MM3D_PRESENTATION
    midpoint_scene_copies.InvalidatePadded(addr,u64(addr)+size);
    midpoint_color_clears.Invalidate(addr,u64(addr)+size);
    if (visibility_depth) visibility_depth->Invalidate(addr, size);
    MM3D::InterpolationPerformance::ReadbackScope readback{"memory invalidation",addr,size};
#endif
    res_cache.InvalidateRegion(addr, size);
}

void RasterizerVulkan::FlushAndInvalidateRegion(PAddr addr, u32 size) {
#ifdef ENABLE_MM3D_PRESENTATION
    midpoint_scene_copies.InvalidatePadded(addr,u64(addr)+size);
    midpoint_color_clears.Invalidate(addr,u64(addr)+size);
    if (visibility_depth) visibility_depth->Invalidate(addr, size);
    MM3D::InterpolationPerformance::ReadbackScope readback{"external memory read/write",addr,size};
#endif
    res_cache.FlushRegion(addr, size);
    res_cache.InvalidateRegion(addr, size);
}

void RasterizerVulkan::ClearAll(bool flush) {
#ifdef ENABLE_MM3D_PRESENTATION
    midpoint_scene_copies={};
    effects_scene={};
    midpoint_color_clears.Reset();
    ResetVisibilityDepth();
    ResetPause();DiscardPhoto();
    midpoint_history.Reset();world_map_history.Reset();glare_cpu_history={};world_glare_history={};dungeon_map_history.Reset();forest_particle_history.Reset();snow_history.Reset();fire_impact_history.Reset();leaf_particle_history.Reset();moth_history.Reset();message_history.Reset();message_glyphs={};message_override.reset();item_slide_history.Reset();item_slide_override.reset();file_select_history.Reset();file_select_override.reset();inventory_history.Reset();banner_history.Reset();magic_meter_history.Reset();heart_history.Reset();countdown_history.Reset();perfect_history.Reset();lens_history.Reset();letterbox_history.Reset();iris_history={};inventory_override.reset();torch_history.Reset();water_particle_history.Reset();water_model_history.Reset();moving_effect_history.Reset();mirror_projection_history.Reset();splash_cpu_history.Reset();burst_particle_history.Reset();spark_history.Reset();firework_history.Reset();chest_particle_history.Reset();sword_trail_history.Reset();shockwave_history.Reset();bubble_history.Reset();ice_particle_history.Reset();link_history.Reset();song_history.Reset();fire_effect_history.Reset();garo_flame_history.Reset();song_overrides.reset();fire_effect_overrides.reset();link_frame.reset();link_overrides={};
    midpoint_scene_clear.Reset();
    midpoint_target_frame.reset();midpoint_world_frame.reset();midpoint_opaque_world_frame.reset();midpoint_stencil_frame.reset();midpoint_fade_frame.reset();midpoint_title_depth_frame.reset();
    for(const auto id : {"@camera_midpoint","@camera_midpoint_fade","@camera_midpoint_hud"})
        if(const auto it=prompt_layers.find(id);it!=prompt_layers.end())it->second->NextFrame();
#endif
    res_cache.ClearAll(flush);
}

bool RasterizerVulkan::AccelerateDisplayTransfer(const Pica::DisplayTransferConfig& config) {
#ifdef ENABLE_MM3D_PRESENTATION
    if(pause_world_frame && !pause_world_queued && config.GetPhysicalInputAddress()==pause_world_address &&
       *pause_world_frame==MM3D::guest_frames.load() && config.output_height==400 &&
       (config.output_width==240 || config.output_width==480)) {
        if(auto* surface=res_cache.GetDirtySurface(pause_world_address,4);surface && surface->addr==pause_world_address)
            QueuePauseWorld(*surface,pause_world_region);
    }
#endif
    const bool result=res_cache.AccelerateDisplayTransfer(config);
#ifdef ENABLE_MM3D_PRESENTATION
    if(MM3D::ScreenShrink::native_normalized.load() &&
       MM3D::ScreenShrink::presentation_scale.load()<1.f) {
        const auto now=MM3D::InputLatency::Now();
        auto& stamp=midpoint_transfer_logged[0];
        if(now-stamp>=1000000) {
            stamp=now;
            LOG_INFO(Render_Vulkan,"Interpolation shrink DisplayTransfer: success={} input={:08x} output={:08x} frame={} source_frame={} source={:08x}",
                result,config.GetPhysicalInputAddress(),config.GetPhysicalOutputAddress(),
                MM3D::guest_frames.load(),midpoint_scene_copies.frame,midpoint_scene_copies.addresses[0]);
        }
    }
    midpoint_scene_copies.Transfer(MM3D::guest_frames.load(),
        result?config.GetPhysicalInputAddress():0,config.GetPhysicalOutputAddress());
#endif
    return result;
}

bool RasterizerVulkan::AccelerateTextureCopy(const Pica::DisplayTransferConfig& config) {
    const bool result=res_cache.AccelerateTextureCopy(config);
#ifdef ENABLE_MM3D_PRESENTATION
    if(MM3D::ScreenShrink::native_normalized.load() &&
       MM3D::ScreenShrink::presentation_scale.load()<1.f) {
        const auto now=MM3D::InputLatency::Now();
        auto& stamp=midpoint_transfer_logged[1];
        if(now-stamp>=1000000) {
            stamp=now;
            LOG_INFO(Render_Vulkan,"Interpolation shrink TextureCopy: success={} input={:08x} output={:08x} frame={} source_frame={} source={:08x} size={} input_width={} input_gap={} output_width={} output_gap={}",
                result,config.GetPhysicalInputAddress(),config.GetPhysicalOutputAddress(),
                MM3D::guest_frames.load(),midpoint_scene_copies.frame,midpoint_scene_copies.addresses[0],
                config.texture_copy.size&~15U,u32(config.texture_copy.input_width)*16,
                u32(config.texture_copy.input_gap)*16,u32(config.texture_copy.output_width)*16,
                u32(config.texture_copy.output_gap)*16);
        }
    }
    midpoint_scene_copies.TextureTransfer(MM3D::guest_frames.load(),
        config.GetPhysicalInputAddress(),config.GetPhysicalOutputAddress(),
        config.texture_copy.size&~15U,config.texture_copy.input_width*16,
        config.texture_copy.input_gap*16,config.texture_copy.output_width*16,
        config.texture_copy.output_gap*16,result);
#endif
    return result;
}

bool RasterizerVulkan::AccelerateFill(const Pica::MemoryFillConfig& config) {
#ifdef ENABLE_MM3D_PRESENTATION
    midpoint_scene_copies.InvalidatePadded(config.GetStartAddress(),config.GetEndAddress());
    if(MM3D::CameraMidpoint::ReplayEnabled())
        midpoint_color_clears.Observe(MM3D::guest_frames.load(),config.GetStartAddress(),
            config.GetEndAddress(),config.value_32bit,config.fill_32bit?4u:config.fill_24bit?3u:2u);
    MM3D::EffectCapture::ObserveFill({.frame=MM3D::guest_frames.load(),
        .start=config.GetStartAddress(),.end=config.GetEndAddress(),.value=config.value_32bit,
        .bytes=config.fill_32bit?4u:config.fill_24bit?3u:2u});
#endif
    return res_cache.AccelerateFill(config);
}

bool RasterizerVulkan::AccelerateDisplay(const Pica::FramebufferConfig& config,
                                         PAddr framebuffer_addr, u32 pixel_stride,
                                         ScreenInfo& screen_info) {
    if (framebuffer_addr == 0) [[unlikely]] {
        return false;
    }

    VideoCore::SurfaceParams src_params;
    src_params.addr = framebuffer_addr;
    src_params.width = std::min(config.width.Value(), pixel_stride);
    src_params.height = config.height;
    src_params.stride = pixel_stride;
    src_params.is_tiled = false;
    src_params.pixel_format = VideoCore::PixelFormatFromGPUPixelFormat(config.color_format);
    src_params.UpdateParams();

    const auto [src_surface_id, src_rect] =
        res_cache.GetSurfaceSubRect(src_params, VideoCore::ScaleMatch::Ignore, true);

    if (!src_surface_id) {
        return false;
    }

    Surface& src_surface = res_cache.GetSurface(src_surface_id);
    const u32 scaled_width = src_surface.GetScaledWidth();
    const u32 scaled_height = src_surface.GetScaledHeight();

    screen_info.texcoords = Common::Rectangle<f32>(
        (float)src_rect.bottom / (float)scaled_height, (float)src_rect.left / (float)scaled_width,
        (float)src_rect.top / (float)scaled_height, (float)src_rect.right / (float)scaled_width);

    screen_info.image_view = src_surface.ImageView();

    return true;
}

void RasterizerVulkan::MakeSoftwareVertexLayout() {
    constexpr std::array sizes = {4, 4, 2, 2, 2, 1, 4, 3};

    software_layout = VertexLayout{
        .binding_count = 1,
        .attribute_count = 8,
    };

    for (u32 i = 0; i < software_layout.binding_count; i++) {
        VertexBinding& binding = software_layout.bindings[i];
        binding.binding.Assign(i);
        binding.fixed.Assign(0);
        binding.byte_count.Assign(sizeof(HardwareVertex));
    }

    u32 offset = 0;
    for (u32 i = 0; i < 8; i++) {
        VertexAttribute& attribute = software_layout.attributes[i];
        attribute.binding.Assign(0);
        attribute.location.Assign(i);
        attribute.offset.Assign(offset);
        attribute.type.Assign(Pica::PipelineRegs::VertexAttributeFormat::FLOAT);
        attribute.size.Assign(sizes[i]);
        offset += sizes[i] * sizeof(float);
    }
}

void RasterizerVulkan::SyncAndUploadLUTsLF() {
    constexpr std::size_t max_size =
        sizeof(Common::Vec2f) * 256 * Pica::LightingRegs::NumLightingSampler +
        sizeof(Common::Vec2f) * 128; // fog

    if (!pica.lighting.lut_dirty && !pica.fog.lut_dirty) {
        return;
    }

    std::size_t bytes_used = 0;
    auto [buffer, offset, invalidate] = texture_lf_buffer.Map(max_size, sizeof(Common::Vec4f));

    if (invalidate) {
        pica.lighting.lut_dirty = pica.lighting.LutAllDirty;
        pica.fog.lut_dirty = true;
    }

    // Sync the lighting luts
    while (pica.lighting.lut_dirty) {
        u32 index = std::countr_zero(pica.lighting.lut_dirty);
        pica.lighting.lut_dirty &= ~(1 << index);

        Common::Vec2f* new_data = reinterpret_cast<Common::Vec2f*>(buffer + bytes_used);
        const auto& source_lut = pica.lighting.luts[index];
        for (u32 i = 0; i < source_lut.size(); i++) {
            new_data[i] = {source_lut[i].ToFloat(), source_lut[i].DiffToFloat()};
        }
        fs_data.lighting_lut_offset[index / 4][index % 4] =
            static_cast<int>((offset + bytes_used) / sizeof(Common::Vec2f));
        fs_data_dirty = true;
        bytes_used += source_lut.size() * sizeof(Common::Vec2f);
    }

    // Sync the fog lut
    if (pica.fog.lut_dirty) {
        Common::Vec2f* new_data = reinterpret_cast<Common::Vec2f*>(buffer + bytes_used);
        for (u32 i = 0; i < pica.fog.lut.size(); i++) {
            new_data[i] = {pica.fog.lut[i].ToFloat(), pica.fog.lut[i].DiffToFloat()};
        }
        fs_data.fog_lut_offset = static_cast<int>((offset + bytes_used) / sizeof(Common::Vec2f));
        fs_data_dirty = true;
        bytes_used += pica.fog.lut.size() * sizeof(Common::Vec2f);
        pica.fog.lut_dirty = false;
    }

    texture_lf_buffer.Commit(static_cast<u32>(bytes_used));
}

void RasterizerVulkan::SyncAndUploadLUTs() {
    const auto& proctex = pica.proctex;
    constexpr std::size_t max_size =
        sizeof(Common::Vec2f) * 128 * 3 + // proctex: noise + color + alpha
        sizeof(Common::Vec4f) * 256 +     // proctex
        sizeof(Common::Vec4f) * 256;      // proctex diff

    if (!pica.proctex.lut_dirty) {
        return;
    }

    std::size_t bytes_used = 0;
    auto [buffer, offset, invalidate] = texture_buffer.Map(max_size, sizeof(Common::Vec4f));

    if (invalidate) {
        pica.proctex.table_dirty = pica.proctex.TableAllDirty;
    }

    // helper function for SyncProcTexNoiseLUT/ColorMap/AlphaMap
    const auto sync_proctex_value_lut =
        [&](const std::array<Pica::PicaCore::ProcTex::ValueEntry, 128>& lut, int& lut_offset) {
            Common::Vec2f* new_data = reinterpret_cast<Common::Vec2f*>(buffer + bytes_used);
            for (u32 i = 0; i < lut.size(); i++) {
                new_data[i] = {lut[i].ToFloat(), lut[i].DiffToFloat()};
            }
            lut_offset = static_cast<int>((offset + bytes_used) / sizeof(Common::Vec2f));
            fs_data_dirty = true;
            bytes_used += lut.size() * sizeof(Common::Vec2f);
        };

    // Sync the proctex noise lut
    if (pica.proctex.noise_lut_dirty) {
        sync_proctex_value_lut(proctex.noise_table, fs_data.proctex_noise_lut_offset);
    }

    // Sync the proctex color map
    if (pica.proctex.color_map_dirty) {
        sync_proctex_value_lut(proctex.color_map_table, fs_data.proctex_color_map_offset);
    }

    // Sync the proctex alpha map
    if (pica.proctex.alpha_map_dirty) {
        sync_proctex_value_lut(proctex.alpha_map_table, fs_data.proctex_alpha_map_offset);
    }

    // Sync the proctex lut
    if (pica.proctex.lut_dirty) {
        Common::Vec4f* new_data = reinterpret_cast<Common::Vec4f*>(buffer + bytes_used);
        for (u32 i = 0; i < proctex.color_table.size(); i++) {
            new_data[i] = proctex.color_table[i].ToVector() / 255.0f;
        }
        fs_data.proctex_lut_offset =
            static_cast<int>((offset + bytes_used) / sizeof(Common::Vec4f));
        fs_data_dirty = true;
        bytes_used += proctex.color_table.size() * sizeof(Common::Vec4f);
    }

    // Sync the proctex difference lut
    if (pica.proctex.diff_lut_dirty) {
        Common::Vec4f* new_data = reinterpret_cast<Common::Vec4f*>(buffer + bytes_used);
        for (u32 i = 0; i < proctex.color_diff_table.size(); i++) {
            new_data[i] = proctex.color_diff_table[i].ToVector() / 255.0f;
        }
        fs_data.proctex_diff_lut_offset =
            static_cast<int>((offset + bytes_used) / sizeof(Common::Vec4f));
        fs_data_dirty = true;
        bytes_used += proctex.color_diff_table.size() * sizeof(Common::Vec4f);
    }

    pica.proctex.table_dirty = 0;

    texture_buffer.Commit(static_cast<u32>(bytes_used));
}

void RasterizerVulkan::UploadUniforms(bool accelerate_draw) {
    if (pipeline_cache.HybridEnabled() && hybrid_uniforms != pipeline_cache.HybridUniforms()) {
        hybrid_uniforms = pipeline_cache.HybridUniforms();
        fs_data_dirty = true;
    }
    const bool sync_vs_pica = accelerate_draw && (pica.vs_setup.uniforms_dirty
#ifdef ENABLE_MM3D_PRESENTATION
        || midpoint_projection.has_value() || message_override.has_value() || item_slide_override.has_value()
        || file_select_override.has_value() || inventory_override.has_value()
#endif
    );
    if (!sync_vs_pica && !vs_data_dirty && !fs_data_dirty) {
        return;
    }

    const u32 uniform_size =
        uniform_size_aligned_vs_pica + uniform_size_aligned_vs + uniform_size_aligned_fs;
    auto [uniforms, offset, invalidate] =
        uniform_buffer.Map(uniform_size, uniform_buffer_alignment);

    u32 used_bytes = 0;

    if (vs_data_dirty || invalidate) {
        std::memcpy(uniforms + used_bytes, &vs_data, sizeof(vs_data));
        pipeline_cache.UpdateRange(1, offset + used_bytes);
        vs_data_dirty = false;
        used_bytes += uniform_size_aligned_vs;
    }

    if (fs_data_dirty || invalidate) {
#ifdef ENABLE_MM3D_PRESENTATION
        // Patch only the uploaded midpoint copy. Native combiner state remains
        // intact for the original draw and all later HUD/scene submissions.
        if(torch_color_override) {
            auto midpoint_fs=fs_data;
            for(unsigned stage:{1u,2u})for(unsigned channel=0;channel<4;++channel)
                midpoint_fs.const_color[stage][channel]=(*torch_color_override)[channel];
            std::memcpy(uniforms + used_bytes,&midpoint_fs,sizeof(midpoint_fs));
        } else if(moving_effect_colors) {
            auto midpoint_fs=fs_data;
            for(unsigned stage=0;stage<6;++stage)for(unsigned c=0;c<4;++c)
                midpoint_fs.const_color[stage][c]=std::clamp(MM3D::InterpolationRate::Sample(
                    fs_data.const_color[stage][c],(*moving_effect_colors)[stage][c],replay_phase),0.f,1.f);
            std::memcpy(uniforms + used_bytes,&midpoint_fs,sizeof(midpoint_fs));
        } else if(mirror_projection_override) {
            auto midpoint_fs=fs_data;
            midpoint_fs.const_color[2].w=mirror_projection_override->alpha;
            std::memcpy(uniforms + used_bytes,&midpoint_fs,sizeof(midpoint_fs));
        } else if(water_model_alpha_override) {
            auto midpoint_fs=fs_data;
            midpoint_fs.const_color[water_model_alpha_override->first].w=water_model_alpha_override->second;
            std::memcpy(uniforms + used_bytes,&midpoint_fs,sizeof(midpoint_fs));
        } else if(glare_alpha_override) {
            auto midpoint_fs=fs_data;
            midpoint_fs.const_color[1].w=*glare_alpha_override;
            std::memcpy(uniforms + used_bytes,&midpoint_fs,sizeof(midpoint_fs));
        } else if(inventory_override) {
            auto midpoint_fs=fs_data;
            midpoint_fs.const_color[0].w=inventory_override->alpha;
            std::memcpy(uniforms + used_bytes,&midpoint_fs,sizeof(midpoint_fs));
        } else if(file_select_override&&file_select_override->alpha) {
            auto midpoint_fs=fs_data;
            midpoint_fs.const_color[0].w=*file_select_override->alpha;
            std::memcpy(uniforms + used_bytes,&midpoint_fs,sizeof(midpoint_fs));
        } else
#endif
        std::memcpy(uniforms + used_bytes, &fs_data, sizeof(fs_data));
#ifdef ENABLE_MM3D_PRESENTATION
        if(replay_phase!=.5f) {
            auto* sampled=reinterpret_cast<decltype(fs_data)*>(uniforms+used_bytes);
            for(unsigned stage=0;stage<6;++stage)for(unsigned ch=0;ch<4;++ch) {
                auto& v=sampled->const_color[stage][ch];
                v=std::clamp(MM3D::InterpolationRate::Sample(fs_data.const_color[stage][ch],v,replay_phase),0.f,1.f);
            }
        }
        auto atlas=atlas_uniforms;
        if(atlas.info[3]&MM3D::Atlas::PhotoFrameMask)
            for(unsigned i=0;i<4;++i)atlas.hud.shape[0][i]=MM3D::InterpolationRate::Sample(
                atlas.hud.shape[0][i],atlas.hud.shape[1][i],replay_phase);
        if(inventory_override && (atlas.info[3]&8) && inventory_override->rows[94])
            atlas.hud.fill_uv[0][2]=MM3D::InterpolationRate::Sample(
                pica.vs_setup.uniforms.f[94][3].ToFloat32(),atlas.hud.fill_uv[0][2],replay_phase);
        // Only the file-select particle shader reads the trailing second layer.
        std::size_t atlas_bytes=offsetof(MM3D::Atlas::Uniforms,particle_columns);
        if (atlas.info[3]&16) {
            const auto count=std::clamp(int(atlas.secondary_particles.meter[0]),0,int(MM3D::FileParticles::MaxParticles));
            atlas_bytes=offsetof(MM3D::Atlas::Uniforms,secondary_particles)+sizeof(atlas.secondary_particles)-sizeof(atlas.secondary_particles.regions)
                       +count*sizeof(atlas.secondary_particles.regions[0]);
        }
        std::memcpy(uniforms + used_bytes + sizeof(fs_data), &atlas, atlas_bytes);
#endif
        if (pipeline_cache.HybridEnabled())
            std::memcpy(uniforms + used_bytes + Pica::Shader::Hybrid::UniformOffset,
                        &hybrid_uniforms, sizeof(hybrid_uniforms));
        pipeline_cache.UpdateRange(2, offset + used_bytes);
        fs_data_dirty = false;
        used_bytes += uniform_size_aligned_fs;
    }

    if (sync_vs_pica || invalidate) {
        VSPicaUniformData vs_uniforms;
        vs_uniforms.SetFromRegs(pica.vs_setup);
#ifdef ENABLE_MM3D_PRESENTATION
        if(midpoint_projection)for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)
            vs_uniforms.f[i][j]=float((*midpoint_projection)[i][j]);
        if(midpoint_projection && mirror_projection_override)
            for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)
                vs_uniforms.f[14+r][c]=float(mirror_projection_override->projection[r][c]);
        if(midpoint_projection && song_overrides)for(unsigned row=0;row<MM3D::SongEffectInterpolation::Rows.size();++row)
            vs_uniforms.f[MM3D::SongEffectInterpolation::Rows[row]][3]=(*song_overrides)[row][3];
        if(midpoint_projection && fire_effect_overrides)
            for(unsigned row=0;row<MM3D::FireEffectInterpolation::Rows.size();++row)for(unsigned c=0;c<4;++c)
                vs_uniforms.f[MM3D::FireEffectInterpolation::Rows[row]][c]=(*fire_effect_overrides)[row][c];
        if(item_slide_override)for(unsigned q=0;q<item_slide_override->count;++q)
            vs_uniforms.f[11+q*4][0]=item_slide_override->x[q];
        if(file_select_override)for(unsigned q=0;q<file_select_override->count;++q) {
            vs_uniforms.f[11+q*4][0]=file_select_override->x[q];
            vs_uniforms.f[12+q*4][0]=file_select_override->y[q];
            if(file_select_override->rectangles)for(unsigned row=0;row<2;++row)for(unsigned c=0;c<4;++c)
                vs_uniforms.f[11+q*4+row][c]=(*file_select_override->rectangles)[q*2+row][c];
        }
        if(inventory_override)for(unsigned r=0;r<96;++r)if(inventory_override->rows[r])
            for(unsigned c=0;c<4;++c)vs_uniforms.f[r][c]=inventory_override->values[r][c];
        if(message_override)for(unsigned r=0;r<MM3D::MessageInterpolation::Rows.size();++r)
            for(unsigned c=0;c<4;++c)
                vs_uniforms.f[MM3D::MessageInterpolation::Rows[r]][c]=(*message_override)[r][c];
        if(midpoint_projection)for(unsigned bone=0;bone<10;++bone)if(link_overrides[bone])
            for(unsigned i=0;i<12;++i)
                vs_uniforms.f[20+bone*3+i/4][i%4]=float((*link_overrides[bone])[i/4][i%4]);
        if(midpoint_projection && gpu_midpoint_uniforms)
            for(unsigned r=0;r<96;++r)for(unsigned c=0;c<4;++c)
                vs_uniforms.f[r][c]=(*gpu_midpoint_uniforms)[r][c];
        if(replay_phase!=.5f)for(unsigned row=0;row<96;++row)for(unsigned ch=0;ch<4;++ch) {
            auto& v=vs_uniforms.f[row][ch];
            v=MM3D::InterpolationRate::Sample(pica.vs_setup.uniforms.f[row][ch].ToFloat32(),v,replay_phase);
        }
        if(midpoint_projection && shop_previous_offset)
            for(unsigned r=0;r<3;++r)vs_uniforms.f[20+r][3]+=(*shop_previous_offset)[r];
#endif
        std::memcpy(uniforms + used_bytes, &vs_uniforms, sizeof(vs_uniforms));
        pipeline_cache.UpdateRange(0, offset + used_bytes);
        pica.vs_setup.uniforms_dirty = false;
        used_bytes += uniform_size_aligned_vs_pica;
    }

    uniform_buffer.Commit(used_bytes);
}

void RasterizerVulkan::SwitchDiskResources(u64 title_id) {
#ifdef ENABLE_MM3D_PRESENTATION
    effects_scene={};
    midpoint_color_clears.Reset();
    ResetPause();DiscardPhoto();
    midpoint_history.Reset();world_map_history.Reset();glare_cpu_history={};world_glare_history={};dungeon_map_history.Reset();forest_particle_history.Reset();snow_history.Reset();fire_impact_history.Reset();leaf_particle_history.Reset();moth_history.Reset();message_history.Reset();message_glyphs={};message_override.reset();item_slide_history.Reset();item_slide_override.reset();file_select_history.Reset();file_select_override.reset();inventory_history.Reset();banner_history.Reset();magic_meter_history.Reset();heart_history.Reset();countdown_history.Reset();perfect_history.Reset();lens_history.Reset();letterbox_history.Reset();iris_history={};inventory_override.reset();torch_history.Reset();water_particle_history.Reset();water_model_history.Reset();moving_effect_history.Reset();mirror_projection_history.Reset();splash_cpu_history.Reset();burst_particle_history.Reset();spark_history.Reset();firework_history.Reset();chest_particle_history.Reset();sword_trail_history.Reset();shockwave_history.Reset();bubble_history.Reset();ice_particle_history.Reset();link_history.Reset();song_history.Reset();fire_effect_history.Reset();garo_flame_history.Reset();song_overrides.reset();fire_effect_overrides.reset();link_frame.reset();link_overrides={};
    midpoint_target_frame.reset();midpoint_world_frame.reset();midpoint_opaque_world_frame.reset();midpoint_stencil_frame.reset();midpoint_fade_frame.reset();midpoint_title_depth_frame.reset();
    for(const auto id : {"@camera_midpoint","@camera_midpoint_fade","@camera_midpoint_hud"})
        if(const auto it=prompt_layers.find(id);it!=prompt_layers.end())it->second->NextFrame();
#endif
    std::atomic_bool stop_loading = false;

    if (switch_disk_resources_callback) {
        switch_disk_resources_callback(VideoCore::LoadCallbackStage::Prepare, 0, 0, "");
    }

    pipeline_cache.SetAccurateMul(accurate_mul);
    pipeline_cache.SwitchCache(title_id, stop_loading, switch_disk_resources_callback);

    if (switch_disk_resources_callback) {
        switch_disk_resources_callback(VideoCore::LoadCallbackStage::Complete, 0, 0, "");
    }
}

} // namespace Vulkan
