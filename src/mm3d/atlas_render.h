// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <stdexcept>
#include "mm3d/profiles.h"
#include "mm3d/hud_appearance.h"
#include "mm3d/file_particles.h"

namespace MM3D::Atlas {

constexpr unsigned Limit = 64;
static_assert(FileParticles::MaxParticles == Limit && Limit == 2 * 32);

struct alignas(16) Uniforms {
    std::array<int, 4>
        info{}; // count, inverse (keep unselected), normalized scene copy, HUD effect flags
    std::array<std::array<float, 4>, Limit> regions{};
    std::array<int, 4>
        pause{}; // Texture bindings: 1/2 dark pause, 3/4 full-bright photo; odd values flip Y.
    HudAppearance::Uniforms hud{};
    // Each 32-bit word identifies particles in native blend order. Intersect
    // the column and row masks in the shader to get a tile's candidates.
    using ParticleMask = std::array<std::uint32_t, 4>;
    std::array<ParticleMask, 12> particle_columns{};
    std::array<ParticleMask, 8> particle_rows{};

    struct {
        std::array<float, 4> meter{}, softness{};
        std::array<std::array<float, 4>, 3> colors{};
        std::array<std::array<float, 4>, Limit> regions{};
    } secondary_particles{};

    void BuildParticleGrid() {
        particle_columns = {};
        particle_rows = {};
        for (unsigned layer = 0; layer < 2; ++layer) {
            const auto& meter = layer ? secondary_particles.meter : hud.meter;
            const auto& softness = layer ? secondary_particles.softness : hud.softness;
            const auto& motes = layer ? secondary_particles.regions : regions;
            const unsigned count = unsigned(std::clamp(meter[0], 0.f, float(Limit)));
            // The shader's core fits within one radius. Glow and background
            // light have separate finite supports and may be disabled.
            const float support =
                std::max({1.f, meter[2] > 0 ? 1.7f : 0.f, meter[3] > 0 ? 7.5f * softness[0] : 0.f});
            for (unsigned i = 0; i < count; ++i) {
                const auto& mote = motes[i];
                if (mote[3] <= 0 || mote[2] <= 0)
                    continue;
                const float radius = mote[2] * support + .01f;
                const unsigned word = 2 * layer + i / 32;
                const auto bit = std::uint32_t{1} << (i % 32);
                const auto mark = [&](auto& bins, float center, float span) {
                    const float scale = float(bins.size()) / span;
                    const auto index = [&](float position) {
                        return unsigned(std::clamp(position * scale, 0.f, float(bins.size() - 1)));
                    };
                    const auto last = index(center + radius);
                    for (unsigned b = index(center - radius); b <= last; ++b)
                        bins[b][word] |= bit;
                };
                mark(particle_columns, mote[0], std::max(hud.meter[1], 1.f));
                mark(particle_rows, mote[1], 240.f);
            }
        }
    }
};

static_assert(sizeof(Uniforms) ==
              32 + 16 * Limit + sizeof(HudAppearance::Uniforms) + 16 * (12 + 8 + 5 + Limit));

inline bool Add(Uniforms& u, std::array<float, 4> r) {
    for (float v : r)
        if (!std::isfinite(v) || v < 0 || v > 1)
            return false;
    if (r[0] >= r[2] || r[1] >= r[3])
        return false;
    for (int i = 0; i < u.info[0]; ++i)
        if (u.regions[i] == r)
            return true;
    if (u.info[0] >= int(Limit))
        return false;
    u.regions[u.info[0]++] = r;
    return true;
}

inline bool Build(const Profiles::Profile& p, Uniforms& u) {
    u = {};
    for (const auto& g : p.atlas_grids) {
        if (g.columns < 1 || g.rows < 1)
            return false;
        for (int cell : g.cells) {
            if (cell < 0 || cell >= g.columns * g.rows)
                return false;
            const int x = cell % g.columns, y = cell / g.columns;
            if (!Add(u, {float(x) / g.columns, float(y) / g.rows, float(x + 1) / g.columns,
                         float(y + 1) / g.rows}))
                return false;
        }
        for (auto r : g.rectangles)
            if (!Add(u, r))
                return false;
    }
    return u.info[0] > 0;
}

inline bool Overlaps(const Uniforms& a, const Uniforms& b) {
    for (int i = 0; i < a.info[0]; ++i)
        for (int j = 0; j < b.info[0]; ++j) {
            const auto& x = a.regions[i];
            const auto& y = b.regions[j];
            if (x[0] < y[2] && y[0] < x[2] && x[1] < y[3] && y[1] < x[3])
                return true;
        }
    return false;
}

inline constexpr int DekuFadeShift = 22; // Eight bits of screen-door coverage.
inline constexpr int PhotoFrameMask = 32768;
inline constexpr int FireArrowMask = 1 << 19, IceArrowMask = 1 << 20, NotebookFlagMask = 1 << 21;

// Specialize only the runtime Vulkan shader variant, leaving upstream shader caches intact.
inline std::string Shader(std::string source) {
    const auto block = source.find("vec4 blend_color;");
    const auto main = source.find("void main() {");
    if (block == std::string::npos || main == std::string::npos)
        throw std::runtime_error("Atlas shader interface changed");
    source.insert(main + 13, R"(
    // Use the same screen-space pattern for every layer of Deku's model.
    // Discard also leaves depth clear for the bubble and the scene behind him.
    int dekuFade = (mm3d_atlas_info.w >> 22) & 255;
    if (dekuFade != 0) {
        float noise = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(.06711056, .00583715))));
        if (noise < float(dekuFade) / 255.) discard;
    }
    // Only the gradient rim has colored vertices. A black backdrop can
    // share this draw and should remain visible behind the fading picture.
    if ((mm3d_atlas_info.w & 32768) != 0 && any(greaterThan(primary_color.rgb,vec3(0.))) &&
        all(greaterThanEqual(gl_FragCoord.xy,hud_shape[0].xy)) &&
        all(lessThan(gl_FragCoord.xy,hud_shape[0].zw))) discard;
    bool atlas_selected = false;
    vec2 atlas_uv = vec2(texcoord0.x, 1.0 - texcoord0.y);
    for (int i=0; i<mm3d_atlas_info.x; ++i) {
        vec4 r = mm3d_atlas_regions[i];
        atlas_selected = atlas_selected || (all(greaterThanEqual(atlas_uv,r.xy)) && all(lessThan(atlas_uv,r.zw)));
    }
    if (mm3d_atlas_info.x > 0 && (mm3d_atlas_info.y != 0 ? atlas_selected : !atlas_selected)) discard;
)");
    source.insert(
        block + 17,
        "\n    ivec4 mm3d_atlas_info;\n    vec4 mm3d_atlas_regions[64];\n    ivec4 mm3d_pause_info;\n    vec4 hud_meter, hud_softness, hud_shape[3], hud_color[3], hud_pigment, hud_fill_uv[2], hud_meter_extent[3], hud_icon_shadow[2];\n    uvec4 particle_columns[12], particle_rows[8];\n    vec4 particle_meter, particle_softness, particle_colors[3], particle_regions[64];\n");
    const auto blend = source.find("combiner_output = byteround(combiner_output);");
    if (blend != std::string::npos)
        source.insert(blend, R"(
    if ((mm3d_atlas_info.w & 16384) != 0) {
        vec2 distanceToEdge=min(gl_FragCoord.xy-hud_shape[0].xy,hud_shape[0].zw-gl_FragCoord.xy);
        vec2 edge=distanceToEdge*hud_shape[1].xy;
        combiner_output.a*=smoothstep(0.,1.,min(edge.x,edge.y));
    }
)");
    for (unsigned unit = 0; unit < 3; ++unit) {
        // Cube/shadow tex0 has a different sampler signature; it never qualifies.
        if (unit == 0 && source.find("uniform sampler2D tex0;") == std::string::npos)
            continue;
        const std::string name = "vec4 sampleTexUnit" + std::to_string(unit) + "() {";
        const auto at = source.find(name);
        if (at == std::string::npos)
            continue;
        if (unit == 0) {
            source.insert(at + name.size(), R"(
    if ((mm3d_atlas_info.w & 128) != 0 && texcoord0.x>=128. && texcoord0.x<130.) {
        vec4 icon=hud_icon_shadow[int(texcoord0.x)-128];
        vec2 texel=1./vec2(512.,256.);
        vec4 cell=vec4(icon.xy,icon.z*texel);
        vec2 center=cell.xy+.5*cell.zw;
        vec2 p=center+2.*(vec2(fract(texcoord0.x),1.-texcoord0.y)-center);
        vec2 stepUV=icon.w*texel;
        float alpha=0.;
        for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x) {
            vec2 q=p+vec2(x,y)*stepUV;
            if(any(lessThan(q,cell.xy)) || any(greaterThanEqual(q,cell.xy+cell.zw)))continue;
            float weight=float((x==0?2:1)*(y==0?2:1))/16.;
            vec2 halfTexel=.5/vec2(textureSize(tex0,0));
            q=clamp(q,cell.xy+halfTexel,cell.xy+cell.zw-halfTexel);
            alpha+=weight*textureLod(tex0,vec2(q.x,1.-q.y),0.).a;
        }
        return vec4(0.,0.,0.,alpha);
    }
    if ((mm3d_atlas_info.w & 32) != 0 && texcoord0.x>=102. && texcoord0.x<=103.) {
        vec2 uv=vec2(texcoord0.x-102.,1.-texcoord0.y);
        vec2 edge=clamp(min(uv,1.-uv)*hud_shape[2].xy,0.,1.);
        float a=(uv.x<.5)==(uv.y<.5)?min(edge.x,edge.y):max(0.,edge.x+edge.y-1.);
        return vec4(1.,1.,1.,a);
    }
    if ((mm3d_atlas_info.w & 32) != 0 && texcoord0.x>=98. && texcoord0.x<=99.) {
        vec2 uv=vec2(texcoord0.x-98.,1.-texcoord0.y);
        vec2 ramp=clamp(8.*min(uv,1.-uv)/max(primary_color.rg,vec2(.0001)),0.,1.);
        return vec4(0.,0.,0.,ramp.x*ramp.y);
    }
    if ((mm3d_atlas_info.w & 64) != 0 && texcoord0.x>=100. && texcoord0.x<=101.) {
        vec2 uv=vec2(texcoord0.x-100.,1.-texcoord0.y);
        vec2 corner=min(uv,1.-uv)*2./hud_shape[0].xy;
        float coverage=1.-smoothstep(1.-hud_shape[1].x,1.,length(corner));
        float alpha=hud_shape[0].z*coverage;
        if(uv.x>.5 && uv.y>.5)
            alpha=hud_shape[0].w*(1.-pow(1.-.35*coverage,2.63))/hud_shape[1].y;
        return vec4(0.,0.,0.,alpha);
    }
    if ((mm3d_atlas_info.w & 16) != 0 && texcoord0.x>=96. && texcoord0.x<=97.) {
        vec2 p=vec2((texcoord0.x-96.)*hud_meter.y,(1.-texcoord0.y)*240.);
        int column=clamp(int((texcoord0.x-96.)*12.),0,11);
        int row=clamp(int((1.-texcoord0.y)*8.),0,7);
        uvec4 candidates=particle_columns[column]&particle_rows[row];
        if(all(equal(candidates,uvec4(0))))discard;
        vec3 rgb=vec3(0.);
        float alpha=0.;
        // Composite the second layer behind the original motes.
        for(int layer=int(particle_meter.x>0.);layer>=0;--layer) {
            bool secondary=layer==1;
            vec4 meter=secondary?particle_meter:hud_meter;
            vec4 softness=secondary?particle_softness:hud_softness;
            for(int word=0;word<2;++word) {
                uint remaining=candidates[2*layer+word];
                while(remaining!=0u) {
                    int i=word*32+findLSB(remaining);
                    remaining&=remaining-1u;
                    vec4 mote=secondary?particle_regions[i]:mm3d_atlas_regions[i];
                    vec2 d=(p-mote.xy)/mote.z;
                    float r2=dot(d,d);
                    if(r2>56.25*softness.x*softness.x && r2>2.89)continue;
                    int variant=softness.y>0.?i%3:0;
                    vec3 tint=secondary?particle_colors[variant].rgb:hud_color[variant].rgb;
                    float light=pow(max(0.,1.-r2/(56.25*softness.x*softness.x)),3.)*meter.w;
                    float halo=pow(max(0.,1.-r2/2.89),3.)*.25*meter.z;
                    float angle=float(i)*2.4+softness.z*(.8+fract(float(i)*.618)*1.4)*(i%2==0?1.:-1.);
                    vec2 q=abs(mat2(cos(angle),sin(angle),-sin(angle),cos(angle))*d);
                    if(variant==2)q.y/=.65;
                    float core=variant==1?pow(max(0.,1.-4.*r2),3.):
                        pow(max(0.,1.-2.*(q.x+q.y)),2.)+max(0.,1.-2.*max(q.x,q.y))*max(0.,1.-10.*min(q.x,q.y));
                    float a=clamp(mote.w*(light+halo+core),0.,1.);
                    rgb=mix(rgb,tint,a);alpha+=a*(1.-alpha);
                }
            }
        }
        if(alpha<.001)discard;
        return vec4(rgb/alpha,alpha);
    }
    if (mm3d_atlas_info.w != 0) {
        vec2 uv = vec2(texcoord0.x, 1.0 - texcoord0.y);
        if ((mm3d_atlas_info.w & (1<<21)) != 0) {
            vec2 lo=vec2(96.,32.)/vec2(256.,128.);
            vec2 hi=vec2(112.,48.)/vec2(256.,128.);
            if(all(greaterThanEqual(texcoord0,lo)) && all(lessThanEqual(texcoord0,hi))) {
                vec2 halfTexel=min(.5/vec2(textureSize(tex0,0)),.5*(hi-lo));
                return textureLod(tex0,clamp(texcoord0,lo+halfTexel,hi-halfTexel),0.);
            }
        }
        if ((mm3d_atlas_info.w & (3<<19)) != 0) {
            vec2 pos=uv*512.;
            bool fire=(mm3d_atlas_info.w & (1<<19))!=0 && pos.x>=0. && pos.x<=42.;
            bool ice=(mm3d_atlas_info.w & (1<<20))!=0 && pos.x>=42. && pos.x<=84.;
            if((fire || ice) && pos.y>=252. && pos.y<=294.) {
                vec2 lo=vec2(fire?0.:42.,512.-294.)/512.;
                vec2 hi=lo+vec2(42./512.);
                vec2 halfTexel=min(.5/vec2(textureSize(tex0,0)),.5*(hi-lo));
                // The packed cells have no gutter, including in replacement mipmaps.
                return textureLod(tex0,clamp(texcoord0,lo+halfTexel,hi-halfTexel),0.);
            }
        }
        if ((mm3d_atlas_info.w & 1792) != 0) {
            vec2 atlas=uv*vec2(512.,256.);
            if(atlas.x>=456. && atlas.x<=474.) {
                for(int gem=0;gem<3;++gem) {
                    float top=float(24+18*gem);
                    if((mm3d_atlas_info.w & (256<<gem))!=0 && atlas.y>=top && atlas.y<=top+18.)
                        return hudIconTexel(vec2(456.,top),18.);
                }
            }
        }
        if ((mm3d_atlas_info.w & 8192) != 0) {
            vec2 local=uv*vec2(512.,256.)-vec2(456.,96.);
            if(all(greaterThanEqual(local,vec2(0.))) && all(lessThanEqual(local,vec2(24.))))
                return hudIconTexel(vec2(456.,96.),24.);
        }
        if ((mm3d_atlas_info.w & (7<<16)) != 0) {
            vec2 atlas=uv*vec2(512.,256.);
            if(atlas.x>=488. && atlas.x<=512.) {
                for(int state=0;state<3;++state) {
                    float top=float(112+24*state);
                    if((mm3d_atlas_info.w & (65536<<state))!=0 && atlas.y>=top && atlas.y<=top+24.)
                        return hudIconTexel(vec2(488.,top),24.);
                }
            }
        }
        if ((mm3d_atlas_info.w & 1) != 0 && uv.x >= 2.0 && uv.x <= 7.0) {
            bool ring = uv.x < 3.5, shadow = uv.x > 5.5;
            vec2 local = uv - vec2(shadow ? 6.0 : ring ? 2.0 : 4.0, 0.0);
            // The top framebuffer can be 480x400 for a rotated 240x400
            // display. Measure the stroke in the same HUD units as the quad.
            vec2 full = hud_meter_extent[shadow ? 2 : ring ? 0 : 1].xy;
            float rim = hud_meter.x, blur = shadow ? hud_meter.w : 0.0;
            vec2 base = max(full*0.5 - (shadow || ring ? rim+blur : 0.0), vec2(0.0));
            vec2 pos = (local-0.5)*full;
            float radius = rim>0.0 ? hud_meter.y*(min(base.x,base.y)+rim) : 0.0;
            float outer = hudBox(pos,base+rim,radius);
            float inner = hudBox(pos,base,max(radius-rim,0.0));
            float alpha;
            if(shadow) {
                float feather=max(blur,0.5*max(fwidth(outer),0.0001));
                alpha=1.0-smoothstep(-feather,feather,outer);
            } else if(ring) {
                alpha=hudCoverage(outer)*(1.0-hudCoverage(inner));
                alpha*=mix(1.0,clamp(-outer/max(rim,0.0001),0.0,1.0),hud_softness.w);
            } else alpha=hudCoverage(inner);
            return vec4(1.0,1.0,1.0,alpha);
        }
        if ((mm3d_atlas_info.w & 2) != 0 && uv.x >= 8.0) {
            vec2 p = vec2(fract(uv.x)*512.0,uv.y*256.0);
            vec2 origin = floor(p/16.0)*16.0+2.0;
            int style = origin.x>490.0 ? 1 : 0;
            float expansion = floor(uv.x)-8.0+1.0;
            vec2 local = (p-origin-6.0)*expansion+6.0;
            if(style==1 && hud_color[1].a>=0.0)origin.x-=16.0;
            vec2 stepSize=fwidth(local)*hud_meter.z;
            vec4 face=hudHeartTexel(origin,local);
            float red=max(face.r-max(face.g,face.b),0.0);
            vec3 bright=(face.rgb+red*(hud_pigment.rgb-vec3(1,0,0)))*hud_pigment.a;
            float highlight=0.5*max(max(bright.r,max(bright.g,bright.b))-1.0,0.0);
            face.rgb=clamp(bright+highlight,0.0,1.0);
            if(face.a>=1.0)return face;
            float rim=(1.0-face.a)*hudHeartContour(style,origin,local,stepSize);
            float shadow=(1.0-face.a-rim)*hudHeartContour(2,origin,local,stepSize);
            float alpha=face.a+rim+shadow;
            return vec4((face.rgb*face.a+hud_color[style].rgb*rim+hud_color[2].rgb*shadow)/max(alpha,0.00001),alpha);
        }
        if ((mm3d_atlas_info.w & 8) != 0 && uv.x < -0.85) {
            int yellow=uv.x < -3.0 ? 1 : 0;
            vec4 rect=hud_fill_uv[yellow];
            vec2 native=(uv-rect.xy)/max(rect.zw,vec2(0.000001));
            float u=yellow==1?476.0:clamp(472.0+8.0*native.x,472.5,479.5);
            vec4 fill=textureLod(tex0,vec2(u/512.0,1.0-native.y*(8.0/256.0)),0.0);
            vec2 track=uv+vec2(yellow==1?5.0:2.0,0.0);
            vec2 size=hud_meter_extent[yellow].zw;
            float radius=max(hud_meter.y*(min(size.x,size.y)*0.5+hud_meter.x)-hud_meter.x,0.0);
            fill.a*=hudCoverage(hudBox((track-0.5)*size,size*0.5,radius));
            return fill;
        }
        if ((mm3d_atlas_info.w & 4) != 0 && uv.x>=472.0/512.0 && uv.x<=480.0/512.0) {
            return textureLod(tex0,vec2(clamp(uv.x,472.5/512.0,479.5/512.0),texcoord0.y),0.0);
        }
    }
)");
            // The native shrink mesh samples 478x399 pixels of a 480x400
            // scene. At normalized scale this resamples/shifts only native
            // frames, while midpoint replay preserves the original pixels.
            // Expand to the full copied rectangle for this verified draw only.
            source.insert(at + name.size(), "\nif (mm3d_atlas_info.z != 0) return textureLod(tex0, "
                                            "texcoord0 * vec2(240.0/239.0, 400.0/399.0), 0.0);\n");
        }
        const auto index = std::to_string(unit);
        std::string coord = "texcoord" + index;
        if (unit == 2 && source.find("textureLod(tex2, texcoord1") != std::string::npos)
            coord = "texcoord1";
        source.insert(
            at + name.size(),
            "\nif (mm3d_pause_info[" + index +
                "] != 0) {\n"
                // LayoutShader flips V at instruction 0xfc: the photo's incoming
                // V range is 16/256..1, not the MFL resource's 0..240/256.
                // Resolve orientation within those 240 image rows in both cases.
                "float v_start = mm3d_pause_info[" +
                index +
                "] > 2 ? 16.0/256.0 : 0.0;\n"
                "vec2 raw = vec2(" +
                coord + ".x * 512.0, (mm3d_pause_info[" + index + "] % 2 == 1 ? 1.0-" + coord +
                ".y : " + coord +
                ".y-v_start) * 256.0);\n"
                "if (raw.x < 0.0 || raw.x > 400.0 || raw.y < 0.0 || raw.y > 240.0) return vec4(0,0,0,1);\n"
                "vec3 rgb = textureLod(tex" +
                index +
                ", clamp(raw.yx / vec2(240.0,400.0), vec2(0.0), vec2(1.0)), 0.0).rgb;\n"
                "return vec4(rgb * (mm3d_pause_info[" +
                index + "] > 2 ? 1.0 : 0.25), 1.0);\n}\n");
        if (unit == 0)
            source.insert(source.find(name), R"(
float hudBox(vec2 pos, vec2 halfSize, float radius) {
    vec2 q=abs(pos)-halfSize+radius;
    return length(max(q,0.0))+min(max(q.x,q.y),0.0)-radius;
}
float hudCoverage(float d) {return clamp(0.5-d/max(fwidth(d),0.0001),0.0,1.0);}
// Filter in premultiplied space so RGB in transparent ETC1A4 texels cannot tint the outline.
vec4 hudIconTap(ivec2 p) {
    vec4 c=texelFetch(tex0,p,0);
    return vec4(c.rgb*c.a,c.a);
}
vec4 hudIconTexel(vec2 origin,float extent) {
    vec2 size=vec2(textureSize(tex0,0));
    ivec2 lo=ivec2(round(vec2(origin.x,256.-origin.y-extent)*size/vec2(512.,256.)));
    ivec2 hi=max(lo,ivec2(round(vec2(origin.x+extent,256.-origin.y)*size/vec2(512.,256.)))-1);
    vec2 pos=clamp(texcoord0*size,vec2(lo)+.5,vec2(hi)+.5);
    bool minified=textureQueryLod(tex0,texcoord0).y>0.;
    if((mm3d_atlas_info.w & (minified?4096:2048))==0)
        return texelFetch(tex0,ivec2(pos),0);
    vec2 f=fract(pos-.5);
    ivec2 p=ivec2(floor(pos-.5)),q=min(p+1,hi);
    vec4 c=mix(mix(hudIconTap(p),hudIconTap(ivec2(q.x,p.y)),f.x),
               mix(hudIconTap(ivec2(p.x,q.y)),hudIconTap(q),f.x),f.y);
    return c.a>0. ? vec4(c.rgb/c.a,c.a) : vec4(0.);
}
vec4 hudHeartTexel(vec2 origin, vec2 local) {
    if(any(lessThan(local,vec2(0))) || any(greaterThanEqual(local,vec2(12))))return vec4(0);
    vec2 uv=(origin+clamp(local,0.5,11.5))/vec2(512.0,256.0);
    return textureLod(tex0,vec2(uv.x,1.0-uv.y),0.0);
}
float hudHeartContour(int layer, vec2 origin, vec2 local, vec2 stepSize) {
    float opacity=hud_color[layer].a;
    if(opacity<=0.0)return 0.0;
    vec4 shape=hud_shape[layer];
    vec2 center=local-shape.xy*stepSize, extent=shape.zw*stepSize;
    if(any(lessThan(center,-extent)) || any(greaterThan(center,12.0+extent)))return 0.0;
    const float d=0.70710678;
    const vec2 directions[8]=vec2[8](vec2(1,0),vec2(d,d),vec2(0,1),vec2(-d,d),
        vec2(-1,0),vec2(-d,-d),vec2(0,-1),vec2(d,-d));
    float softness=hud_softness[layer],uncovered=1.0;
    for(int ring=0;ring<(softness>0.0?3:1);++ring) {
        float radius=1.0-softness*float(ring)/3.0;
        float weight=ring==0?1.0-0.85*softness:(ring==1?0.30:0.55)*softness;
        for(int i=0;i<8;++i)
            uncovered*=1.0-opacity*weight*hudHeartTexel(origin,center-directions[i]*radius*extent).a;
    }
    return 1.0-uncovered;
}
)");
    }
    return source;
}
}
