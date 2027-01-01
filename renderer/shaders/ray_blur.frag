#version 450
// SPDX-License-Identifier: GPL-3.0-only
// HOST ==== ray tracing ==== (research/RAY_TRACING.md; vk_renderer.cpp record_rays) ray_light.frag's 4 x 4 blocks added up: across, then down.
// Five pixels with weights 1/2 1 1 1 1/2 hold each of the block's four directions once. Only pixels of the same surface count: the depth a
// plane has there (in this projection a plane's depth is straight across the screen) against the one that is there.
// ==== squeeze ==== what.y 2: both in one go (vk_renderer.cpp perf_ray_blur_once), the same weights but for the four corners' quarters: a half for two opposite ones, so
// that seven looks of four pixels each hold them all: seven for the depths, seven for the three lights, which ray_light.frag packs in a.
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(set = 2, binding = 3) uniform sampler2D source;
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size;
    uvec4 what; // y the axis: 0 across, 1 down (the last: its w is the pixel's distance, for map.frag s3_read_rays), 2 both at once, 3 the distance alone (no light was traced), 4 the reflections'
} pc;
layout(constant_id = 2) const uint WAY = 9u; // the what.y this program is drawn with, so that it holds no other's code (9: any)
uint way() { return WAY == 9u ? pc.what.y : WAY; }
layout(location = 0) out vec4 result;

void at_once() {
    const vec2 texel = 1.0 / vec2(textureSize(source, 0));
    // seven 2 x 2: where the middle of each lies, and its pixels' weights as a look gives them: (left, lower), (right, lower), (right, upper), (left, upper)
    const vec2 middle[7] = vec2[7](vec2(0.5, 0.5), vec2(-1.5, 0.5), vec2(0.5, -1.5), vec2(-1.5, -1.5), vec2(1.5, -0.5), vec2(-0.5, 1.5), vec2(1.5, 1.5));
    const vec4 share[7] = vec4[7](vec4(1.0), vec4(0.5, 1.0, 1.0, 0.5), vec4(1.0, 1.0, 0.5, 0.5), vec4(0.5, 1.0, 0.5, 0.5), vec4(0.0, 0.5, 0.5, 0.0), vec4(0.5, 0.5, 0.0, 0.0), vec4(0.5, 0.5, 0.5, 0.0));
    vec4 depth[7];
    for (int k = 0; k < 7; ++k) depth[k] = textureGather(scene_depth, (gl_FragCoord.xy + middle[k]) * texel);
    const float here = depth[0].w;
    if (here <= 1e-6) { result = vec4(1.0, 1.0, 1.0, 1e6); return; }
    const float after_x = depth[0].z - here, before_x = here - depth[1].z, after_y = depth[0].x - here, before_y = here - depth[2].x;
    const float slope_x = abs(after_x) < abs(before_x) ? after_x : before_x, slope_y = abs(after_y) < abs(before_y) ? after_y : before_y;
    const vec4 dx = vec4(-0.5, 0.5, 0.5, -0.5), dy = vec4(0.5, 0.5, -0.5, -0.5);
    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int k = 0; k < 7; ++k) {
        const vec4 off = abs(depth[k] - (here + slope_x * (middle[k].x + dx) + slope_y * (middle[k].y + dy))) / here;
        const vec4 w = share[k] * clamp(1.5 - off * 150.0, 0.0, 1.0);
        const vec4 all = floor(textureGather(source, (gl_FragCoord.xy + middle[k]) * texel, 3) * 255.0 + 0.5); // r in quarters + 5 x g in quarters + 25 x b in eighths
        const vec4 b = floor((all + 0.5) / 25.0), rest = all - 25.0 * b, g = floor((rest + 0.5) / 5.0);
        sum += vec3(dot(rest - 5.0 * g, w), dot(g, w), dot(b, w));
        weights += dot(w, vec4(1.0));
    }
    result = vec4(sum * vec3(0.25, 0.25, 0.125) / max(weights, 1e-3), 1.0 / (pc.clip_to_world * vec4(gl_FragCoord.xy / pc.size.xy * 2.0 - 1.0, here, 1.0)).w);
}

// ==== ray quality ==== ray_mirror.frag's half-size picture: a rough surface's 16 directions over 4 x 4 of its pixels added up, 5 x 5 with the outer ones by half, on its own plane. What is
// clear (a pane, wet ground: its distance not negative) stays as it is. Here and not in map.frag, which then takes four looks at it, not 25 for every pixel of the world.
ivec2 traced(ivec2 h) { return 2 * h + ivec2((h.x ^ h.y) & 1, h.x & 1); } // ray_mirror.frag's place of it
void reflections() {
    const ivec2 px = ivec2(gl_FragCoord.xy), last = textureSize(source, 0) - 1, own = min(traced(px), ivec2(pc.size.xy) - 1);
    result = texelFetch(source, px, 0);
    if (result.a >= 0.0) return;
    const vec2 full = 1.0 / vec2(textureSize(scene_depth, 0));
    const vec4 before = textureGather(scene_depth, vec2(own) * full), after = textureGather(scene_depth, vec2(own + 1) * full); // (ray_smooth.frag: two looks for five depths)
    const vec2 on = mix(after.zx - before.y, vec2(1e9), equal(own + 1, ivec2(pc.size.xy))), back = mix(before.y - before.xz, vec2(1e9), equal(own, ivec2(0)));
    const vec2 slope = mix(on, back, lessThan(abs(back), abs(on)));
    const float near = -pc.clip_to_world[2].w, here = 1.0 / (result.a * near); // (its depth, by the distance that the ray found: at 4x the picture's is another sample's)
    vec4 sum = vec4(result.rgb, 1.0);
    for (int k = 0; k < 25; ++k) {
        if (k == 12) continue;
        const ivec2 o = ivec2(k % 5, k / 5) - 2;
        const vec4 t = texelFetch(source, clamp(px + o, ivec2(0), last), 0);
        if (t.a >= 0.0) continue;
        const float off = abs(1.0 / (t.a * near) - (here + dot(slope, vec2(traced(px + o) - own)))) / here;
        const float w = (abs(o.x) == 2 ? 0.5 : 1.0) * (abs(o.y) == 2 ? 0.5 : 1.0) * clamp(2.0 - off * 100.0, 0.0, 1.0);
        sum += vec4(t.rgb, 1.0) * w;
    }
    result.rgb = sum.rgb / sum.a;
}

void main() {
    if (way() == 2u) { at_once(); return; }
    if (way() == 4u) { reflections(); return; }
    if (way() == 3u) {
        const float depth = texelFetch(scene_depth, ivec2(gl_FragCoord.xy), 0).r;
        result = vec4(1.0, 1.0, 1.0, depth <= 1e-6 ? 1e6 : 1.0 / (pc.clip_to_world * vec4(gl_FragCoord.xy / pc.size.xy * 2.0 - 1.0, depth, 1.0)).w);
        return;
    }
    const ivec2 px = ivec2(gl_FragCoord.xy), last = ivec2(pc.size.xy) - 1, axis = way() == 0u ? ivec2(1, 0) : ivec2(0, 1);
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
