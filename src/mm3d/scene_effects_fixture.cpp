// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstring>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include "mm3d/scene_effects.h"
#include "video_core/renderer_vulkan/vk_scene_post_process.h"
#include "video_core/rasterizer_cache/utils.h"
#include "video_core/rasterizer_cache/pixel_format.h"
#include "video_core/renderer_vulkan/vk_descriptor_update_queue.h"
#include "video_core/renderer_vulkan/vk_render_manager.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_texture_runtime.h"
namespace MM3D {
namespace {
void Check(bool b,const char* text) {if(!b)throw std::runtime_error(text);}
}
static void CheckBloom(const Vulkan::Instance& instance,Vulkan::Scheduler& scheduler, u32 scale) {
    Vulkan::RenderManager manager(instance,scheduler);
    Vulkan::DescriptorUpdateQueue updates(instance);
    Vulkan::TextureRuntime runtime(instance,scheduler,manager,updates,3);
    scheduler.RegisterOnSubmit([&]{manager.EndRendering();});
    scheduler.RegisterOnDispatch([&]{updates.Flush();});
    {
        Vulkan::ScenePostProcess effects(instance,scheduler,manager,updates);
        const u32 width = 240 * scale, height = 400 * scale;
        const vk::Rect2D region{{0,0},{width,height}};
        VideoCore::SurfaceParams params;
        params.addr=0x18500000;params.width=params.stride=width;params.height=height;
        params.res_scale=1;params.pixel_format=VideoCore::PixelFormat::RGBA8;params.UpdateParams();
        Vulkan::Surface color(runtime,params);
        params.pixel_format=VideoCore::PixelFormat::D24S8;params.UpdateParams();
        Vulkan::Surface depth(runtime,params);
        for(bool with_depth:{false,true}) {
            Vulkan::Framebuffer target(runtime,{},&color,with_depth?&depth:nullptr);
            const auto paint=[&](float intensity, int stripe_x = 0, bool fxaa = false, bool sky_only = false,
                                 ColorGrading::Options grade = {}) {
                const auto begin=[&]{manager.BeginRendering(&target,color.GetScaledRect());};
                const auto rectangle=[&](vk::Rect2D rect,float luminance) {
                    scheduler.Record([rect,luminance](vk::CommandBuffer cmd) {
                        const vk::ClearAttachment clear{vk::ImageAspectFlagBits::eColor,0,
                            vk::ClearValue{vk::ClearColorValue{std::array<float,4>{luminance,luminance,luminance,0.75f}}}};
                        cmd.clearAttachments(clear,vk::ClearRect{rect,0,1});
                    });
                };
                Vulkan::Framebuffer world(runtime, {}, &color, &depth);
                const Vulkan::ScenePostProcess::DepthInput sky_depth{depth.Image(),depth.DepthView(),depth.Aspect()};
                Vulkan::ScenePostProcess::SkyReference sky{};
                manager.BeginRendering(&world, color.GetScaledRect());
                const auto set_depth=[&](vk::Rect2D rect, float value) {
                    scheduler.Record([rect,value](vk::CommandBuffer cmd) {
                        const vk::ClearAttachment clear{vk::ImageAspectFlagBits::eDepth, 0,
                            vk::ClearValue{.depthStencil={value,0}}};
                        cmd.clearAttachments(clear, vk::ClearRect{rect,0,1});
                    });
                };
                rectangle(region,0.125f);
                set_depth(region, 0.2f);
                rectangle({{80,100},{40,40}},1.f); // Sun drawn over the sky dome.
                rectangle({{12,16},{20,20}},1.f); // Later completely hidden by identical-colored geometry.
                if (sky_only) {
                    const auto tick = scheduler.CurrentTick();
                    sky = effects.CaptureSky(0, color.Image(), world.ImageView(VideoCore::SurfaceType::Color),
                                             region.extent, region, sky_depth);
                    Check(sky.view && scheduler.CurrentTick()==tick, "capture sky before terrain");
                    manager.BeginRendering(&world, color.GetScaledRect());
                }
                set_depth({{12,16},{20,20}},0.8f);
                set_depth({{160,356},{40,40}},0.8f);
                rectangle({{160,356},{40,40}},1.f); // Ground as bright as the sun.
                // A dark silhouette cuts into the bright sun.
                rectangle({{100,100},{20,40}},0.125f);
                set_depth({{100,100},{20,40}},0.8f);
                begin();
                if (stripe_x) rectangle({{stripe_x,800},{3,400}},1.f);
                // A diagonal staircase makes edge smoothing visible in the readback.
                for (int y = 0; y < 24; ++y)
                    rectangle({{140 + y / 2, 40 + y}, {24, 1}}, 0.75f);
                rectangle({{55,50},{10,10}},0.5f);
                rectangle({{75,50},{10,10}},0.8f);
                const Vulkan::ScenePostProcess::Options options{fxaa, intensity, grade};
                if (options.Enabled()) {
                    const auto tick=scheduler.CurrentTick();
                    Check(effects.Prepare(color.Image(),target.ImageView(VideoCore::SurfaceType::Color),
                        region.extent,region,options,sky_only ? &sky : nullptr, &sky_depth),"prepare scene color effects");
                    begin();effects.Composite(target.RenderPass(),region,options);
                    Check(scheduler.CurrentTick()==tick,"bloom must preserve pending guest draw uploads");
                }
                rectangle({{74,108},{6,20}},0.5f); // Dim HUD overlaps the glowing edge.
                rectangle({{40,240},{12,12}},1.f); // White HUD on a dark background.
                manager.EndRendering();
                const auto staging=runtime.FindStaging(width*height*4,false);
                color.Download({.buffer_offset=staging.offset,.buffer_size=staging.size,
                    .texture_rect=color.GetRect(),.texture_level=0},staging);
                scheduler.Finish();
                return std::vector<u8>(staging.mapped.begin(),staging.mapped.begin()+width*height*4);
            };
            const auto plain=paint(0),low=paint(.45f),high=paint(1);
            const auto smoothed = paint(0, 0, true), combined = paint(1, 0, true);
            const auto sky = paint(1, 0, false, true);
            const auto red = [&](const auto& pixels, unsigned x, unsigned y) { return pixels[(y*width+x)*4]; };
            const auto graded = paint(0, 0, false, false, {-25,-20,20,0});
            Check(red(graded,0,0) < red(plain,0,0) && red(graded,60,55) < red(plain,60,55) &&
                  red(graded,80,55) > red(plain,80,55), "shadows, midtones and highlights work without FXAA or bloom");
            Check(red(graded,90,120) == 255 && red(graded,77,115) == red(plain,77,115) &&
                  graded[3] == plain[3], "grading preserves white, HUD and alpha");
            const auto cool = paint(1, 0, true, true, {0,0,0,-80});
            const auto warm = paint(0, 0, false, false, {0,0,0,80});
            Check(red(cool,60,55) < red(plain,60,55) && red(warm,60,55) > red(plain,60,55) &&
                  red(cool,100,120) > red(cool,0,0), "temperature and combined sky bloom with FXAA");
            Check(red(sky, 100, 120) > red(plain, 100, 120), "visible sun must glow across the silhouette");
            Check(red(sky, 158, 376) == red(plain, 158, 376) && red(high, 158, 376) > red(plain, 158, 376),
                  "bright terrain contributed to sky-only bloom");
            Check(red(sky, 10, 26) == red(plain, 10, 26) && red(high, 10, 26) > red(plain, 10, 26),
                  "same-color foreground failed to occlude the sky");
            Check(red(sky, 77, 115) == red(plain, 77, 115), "sky glow changed a HUD pixel");
            unsigned softened = 0, softened_with_bloom = 0;
            for (unsigned y = 0; y < height; ++y) {
                for (unsigned x = 0; x < width; ++x) {
                    const auto i = (y * width + x) * 4;
                    Check(smoothed[i+3] == plain[i+3] && combined[i+3] == plain[i+3], "FXAA changed alpha");
                    if (x >= 138 && x < 178 && y >= 40 && y < 64) {
                        if (smoothed[i] != plain[i]) ++softened;
                        if (combined[i] != high[i]) ++softened_with_bloom;
                    }
                    if (y >= 220 && y < 270)
                        Check(smoothed[i] == plain[i] && combined[i] == high[i], "FXAA affected HUD");
                }
            }
            Check(softened > 12 && softened_with_bloom > 12, "FXAA did not smooth the staircase");
            Check(smoothed[0] == plain[0], "FXAA changed a flat region");
            unsigned glow_pixels=0,brighter=0;
            for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
                const auto i=(y*width+x)*4;
                const bool hud=(x>=74 && x<80 && y>=108 && y<128) || (y>=220 && y<270);
                for(unsigned c=0;c<4;++c) {
                    if(hud || c==3)Check(plain[i+c]==high[i+c],"HUD or its background received bloom");
                    if(high[i+c]>plain[i+c])++glow_pixels;
                    if(high[i+c]>low[i+c])++brighter;
                }
            }
            Check(glow_pixels>100 && brighter>100,"bright world edge did not bloom with increasing strength");
            if (scale == 5 && !with_depth) {
                unsigned min_energy = std::numeric_limits<unsigned>::max(), max_energy = 0;
                for (int x = 500; x < 517; ++x) {
                    const auto pixels = paint(1, x);
                    unsigned energy = 0;
                    for (int dx = -70; dx <= 70; ++dx) {
                        if (dx >= 0 && dx < 3) continue; // Measure only the halo.
                        const auto index = (1000 * width + x + dx) * 4;
                        for (int c = 0; c < 4; ++c)
                            energy += std::max(0, int(pixels[index+c]) - int(plain[index+c]));
                    }
                    min_energy = std::min(min_energy, energy);
                    max_energy = std::max(max_energy, energy);
                }
                std::cout << "Moving highlight halo energy at 5x: " << min_energy << " to " << max_energy << '\n';
                Check(max_energy && min_energy >= max_energy * .90,
                        "moving highlight flickered across the bloom sample grid");
            }
        }
        scheduler.Finish();scheduler.WaitWorker();
    }
    scheduler.RegisterOnSubmit([]{});scheduler.RegisterOnDispatch([]{});
    std::cout<<"PASS color grading, FXAA, sky-only and full-scene bloom at "<<scale<<"x: highlights, intensity, HUD and alpha on both render passes\n";
}
void RunBloomFixture(const Vulkan::Instance& instance,Vulkan::Scheduler& scheduler) {
    CheckBloom(instance,scheduler,1);
    CheckBloom(instance,scheduler,5);
}
void RunSceneEffectsFixture(const Vulkan::Instance& instance,Vulkan::Scheduler& scheduler) {
    Vulkan::RenderManager manager(instance,scheduler);
    Vulkan::DescriptorUpdateQueue updates(instance);
    Vulkan::TextureRuntime runtime(instance,scheduler,manager,updates,3);
    scheduler.RegisterOnSubmit([&]{manager.EndRendering();});
    scheduler.RegisterOnDispatch([&]{updates.Flush();});
    SceneEffects effect(instance,scheduler,manager,updates);
    for(unsigned scale:{1u,2u}) {
        VideoCore::SurfaceParams p;
        p.addr=0x18000000;p.width=p.stride=64;p.height=64;p.res_scale=scale;p.is_tiled=true;
        p.pixel_format=VideoCore::PixelFormat::RGBA8;p.UpdateParams();
        Vulkan::Surface color(runtime,p);
        p.addr=0x19000000;p.pixel_format=VideoCore::PixelFormat::D24S8;p.UpdateParams();
        Vulkan::Surface depth(runtime,p);
        const auto paint=[&](bool checker,const DepthOfField::Depth& transform,bool contact=false) {
            for(unsigned x=0;x<64;++x) {
                VideoCore::TextureClear c{};
                c.texture_rect=Common::Rectangle<u32>{x,64,x+1,0}*scale;
                const float v=checker?float(x%2):1.f;
                c.value.color={v,v,v,1.f};runtime.ClearTexture(color,c);
                const float distance=contact?(x<32?500.f:550.f):(x<32?100.f:2500.f);
                c.value.depth=transform.w_buffer?transform.a*distance+transform.b:transform.a+transform.b/distance;
                c.value.stencil=7;runtime.ClearTexture(depth,c);
            }
        };
        const auto read=[&] {
            const auto staging=runtime.FindStaging(64*64*4,false);
            color.Download({.buffer_offset=staging.offset,.buffer_size=staging.size,
                .texture_rect=color.GetRect(),.texture_level=0},staging);
            return std::vector<u8>(staging.mapped.begin(),staging.mapped.begin()+64*64*4);
        };
        const auto input=[&] {
            return SceneEffects::Input{color.Image(),depth.Image(),color.FramebufferView(),depth.DepthView(),
                depth.Aspect(),64*scale,64*scale,{0,0,int(64*scale),int(64*scale)},float(scale)};
        };
        for(const auto transform:std::array{
                DepthOfField::Depth{1.f,-5.f,false,1.f,{2.f,-1.2f,0,0}},
                DepthOfField::Depth{0.f,5.f,false,0.f,{2.f,-1.2f,0,0}},
                DepthOfField::Depth{1.f/4000,0,true,1.f,{2.f,-1.2f,0,0}}}) {
            paint(true,transform);const auto native=read();
            Check(!effect.Process(0,input(),transform,{}),"disabled effects must skip all GPU work");
            Check(read()==native,"disabled effects preserve every pixel");
            const auto tick=scheduler.CurrentTick();
            Check(effect.Process(0,input(),transform,{true,500,1000,3}),"native scene processing");
            Check(scheduler.CurrentTick()==tick,"effect must not submit or retire pending draw uploads");
            const auto blurred=read();
            unsigned changes=0;
            for(unsigned y=8;y<56;++y)for(unsigned x=8;x<56;++x) {
                const auto i=(y*64+x)*4;
                if(x<24)Check(std::memcmp(&native[i],&blurred[i],4)==0,"foreground must stay sharp");
                if(x>40 && native[i]!=blurred[i])++changes;
                Check(blurred[i+3]==native[i+3],"effect preserves alpha");
            }
            Check(changes>400,"far plane must actually blur");
            paint(true,transform);
            Check(effect.Process(1,input(),transform,{true,500,1000,3}),"midpoint scene processing");
            Check(read()==blurred,"native and midpoint slots must agree");
            // Simulate a HUD plate drawn after the scene effect.
            VideoCore::TextureClear hud{};hud.texture_rect=Common::Rectangle<u32>{4,12,12,4}*scale;
            hud.value.color={1,1,1,1};runtime.ClearTexture(color,hud);
            const auto composed=read();
            Check(composed[(8*64+8)*4]==255,"later HUD overlay remains sharp");
        }
        const DepthOfField::Depth z{1,-5,false,1,{2,-1.2f,0,0}};
        paint(false,z,true);
        Check(effect.Process(0,input(),z,{}, {true,1.5f,150.f}),"AO-only processing");
        const auto shaded=read();unsigned dark=0;
        for(unsigned y=8;y<56;++y)for(unsigned x=32;x<45;++x)
            if(shaded[(y*64+x)*4]<250)++dark;
        Check(dark>20,"depth contact must receive occlusion");
        Check(shaded[(32*64+8)*4]>=250,"unoccluded foreground must stay bright");
        paint(true,z,true);
        Check(effect.Process(0,input(),z,{true,100,200,2},{true,.6f,100}),"combined effects");
        scheduler.Finish();
        std::cout<<"PASS scene effects: scale="<<scale<<" forward/reversed/W depth, sharp foreground/HUD, blurred background, AO contacts, combined, disabled, paired targets\n";
    }
    // Isolated full-screen cost, including submission/wait. This is a
    // synthetic upper-workload sample, not a gameplay FPS prediction.
    for(unsigned scale:{1u,3u,5u}) {
        VideoCore::SurfaceParams p;
        p.addr=0x18000000;p.width=p.stride=512;p.height=400;p.res_scale=scale;p.is_tiled=true;
        p.pixel_format=VideoCore::PixelFormat::RGBA8;p.UpdateParams();
        Vulkan::Surface color(runtime,p);
        p.addr=0x19000000;p.pixel_format=VideoCore::PixelFormat::D24S8;p.UpdateParams();
        Vulkan::Surface depth(runtime,p);
        VideoCore::TextureClear clear{};clear.texture_rect=color.GetScaledRect();
        clear.value.color={.5f,.5f,.5f,1};runtime.ClearTexture(color,clear);
        clear.value.depth=1.f-5.f/2500;clear.value.stencil=0;runtime.ClearTexture(depth,clear);
        const DepthOfField::Depth transform{1,-5,false,1,{2,-1.2f,0,0}};
        const SceneEffects::Input input{color.Image(),depth.Image(),color.FramebufferView(),depth.DepthView(),
            depth.Aspect(),512*scale,400*scale,{0,0,int(480*scale),int(400*scale)},float(scale)};
        for(unsigned mode=0;mode<3;++mode) {
            double total=0;
            for(unsigned sample=0;sample<9;++sample) {
                const auto start=std::chrono::steady_clock::now();
                effect.Process(0,input,transform,{mode!=1,600,1200,1.5f},{mode!=0,.6f,40});
                scheduler.Finish();
                if(sample)total+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            }
            std::cout<<"Scene effects synthetic: scale="<<scale<<" mode="<<mode<<" wall_mean_ms="<<total/8<<"\n";
        }
    }
    scheduler.Finish();
    scheduler.RegisterOnSubmit([]{});scheduler.RegisterOnDispatch([]{});
}
}
