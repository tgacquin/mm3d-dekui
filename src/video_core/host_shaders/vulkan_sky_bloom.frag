// SPDX-License-Identifier: GPL-2.0-or-later
#version 450 core

layout(location = 0) out vec4 color;
layout(set = 0, binding = 0) uniform sampler2D scene;
layout(set = 0, binding = 1) uniform sampler2D depth;
layout(set = 0, binding = 2) uniform sampler2D reference;
layout(push_constant) uniform Params {
    vec2 extent;
    vec2 origin;
    float mode;
    float gridWidth;
    float gridHeight;
};

ivec2 sourcePixel(ivec2 cell) {
    return ivec2(origin) + (2 * cell + 1) * ivec2(extent) / (2 * ivec2(gridWidth, gridHeight));
}

uvec3 depthBytes(ivec2 pixel) {
    uint bits = uint(round(texelFetch(depth, pixel, 0).r * 16777215.0));
    return (uvec3(bits) >> uvec3(0, 8, 16)) & 255u;
}

vec3 visibleHighlight(ivec2 cell) {
    ivec2 record = ivec2(2 * cell.x, cell.y);
    ivec2 pixel = sourcePixel(cell);
    uvec3 before = uvec3(round(texelFetch(reference, record + ivec2(1, 0), 0).rgb * 255.0));
    if (any(notEqual(before, depthBytes(pixel)))) return vec3(0.0);
    // A translucent foreground draw can cover sky without writing depth.
    vec3 sky = texelFetch(reference, record, 0).rgb;
    vec3 current = texelFetch(scene, pixel, 0).rgb;
    vec3 delta = abs(current - sky);
    float coverage = 1.0 - smoothstep(0.01, 0.08, max(delta.r, max(delta.g, delta.b)));
    return sky * coverage * smoothstep(0.62, 0.94, dot(sky, vec3(0.2126, 0.7152, 0.0722)));
}

void main() {
    ivec2 dst = ivec2(gl_FragCoord.xy);
    if (mode == 0.0) {
        ivec2 pixel = sourcePixel(ivec2(dst.x / 2, dst.y));
        // Adjacent RGB8 texels retain the sky color and its full 24-bit depth.
        color = vec4((dst.x & 1) == 0 ? texelFetch(scene, pixel, 0).rgb :
                                        vec3(depthBytes(pixel)) / 255.0, 1.0);
    } else {
        ivec2 first = dst * 2;
        color = vec4(0.25 * (visibleHighlight(first) + visibleHighlight(first + ivec2(1, 0)) +
                             visibleHighlight(first + ivec2(0, 1)) + visibleHighlight(first + 1)), 1.0);
    }
}
