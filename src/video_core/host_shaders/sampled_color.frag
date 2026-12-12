// SPDX-License-Identifier: GPL-2.0-or-later
//? #version 330
precision highp float;

layout(location = 0) in vec2 texcoord;
layout(location = 0) out vec4 color;
layout(binding = 0) uniform highp sampler2D source_texture;

void main() {
    color = textureLod(source_texture, texcoord, 0.0);
}
