#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST ==== ray tracing ==== (research/RAY_TRACING.md) ray_bounce.frag's and ray_glow.frag's few rays a pixel made even: what.x the step between the 3 x 3
// pixels read (1, 2, 4, 8 and 8 once more, + 256 for that last one: the hill that 5 x 5 at 1, 2, 4, 8 makes, by 45 pixels, not 100), each counted by how far
// it lies from this pixel's own plane; what.x 0: the half-size result brought to the picture's size, from the four round each pixel that lie on its plane.
// `pair`: the paths' light and the glowing things' at once (their pixels' places, so their weights, are the same).
layout(constant_id = 0) const bool pair = false;
layout(constant_id = 1) const bool five = false; // ==== squeeze ==== 5 x 5 pixels a step, as before (vk_renderer.cpp perf_ray_steps off)
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(set = 2, binding = 3) uniform sampler2D source; // rgb the light, a the pixel's distance (half size)
layout(set = 2, binding = 7) uniform sampler2D source_glow;
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size; // z each() (ray_part.glsl)
    uvec4 what;
} pc;
layout(location = 0) out vec4 result;
layout(location = 1) out vec4 result_glow;
#include "ray_part.glsl"

vec2 clip_of(ivec2 px) { return (vec2(px) + 0.5) / pc.size.xy * 2.0 - 1.0; }
// The place of a pixel of the picture, by the depth itself (a half float's distance steps bend a far wall); outside it: as far as can be.
// `flat_`: clip_to_world of the pixel at depth 0 (a pixel on is another column's step, no whole product again)
vec3 place_whole(ivec2 px, vec4 flat_) {
    const bool outside = any(lessThan(px, ivec2(0))) || any(greaterThanEqual(px, ivec2(pc.size.xy)));
    const vec4 p = flat_ + pc.clip_to_world[2] * (outside ? 1e-7 : max(texelFetch(scene_depth, px, 0).r, 1e-7));
    return p.xyz / p.w;
}

void main() {
    const ivec2 px = ivec2(gl_FragCoord.xy), last = (ivec2(pc.size.xy) + each() - 1) / each() - 1;
    result = result_glow = vec4(0.0);
    if (pc.what.x == 0u) {
        const float depth = texelFetch(scene_depth, px, 0).r;
        if (depth <= 1e-6) return;
        const float distance = 1.0 / (pc.clip_to_world * vec4(gl_FragCoord.xy / pc.size.xy * 2.0 - 1.0, depth, 1.0)).w;
        const vec2 at = gl_FragCoord.xy / float(each()) - 0.5, f = fract(at);
        const ivec2 base = ivec2(floor(at));
        vec3 sum = vec3(0.0), sum_glow = vec3(0.0);
        float weights = 0.0;
        for (int k = 0; k < 4; ++k) {
            const ivec2 o = ivec2(k & 1, k >> 1), q = clamp(base + o, ivec2(0), last);
            const vec4 t = texelFetch(source, q, 0);
            if (t.a >= 5e4) continue; // the sky
            const float w = ((o.x == 0 ? 1.0 - f.x : f.x) * (o.y == 0 ? 1.0 - f.y : f.y) + 0.1) / (0.002 + abs(t.a - distance) / distance);
            sum += t.rgb * w;
            if (pair) sum_glow += texelFetch(source_glow, q, 0).rgb * w;
            weights += w;
        }
        if (weights > 0.0) result = vec4(sum / weights, 1.0), result_glow = vec4(sum_glow / weights, 1.0); // (else a 0: something thin before the sky, that no path started on)
        return;
    }
    const vec4 here = texelFetch(source, px, 0);
    result = here;
    if (pair) result_glow = texelFetch(source_glow, px, 0);
    if (here.a >= 5e4) return;
    const ivec2 whole = whole_of(px); // (the pixel it was traced from)
    if (!five) {
        // On a plane 1 / distance (the depth itself, but for the near plane) is straight across the screen: how much of itself it changes by in a pixel, on each axis toward
        // the neighbour nearer in depth. Two looks for the five depths: x left, y itself, z above; then x below, z to the right (none outside the picture).
        const vec2 full = 1.0 / vec2(textureSize(scene_depth, 0)), texel = 1.0 / vec2(textureSize(source, 0));
        const vec4 before = textureGather(scene_depth, vec2(whole) * full), after = textureGather(scene_depth, vec2(whole + 1) * full);
        const vec2 on = mix(after.zx - before.y, vec2(1e9), equal(whole + 1, ivec2(pc.size.xy))), back = mix(before.y - before.xz, vec2(1e9), equal(whole, ivec2(0)));
        const vec2 slope = mix(on, back, lessThan(abs(back), abs(on))) / before.y;
        // What lies `off` in distance from where the plane is, x upright: metres off the plane itself (the camera's distance to it over the pixel's)
        const vec2 tilt = slope * pc.size.xy * 0.5, sideways = tilt / vec2(length(pc.clip_to_world[0].xyz), length(pc.clip_to_world[1].xyz));
        const float ahead = 1.0 - dot(clip_of(whole), tilt), upright = inversesqrt(ahead * ahead + dot(sideways, sideways));
        const float distance = 1.0 / (before.y * pc.clip_to_world[2].w), narrow = -upright / (0.006 * here.a + 0.01), step_ = float(pc.what.x & 255u);
        const vec2 along = float(each()) * step_ * slope, border = vec2(last) + 0.5;
        const float side = pc.what.x > 255u ? 1.0 : 0.5; // 1 2 1; the last 1 1 1: the hills of the steps before side by side, flat on top
        vec3 sum = here.rgb, sum_glow = result_glow.rgb;
        float weights = 1.0;
        // (the sampler takes the nearest: the same pixel as a fetch. No loop, and no way round a read: the card asks for all sixteen at once, not for each when the one before has come)
#define LOOK(x, y, share) { \
            const vec2 o = vec2(x, y), q = clamp(gl_FragCoord.xy + o * step_, vec2(0.5), border) * texel; \
            const vec4 t = textureLod(source, q, 0.0); \
            const float w = share * exp(abs(t.a * (1.0 + dot(o, along)) - distance) * narrow) * float(t.a < 5e4); \
            sum += t.rgb * w; \
            if (pair) sum_glow += textureLod(source_glow, q, 0.0).rgb * w; \
            weights += w; }
        LOOK(-1, -1, side * side)
        LOOK(0, -1, side)
        LOOK(1, -1, side * side)
        LOOK(-1, 0, side)
        LOOK(1, 0, side)
        LOOK(-1, 1, side * side)
        LOOK(0, 1, side)
        LOOK(1, 1, side * side)
        result = vec4(sum / weights, here.a);
        if (pair) result_glow = vec4(sum_glow / weights, here.a);
        return;
    }
    const vec4 flat_ = pc.clip_to_world * vec4(clip_of(whole), 0.0, 1.0), right = pc.clip_to_world[0] * (2.0 / pc.size.x), down = pc.clip_to_world[1] * (2.0 / pc.size.y);
    const vec3 p = place_whole(whole, flat_);
    const vec3 r = place_whole(whole + ivec2(1, 0), flat_ + right) - p, l = p - place_whole(whole - ivec2(1, 0), flat_ - right);
    const vec3 d = place_whole(whole + ivec2(0, 1), flat_ + down) - p, u = p - place_whole(whole - ivec2(0, 1), flat_ - down);
    const vec3 n = normalize(cross(dot(d, d) < dot(u, u) ? d : u, dot(r, r) < dot(l, l) ? r : l));
    // How far off the plane through p a pixel at `distance` along its view ray lies: distance x (n . ray) - n . p, and n . ray is straight across the picture
    // (depth = near / distance, so clip_to_world's xyz does not change with it: the ray as long as makes the distance 1)
    const int step_ = int(pc.what.x);
    const vec4 ray = pc.clip_to_world * vec4(clip_of(whole), 1.0, 1.0);
    const float plane = dot(n, p), along = dot(n, ray.xyz), along_x = float(each() * step_) * dot(n, right.xyz), along_y = float(each() * step_) * dot(n, down.xyz);
    const float narrow = -1.0 / (0.006 * here.a + 0.01);
    const float kernel[3] = float[3](0.375, 0.25, 0.0625);
    vec3 sum = vec3(0.0), sum_glow = vec3(0.0);
    float weights = 0.0;
    for (int y = -2; y <= 2; ++y)
        for (int x = -2; x <= 2; ++x) {
            const ivec2 q = clamp(px + ivec2(x, y) * step_, ivec2(0), last);
            const vec4 t = texelFetch(source, q, 0);
            if (t.a >= 5e4) continue;
            const float w = kernel[abs(x)] * kernel[abs(y)] * exp(abs(t.a * (along + float(x) * along_x + float(y) * along_y) - plane) * narrow);
            sum += t.rgb * w;
            if (pair) sum_glow += texelFetch(source_glow, q, 0).rgb * w;
            weights += w;
        }
    result = vec4(sum / max(weights, 1e-5), here.a);
    if (pair) result_glow = vec4(sum_glow / max(weights, 1e-5), here.a);
}
