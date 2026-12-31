#version 450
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
    vec4 size;  // xy the picture in pixels
    uvec4 what; // w the most frames counted, 0: there is no last frame; z (pair) as w for the glow
} pc;
layout(location = 0) out vec4 result; // rgb the light, a the distance; the lowest 6 bits of a: how many frames are in it
layout(location = 1) out vec4 result_glow;

float with_count(float distance, uint frames) { return uintBitsToFloat((floatBitsToUint(distance) & ~63u) | min(frames, 63u)); }
vec4 added(vec4 sum, float frames, vec3 now, float distance, uint most) {
    if (most == 0u || sum.a < 0.05) return vec4(now, with_count(distance, 1u));
    const float count = min(frames / sum.a + 1.0, float(most));
    return vec4(mix(sum.rgb / sum.a, now, 1.0 / count), with_count(distance, uint(count + 0.5)));
}

void main() {
    const ivec2 px = ivec2(gl_FragCoord.xy), last = textureSize(source, 0) - 1;
    const vec4 now = texelFetch(source, px, 0);
    const vec3 now_glow = pair ? texelFetch(source_glow, px, 0).rgb : vec3(0.0);
    const float slope = min(max(abs(texelFetch(source, min(px + ivec2(1, 0), last), 0).a - now.a), abs(texelFetch(source, min(px + ivec2(0, 1), last), 0).a - now.a)), 0.12 * now.a);
    result = vec4(now.rgb, with_count(now.a, 1u));
    result_glow = vec4(now_glow, with_count(now.a, 1u));
    if (now.a >= 5e4 || (pc.what.w | (pair ? pc.what.z : 0u)) == 0u) return;
    const ivec2 whole = min(px * 2, ivec2(pc.size.xy) - 1);
    const vec4 h = pc.clip_to_last * vec4((vec2(whole) + 0.5) / pc.size.xy * 2.0 - 1.0, max(texelFetch(scene_depth, whole, 0).r, 1e-7), 1.0);
    if (h.w <= 0.0) return;
    const float distance = h.w * now.a; // from the last frame's camera
    const vec2 at = ((h.xy / h.w * 0.5 + 0.5) * pc.size.xy - 0.5) * 0.5, f = fract(at);
    const ivec2 base = ivec2(floor(at));
    vec4 sum = vec4(0.0), sum_glow = vec4(0.0);
    float frames = 0.0, frames_glow = 0.0;
    for (int k = 0; k < 4; ++k) {
        const ivec2 o = ivec2(k & 1, k >> 1), q = base + o;
        if (any(lessThan(q, ivec2(0))) || any(greaterThan(q, last))) continue;
        const float w = (o.x == 0 ? 1.0 - f.x : f.x) * (o.y == 0 ? 1.0 - f.y : f.y), far = 0.015 * distance + 0.03 + 1.5 * slope;
        const vec4 t = texelFetch(history, q, 0);
        if (abs(t.a - distance) <= far) {
            sum += vec4(t.rgb, 1.0) * w;
            frames += float(floatBitsToUint(t.a) & 63u) * w;
        }
        if (!pair) continue;
        const vec4 g = texelFetch(history_glow, q, 0);
        if (abs(g.a - distance) > far) continue;
        sum_glow += vec4(g.rgb, 1.0) * w;
        frames_glow += float(floatBitsToUint(g.a) & 63u) * w;
    }
    result = added(sum, frames, now.rgb, now.a, pc.what.w);
    if (pair) result_glow = added(sum_glow, frames_glow, now_glow, now.a, pc.what.z);
}
