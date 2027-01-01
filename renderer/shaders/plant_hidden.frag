#version 450
// SPDX-License-Identifier: GPL-3.0-only
// HOST: the scene's depth (reverse-Z, 0 = the sky) at 240 x 135, the farthest of each block: visibility.hpp SeenDepth finds the plants
// that lie behind everything with it.
layout(binding = 0) uniform sampler2D scene_depth;
layout(push_constant) uniform Push { ivec2 full, small; } pc; // sizes in pixels
layout(location = 0) out float farthest;
void main() {
    const ivec2 px = ivec2(gl_FragCoord.xy), from = px * pc.full / pc.small, to = min(((px + 1) * pc.full + pc.small - 1) / pc.small, pc.full);
    farthest = 1.0;
    for (int y = from.y; y < to.y; y += 2) for (int x = from.x; x < to.x; x += 2) {
        const vec4 d = textureGather(scene_depth, (vec2(x, y) + 1.0) / vec2(pc.full));
        farthest = min(farthest, min(min(d.x, d.y), min(d.z, d.w)));
    }
}
