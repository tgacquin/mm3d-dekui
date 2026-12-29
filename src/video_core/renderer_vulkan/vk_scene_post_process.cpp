// SPDX-License-Identifier: GPL-2.0-or-later
#include "video_core/renderer_vulkan/vk_scene_post_process.h"
#include "video_core/host_shaders/full_screen_triangle_vert.h"
#include "video_core/host_shaders/vulkan_bloom_frag.h"
#include "video_core/host_shaders/vulkan_fxaa_frag.h"
#include "video_core/host_shaders/vulkan_sky_bloom_frag.h"
#include "video_core/host_shaders/vulkan_bloom_prefilter_frag.h"
#include "video_core/renderer_vulkan/vk_descriptor_update_queue.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_render_manager.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_shader_util.h"

namespace Vulkan {
namespace {
constexpr vk::Extent2D glow_size{72, 128};
constexpr vk::Extent2D highlight_size{2 * glow_size.width, 2 * glow_size.height};
constexpr vk::Extent2D sky_grid{2 * highlight_size.width, 2 * highlight_size.height};
bool ValidRegion(vk::Extent2D size, vk::Rect2D region) {
    return region.extent.width && region.extent.height && region.offset.x >= 0 && region.offset.y >= 0 &&
           u64(region.offset.x) + region.extent.width <= size.width &&
           u64(region.offset.y) + region.extent.height <= size.height;
}
std::array<float, 8> SkyParameters(vk::Rect2D region, float mode) {
    return {float(region.extent.width), float(region.extent.height), float(region.offset.x),
            float(region.offset.y), mode, float(sky_grid.width), float(sky_grid.height)};
}
constexpr std::array<vk::DescriptorSetLayoutBinding, 3> bindings{{
    {0, vk::DescriptorType::eCombinedImageSampler, 1, vk::ShaderStageFlagBits::eFragment},
    {1, vk::DescriptorType::eCombinedImageSampler, 1, vk::ShaderStageFlagBits::eFragment},
    {2, vk::DescriptorType::eCombinedImageSampler, 1, vk::ShaderStageFlagBits::eFragment}}};
constexpr auto stages = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment;
constexpr auto grade_source = R"(#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 color;
layout(set=0,binding=0) uniform sampler2D scene;
layout(push_constant) uniform Params { vec2 scale; vec2 offset; vec4 grade; };
void main() {
    vec3 rgb = texture(scene, uv).rgb;
    float y = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
    // A piecewise linear luminance curve anchored at black, 20%, 50%, 80% and
    // white. Even opposite slider extremes keep adjacent points in order.
    vec3 delta = grade.xyz * vec3(0.16, 0.40, 0.16);
    float shift = y < 0.2 ? delta.x * (y / 0.2) :
                  y < 0.5 ? mix(delta.x, delta.y, (y - 0.2) / 0.3) :
                  y < 0.8 ? mix(delta.y, delta.z, (y - 0.5) / 0.3) :
                            delta.z * ((1.0 - y) / 0.2);
    rgb *= 1.0 + shift / max(y, 0.0001);
    // Taper the tint near white to keep bright glints neutral.
    rgb *= 1.0 + grade.w * vec3(0.20, -0.035, -0.18) * (1.0 - smoothstep(0.6, 1.0, y));
    color = vec4(rgb, 0.0);
}
)";
constexpr auto composite_source = R"(#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 color;
layout(set=0,binding=0) uniform sampler2D glow;
layout(push_constant) uniform Params { vec2 scale; vec2 offset; float intensity; };
void main() { color = vec4(texture(glow, uv).rgb * intensity, 0.0); }
)";
}
ScenePostProcess::ScenePostProcess(const Instance& instance, Scheduler& s, RenderManager& m, DescriptorUpdateQueue& u)
    : instance(instance), scheduler(s), manager(m), updates(u), device(instance.GetDevice()),
      descriptors(instance, s.GetMasterSemaphore(), bindings, 32), highlights(instance, s, m), glow(instance, s, m), filtered(instance, s, m) {
    const vk::PushConstantRange range{stages, 0, 8 * sizeof(float)};
    layout = device.createPipelineLayoutUnique({.setLayoutCount=1, .pSetLayouts=&descriptors.Layout(),
        .pushConstantRangeCount=1, .pPushConstantRanges=&range});
    vertex = vk::UniqueShaderModule(Compile(HostShaders::FULL_SCREEN_TRIANGLE_VERT, vk::ShaderStageFlagBits::eVertex, device), device);
    nearest = device.createSamplerUnique(vk::SamplerCreateInfo{});
    sampler = device.createSamplerUnique({.magFilter=vk::Filter::eLinear, .minFilter=vk::Filter::eLinear,
        .addressModeU=vk::SamplerAddressMode::eClampToEdge, .addressModeV=vk::SamplerAddressMode::eClampToEdge,
        .addressModeW=vk::SamplerAddressMode::eClampToEdge});
}
vk::Pipeline ScenePostProcess::Pipeline(vk::RenderPass pass, Pass effect) {
    auto& cached = pipelines[{pass, effect}];
    if (cached) return *cached;
    const vk::PipelineVertexInputStateCreateInfo input{};
    const vk::PipelineInputAssemblyStateCreateInfo assembly{.topology=vk::PrimitiveTopology::eTriangleList};
    const vk::PipelineViewportStateCreateInfo viewport{.viewportCount=1,.scissorCount=1};
    const vk::PipelineRasterizationStateCreateInfo raster{.polygonMode=vk::PolygonMode::eFill,.lineWidth=1};
    const vk::PipelineMultisampleStateCreateInfo msaa{.rasterizationSamples=vk::SampleCountFlagBits::e1};
    const vk::PipelineDepthStencilStateCreateInfo depth{};
    const vk::PipelineColorBlendAttachmentState blend{.blendEnable=effect == Pass::Composite,
        .srcColorBlendFactor=vk::BlendFactor::eOneMinusDstColor,.dstColorBlendFactor=vk::BlendFactor::eOne,
        .colorBlendOp=vk::BlendOp::eAdd,.colorWriteMask=vk::ColorComponentFlagBits::eR |
            vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB};
    const vk::PipelineColorBlendStateCreateInfo blending{.attachmentCount=1,.pAttachments=&blend};
    const std::array dynamic{vk::DynamicState::eViewport,vk::DynamicState::eScissor};
    const vk::PipelineDynamicStateCreateInfo dynamics{.dynamicStateCount=2,.pDynamicStates=dynamic.data()};
    // The copy and bloom composite share a sampler shader and differ in blending.
    vk::UniqueShaderModule* fragment = &composite;
    std::string_view source = composite_source;
    switch (effect) {
    case Pass::Prefilter: fragment = &prefilter; source = HostShaders::VULKAN_BLOOM_PREFILTER_FRAG; break;
    case Pass::Sky: fragment = &sky_shader; source = HostShaders::VULKAN_SKY_BLOOM_FRAG; break;
    case Pass::Blur: fragment = &blur; source = HostShaders::VULKAN_BLOOM_FRAG; break;
    case Pass::Fxaa: fragment = &fxaa; source = HostShaders::VULKAN_FXAA_FRAG; break;
    case Pass::Grade: fragment = &grade_shader; source = grade_source; break;
    case Pass::Copy:
    case Pass::Composite: break;
    }
    if (!*fragment) *fragment = vk::UniqueShaderModule(Compile(source, vk::ShaderStageFlagBits::eFragment, device), device);
    const std::array<vk::PipelineShaderStageCreateInfo,2> shaders{{
        {.stage=vk::ShaderStageFlagBits::eVertex,.module=*vertex,.pName="main"},
        {.stage=vk::ShaderStageFlagBits::eFragment,.module=**fragment,.pName="main"}}};
    const vk::GraphicsPipelineCreateInfo info{.stageCount=2,.pStages=shaders.data(),.pVertexInputState=&input,
        .pInputAssemblyState=&assembly,.pViewportState=&viewport,.pRasterizationState=&raster,
        .pMultisampleState=&msaa,.pDepthStencilState=&depth,.pColorBlendState=&blending,
        .pDynamicState=&dynamics,.layout=*layout,.renderPass=pass};
    auto result = device.createGraphicsPipelineUnique({}, info);
    if (result.result != vk::Result::eSuccess) return {};
    cached = std::move(result.value);
    return *cached;
}
void ScenePostProcess::Draw(vk::Pipeline pipeline, vk::ImageView input, vk::Rect2D region,
                      const std::array<float,8>& parameters, vk::ImageView depth, vk::ImageView sky) {
    const auto set = descriptors.Commit();
    updates.AddImageSampler(set, 0, 0, input, *sampler);
    if (depth) updates.AddImageSampler(set, 1, 0, depth, *nearest);
    if (sky) updates.AddImageSampler(set, 2, 0, sky, *nearest);
    scheduler.Record([pipeline,set,region,parameters,push=*layout](vk::CommandBuffer cmd) {
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics,pipeline);
        cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics,push,0,set,{});
        cmd.setViewport(0,vk::Viewport{float(region.offset.x),float(region.offset.y),
            float(region.extent.width),float(region.extent.height),0,1});
        cmd.setScissor(0,region);
        cmd.pushConstants(push,stages,0,sizeof(parameters),parameters.data());
        cmd.draw(3,1,0,0);
    });
    scheduler.MakeDirty(StateFlags::Pipeline | StateFlags::DescriptorSets);
}
void ScenePostProcess::BeginSampling(vk::Image image, const DepthInput* depth) {
    manager.EndRendering();
    const auto depth_source = depth ? *depth : DepthInput{};
    scheduler.Record([image, depth_source](vk::CommandBuffer cmd) {
        vk::ImageMemoryBarrier color_barrier{.srcAccessMask=depth_source.image ? vk::AccessFlagBits::eMemoryWrite : vk::AccessFlagBits::eColorAttachmentWrite,
            .dstAccessMask=vk::AccessFlagBits::eShaderRead,.oldLayout=vk::ImageLayout::eGeneral,
            .newLayout=vk::ImageLayout::eGeneral,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=image,
            .subresourceRange={vk::ImageAspectFlagBits::eColor,0,1,0,1}};
        std::array barriers{color_barrier, color_barrier};
        barriers[1].image = depth_source.image;
        barriers[1].subresourceRange.aspectMask = depth_source.aspect;
        cmd.pipelineBarrier(depth_source.image ? vk::PipelineStageFlagBits::eAllCommands : vk::PipelineStageFlagBits::eColorAttachmentOutput,
                            vk::PipelineStageFlagBits::eFragmentShader,
                            {}, {}, {}, {depth_source.image ? 2u : 1u, barriers.data()});
    });
}

ScenePostProcess::SkyReference ScenePostProcess::CaptureSky(unsigned slot, vk::Image image,
        vk::ImageView view, vk::Extent2D size, vk::Rect2D region, DepthInput depth) {
    if (slot >= sky_layers.size() || !ValidRegion(size, region) || !depth.view) return {};
    const auto pass = manager.GetRenderpass(VideoCore::PixelFormat::RGBA8, VideoCore::PixelFormat::Invalid, false);
    const auto pipe = Pipeline(pass, Pass::Sky);
    if (!pipe) return {};
    auto& layer = sky_layers[slot];
    if (!layer) layer = std::make_unique<MM3D::PromptLayer>(instance, scheduler, manager);
    const vk::Extent2D packed{2 * sky_grid.width, sky_grid.height};
    BeginSampling(image, &depth);
    if (!layer->Begin(packed.width, packed.height)) return {};
    Draw(pipe, view, {{0,0},packed}, SkyParameters(region, 0), depth.view, view);
    layer->End();
    // The first terrain draw can immediately overwrite both sampled attachments.
    scheduler.Record([](vk::CommandBuffer cmd) {
        cmd.pipelineBarrier(vk::PipelineStageFlagBits::eFragmentShader, vk::PipelineStageFlagBits::eAllGraphics,
                            {}, {}, {}, {});
    });
    return {image, depth.image, size, region, layer->View()};
}

bool ScenePostProcess::Prepare(vk::Image image, vk::ImageView view, vk::Extent2D size, vk::Rect2D region,
                               Options options, const SkyReference* sky, const DepthInput* depth) {
    if (!ValidRegion(size, region)) return false;
    const auto pass = manager.GetRenderpass(VideoCore::PixelFormat::RGBA8, VideoCore::PixelFormat::Invalid, false);
    if (sky && (!sky->view || sky->color != image || sky->size != size || sky->region != region ||
                !depth || !depth->view || depth->image != sky->depth))
        return false;
    BeginSampling(image, sky ? depth : nullptr);
    const std::array<float,8> source_rect{float(region.extent.width)/size.width,
        float(region.extent.height)/size.height,float(region.offset.x)/size.width,float(region.offset.y)/size.height,1};
    if (options.NeedsSceneCopy()) {
        const auto pipeline = Pipeline(pass, options.fxaa ? Pass::Fxaa : Pass::Copy);
        if (!filtered.CanBatch(region.extent.width, region.extent.height)) filtered.NextFrame();
        if (!pipeline || !filtered.Begin(region.extent.width, region.extent.height)) return false;
        Draw(pipeline, view, {{0,0},region.extent}, source_rect);
        filtered.End();
    }
    if (options.bloom > 0) {
        const auto prefilter_pipeline = Pipeline(pass, sky ? Pass::Sky : Pass::Prefilter);
        const auto blur_pipeline = Pipeline(pass, Pass::Blur);
        if (!prefilter_pipeline || !blur_pipeline || !highlights.Begin(highlight_size.width, highlight_size.height)) return false;
        if (sky) {
            Draw(prefilter_pipeline, view, {{0,0},highlight_size}, SkyParameters(region, 1),
                 depth->view, sky->view);
        } else {
            Draw(prefilter_pipeline, view, {{0,0},highlight_size}, source_rect);
        }
        highlights.End();
        if (!glow.Begin(glow_size.width, glow_size.height)) return false;
        Draw(blur_pipeline, highlights.View(), {{0,0},glow_size}, {1,1,0,0,0});
        glow.End();
    }
    // Complete source sampling before its attachment is written again.
    scheduler.Record([](vk::CommandBuffer cmd) {
        cmd.pipelineBarrier(vk::PipelineStageFlagBits::eFragmentShader,
            vk::PipelineStageFlagBits::eAllGraphics,{},{},{},{});
    });
    return true;
}
void ScenePostProcess::Composite(vk::RenderPass pass, vk::Rect2D region, Options options) {
    // RGB-only writes retain the game's destination alpha for subsequent draws.
    const auto grade = options.grade;
    if (grade.Active()) {
        if (const auto pipe = Pipeline(pass, Pass::Grade))
            Draw(pipe, filtered.View(), region, {1,1,0,0,grade.shadows / 100.f,grade.midtones / 100.f,
                                               grade.highlights / 100.f,grade.temperature / 100.f});
    } else if (options.fxaa) {
        if (const auto pipe = Pipeline(pass, Pass::Copy)) Draw(pipe,filtered.View(),region,{1,1,0,0,1});
    }
    if (options.bloom > 0) {
        if (const auto pipe = Pipeline(pass, Pass::Composite)) Draw(pipe,glow.View(),region,{1,1,0,0,options.bloom});
    }
}
}
