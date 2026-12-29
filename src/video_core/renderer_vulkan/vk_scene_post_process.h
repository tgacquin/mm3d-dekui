// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <map>
#include "mm3d/prompt_layer.h"
#include "mm3d/scene_color_settings.h"
#include "video_core/renderer_vulkan/vk_resource_pool.h"
#include "video_core/renderer_vulkan/vk_texture_runtime.h"

namespace Vulkan {
class ScenePostProcess {
public:
    ScenePostProcess(const Instance&, Scheduler&, RenderManager&, DescriptorUpdateQueue&);
    struct Options {
        bool fxaa;
        float bloom;
        MM3D::ColorGrading::Options grade{};
        bool NeedsSceneCopy() const { return fxaa || grade.Active(); }
        bool Enabled() const { return NeedsSceneCopy() || bloom > 0; }
    };
    struct DepthInput {
        vk::Image image{};
        vk::ImageView view{};
        vk::ImageAspectFlags aspect{};
    };
    struct SkyReference {
        vk::Image color{};
        vk::Image depth{};
        vk::Extent2D size{};
        vk::Rect2D region{};
        vk::ImageView view{};
    };
    SkyReference CaptureSky(unsigned slot, vk::Image image, vk::ImageView view, vk::Extent2D size,
                            vk::Rect2D region, DepthInput depth);
    bool Prepare(vk::Image image, vk::ImageView view, vk::Extent2D size, vk::Rect2D region, Options options,
                 const SkyReference* sky = nullptr, const DepthInput* depth = nullptr);
    void Composite(vk::RenderPass pass, vk::Rect2D region, Options options);
private:
    enum class Pass { Prefilter, Sky, Blur, Composite, Fxaa, Copy, Grade };
    vk::Pipeline Pipeline(vk::RenderPass pass, Pass effect);
    void Draw(vk::Pipeline pipeline, vk::ImageView input, vk::Rect2D region,
              const std::array<float, 8>& parameters, vk::ImageView depth = {}, vk::ImageView sky = {});
    void BeginSampling(vk::Image color, const DepthInput* depth);
    const Instance& instance;
    Scheduler& scheduler;
    RenderManager& manager;
    DescriptorUpdateQueue& updates;
    vk::Device device;
    DescriptorHeap descriptors;
    vk::UniquePipelineLayout layout;
    vk::UniqueShaderModule vertex, prefilter, blur, composite, fxaa, sky_shader, grade_shader;
    vk::UniqueSampler sampler, nearest;
    std::map<std::pair<vk::RenderPass, Pass>, vk::UniquePipeline> pipelines;
    MM3D::PromptLayer highlights, glow, filtered;
    std::array<std::unique_ptr<MM3D::PromptLayer>, 5> sky_layers;
};
}
