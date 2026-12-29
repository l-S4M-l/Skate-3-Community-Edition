#version 450
// SPDX-License-Identifier: GPL-3.0-only
// HOST ==== ray tracing ==== (research/RAY_TRACING.md) ray_bounce.frag's few paths a pixel made even: what.x the step between the 5 x 5 pixels read
// (1, 2, 4, 8 one after another reach 60 pixels across), each counted by how far it lies from this pixel's own plane and how alike it faces;
// what.x 0: the half-size result brought to the picture's size, from the four round each pixel that lie on its plane.
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(set = 2, binding = 3) uniform sampler2D source; // rgb the light, a the pixel's distance (half size)
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size;
    uvec4 what;
} pc;
layout(location = 0) out vec4 result;

vec3 ray_at(vec2 full) { // the view ray through a pixel of the picture, as long as makes `distance` 1
    const vec4 p = pc.clip_to_world * vec4(full / pc.size.xy * 2.0 - 1.0, 1.0, 1.0);
    return p.xyz; // (depth = near / distance: p.w = 1 / distance, and p.xyz does not change with it)
}
vec3 place_half(ivec2 px, out vec4 texel) {
    texel = texelFetch(source, clamp(px, ivec2(0), textureSize(source, 0) - 1), 0);
    return ray_at(vec2(px) * 2.0 + 0.5) * texel.a;
}
// The place of a pixel of the picture, by the depth itself (a half float's distance steps bend a far wall); outside it: as far as can be
vec3 place_whole(ivec2 px) {
    const bool outside = any(lessThan(px, ivec2(0))) || any(greaterThanEqual(px, ivec2(pc.size.xy)));
    const vec4 p = pc.clip_to_world * vec4((vec2(px) + 0.5) / pc.size.xy * 2.0 - 1.0, outside ? 1e-7 : max(texelFetch(scene_depth, px, 0).r, 1e-7), 1.0);
    return p.xyz / p.w;
}
vec3 facing(vec3 p, ivec2 px) {
    const vec3 r = place_whole(px + ivec2(1, 0)) - p, l = p - place_whole(px - ivec2(1, 0));
    const vec3 d = place_whole(px + ivec2(0, 1)) - p, u = p - place_whole(px - ivec2(0, 1));
    return normalize(cross(dot(d, d) < dot(u, u) ? d : u, dot(r, r) < dot(l, l) ? r : l));
}

void main() {
    const ivec2 px = ivec2(gl_FragCoord.xy);
    vec4 here;
    if (pc.what.x == 0u) {
        const float depth = texelFetch(scene_depth, px, 0).r;
        result = vec4(0.0);
        if (depth <= 1e-6) return;
        const float distance = 1.0 / (pc.clip_to_world * vec4(gl_FragCoord.xy / pc.size.xy * 2.0 - 1.0, depth, 1.0)).w;
        const vec2 at = gl_FragCoord.xy * 0.5 - 0.5, f = fract(at);
        const ivec2 base = ivec2(floor(at));
        vec3 sum = vec3(0.0);
        float weights = 0.0;
        for (int k = 0; k < 4; ++k) {
            const ivec2 o = ivec2(k & 1, k >> 1);
            const vec4 t = texelFetch(source, clamp(base + o, ivec2(0), textureSize(source, 0) - 1), 0);
            if (t.a >= 5e4) continue; // the sky
            const float w = ((o.x == 0 ? 1.0 - f.x : f.x) * (o.y == 0 ? 1.0 - f.y : f.y) + 0.02) / (0.002 + abs(t.a - distance) / distance);
            sum += t.rgb * w;
            weights += w;
        }
        if (weights > 0.0) result = vec4(sum / weights, 1.0); // (else a 0: something thin before the sky, that no path started on)
        return;
    }
    place_half(px, here);
    result = here;
    if (here.a >= 5e4) return;
    const ivec2 whole = min(px * 2, ivec2(pc.size.xy) - 1); // (the pixel it was traced from)
    const vec3 p = place_whole(whole), n = facing(p, whole);
    const float kernel[3] = float[3](0.375, 0.25, 0.0625);
    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int y = -2; y <= 2; ++y)
        for (int x = -2; x <= 2; ++x) {
            vec4 t;
            const vec3 q = place_half(px + ivec2(x, y) * int(pc.what.x), t);
            if (t.a >= 5e4) continue;
            const float w = kernel[abs(x)] * kernel[abs(y)] * exp(-abs(dot(n, q - p)) / (0.006 * here.a + 0.01));
            sum += t.rgb * w;
            weights += w;
        }
    result = vec4(sum / max(weights, 1e-5), here.a);
}
