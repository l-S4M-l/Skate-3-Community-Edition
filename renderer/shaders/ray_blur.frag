#version 450
// SPDX-License-Identifier: GPL-3.0-only
// HOST ==== ray tracing ==== (research/RAY_TRACING.md; vk_renderer.cpp record_rays) ray_light.frag's 4 x 4 blocks added up: across, then down.
// Five pixels with weights 1/2 1 1 1 1/2 hold each of the block's four directions once. Only pixels of the same surface count: the depth a
// plane has there (in this projection a plane's depth is straight across the screen) against the one that is there.
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(set = 2, binding = 3) uniform sampler2D source;
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size;
    uvec4 what; // y the axis: 0 across, 1 down (the last: its w is the pixel's distance, for map.frag s3_read_rays)
} pc;
layout(location = 0) out vec4 result;

void main() {
    const ivec2 px = ivec2(gl_FragCoord.xy), last = ivec2(pc.size.xy) - 1, axis = pc.what.y == 0u ? ivec2(1, 0) : ivec2(0, 1);
    const float here = texelFetch(scene_depth, px, 0).r;
    if (here <= 1e-6) { result = vec4(1.0, 1.0, 1.0, 1e6); return; }
    float depth[5];
    for (int k = 0; k < 5; ++k) depth[k] = texelFetch(scene_depth, clamp(px + axis * (k - 2), ivec2(0), last), 0).r;
    const float slope = abs(depth[3] - here) < abs(here - depth[1]) ? depth[3] - here : here - depth[1];
    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int k = 0; k < 5; ++k) {
        const float off = abs(depth[k] - (here + slope * float(k - 2))) / here;
        const float w = (k == 0 || k == 4 ? 0.5 : 1.0) * clamp(1.5 - off * 150.0, 0.0, 1.0);
        sum += w * texelFetch(source, clamp(px + axis * (k - 2), ivec2(0), last), 0).rgb;
        weights += w;
    }
    const vec2 clip = gl_FragCoord.xy / pc.size.xy * 2.0 - 1.0;
    result = vec4(sum / max(weights, 1e-3), 1.0 / (pc.clip_to_world * vec4(clip, here, 1.0)).w);
}
