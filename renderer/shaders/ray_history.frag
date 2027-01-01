#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST ==== ray tracing ==== (research/RAY_TRACING.md; user 2026-12-29, a dark tunnel by Path Tracing: "this is rlly bad looking") the few paths a pixel
// of this frame added to those of the frames before: where the pixel's place stood in the last frame's picture, if that picture has the same place
// there (by its distance), else begun anew. Everything still is found again exactly; what moves finds nothing and begins anew.
// `pair`: the paths' light and the glowing things' at once (ray_smooth.frag).
layout(constant_id = 0) const bool pair = false;
layout(set = 2, binding = 3) uniform sampler2D source;  // rgb this frame's light, a the pixel's distance (half size)
layout(set = 2, binding = 6) uniform sampler2D history; // the last result of this pass
layout(set = 2, binding = 7) uniform sampler2D source_glow;
layout(set = 2, binding = 8) uniform sampler2D history_glow;
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(push_constant) uniform Push {
    mat4 clip_to_last; // this frame's clip -> the last one's, x (1 / this frame's distance)
    vec4 camera;
    vec4 size;  // xy the picture in pixels, z each() (ray_part.glsl)
    uvec4 what; // w the most frames counted, 0: there is no last frame; z (pair) as w for the glow
} pc;
#include "ray_part.glsl"
layout(location = 0) out vec4 result; // rgb the light, a the distance; the lowest 6 bits of a: how many frames it has been there, up to 63
layout(location = 1) out vec4 result_glow;

float with_count(float distance, uint frames) { return uintBitsToFloat((floatBitsToUint(distance) & ~63u) | min(frames, 63u)); }
vec4 added(vec4 sum, float frames, vec3 now, float distance, uint most) {
    if (most == 0u || sum.a < 0.05) return vec4(now, with_count(distance, 1u));
    const float count = min(frames / sum.a + 1.0, 63.0); // (counted on past `most`, for ray_bounce.frag REST: a light that has settled long ago needs new rays less often)
    return vec4(mix(sum.rgb / sum.a, now, 1.0 / min(count, float(most))), with_count(distance, uint(count + 0.5)));
}

void main() {
    const ivec2 px = ivec2(gl_FragCoord.xy), last = (ivec2(pc.size.xy) + each() - 1) / each() - 1;
    const vec4 now = texelFetch(source, px, 0);
    const vec3 now_glow = pair ? texelFetch(source_glow, px, 0).rgb : vec3(0.0);
    result = vec4(now.rgb, with_count(now.a, 1u));
    result_glow = vec4(now_glow, with_count(now.a, 1u));
    if (now.a >= 5e4 || (pc.what.w | (pair ? pc.what.z : 0u)) == 0u) return;
    const ivec2 whole = whole_of(px);
    // how far the distance goes from one of these pixels to the next on this pixel's own plane, each way toward the neighbour nearer in depth (ray_smooth.frag). By the light's own
    // neighbours a pixel beside a post took the post's light.
    const vec2 full = 1.0 / vec2(textureSize(scene_depth, 0));
    const vec4 before = textureGather(scene_depth, vec2(whole) * full), after = textureGather(scene_depth, vec2(whole + 1) * full);
    const vec2 on = mix(abs(after.zx - before.y), vec2(1e9), equal(whole + 1, ivec2(pc.size.xy))), back = mix(abs(before.y - before.xz), vec2(1e9), equal(whole, ivec2(0))), near = min(on, back);
    const float slope = min(max(near.x, near.y) / max(before.y, 1e-7) * float(each()), 0.12) * now.a;
    const vec4 h = pc.clip_to_last * vec4((vec2(whole) + 0.5) / pc.size.xy * 2.0 - 1.0, max(texelFetch(scene_depth, whole, 0).r, 1e-7), 1.0);
    if (h.w <= 0.0) return;
    const float distance = h.w * now.a; // from the last frame's camera
    const vec2 at = vec2(px) + ((h.xy / h.w * 0.5 + 0.5) * pc.size.xy - 0.5 - vec2(whole)) / float(each()), f = fract(at); // (how far its place has moved)
    const ivec2 base = ivec2(floor(at));
    vec4 sum = vec4(0.0), sum_glow = vec4(0.0);
    float frames = 0.0, frames_glow = 0.0;
    // (no loop, and no way round a read: the card asks for all eight at once, not for each when the one before has come)
    const float far = 0.015 * distance + 0.03 + 1.5 * slope;
#define KEPT(x, y, weight) { \
        const ivec2 q = base + ivec2(x, y), q_in = clamp(q, ivec2(0), last); \
        const float w = q == q_in ? weight : 0.0; \
        const vec4 t = texelFetch(history, q_in, 0), g = pair ? texelFetch(history_glow, q_in, 0) : vec4(0.0); \
        const bool own = abs(t.a - distance) <= far, own_glow = pair && abs(g.a - distance) <= far; \
        sum += mix(vec4(0.0), vec4(t.rgb, 1.0) * w, bvec4(own)); \
        frames += mix(0.0, float(floatBitsToUint(t.a) & 63u) * w, own); \
        sum_glow += mix(vec4(0.0), vec4(g.rgb, 1.0) * w, bvec4(own_glow)); \
        frames_glow += mix(0.0, float(floatBitsToUint(g.a) & 63u) * w, own_glow); }
    KEPT(0, 0, (1.0 - f.x) * (1.0 - f.y))
    KEPT(1, 0, f.x * (1.0 - f.y))
    KEPT(0, 1, (1.0 - f.x) * f.y)
    KEPT(1, 1, f.x * f.y)
    result = added(sum, frames, now.rgb, now.a, pc.what.w);
    if (pair) result_glow = added(sum_glow, frames_glow, now_glow, now.a, pc.what.z);
}
