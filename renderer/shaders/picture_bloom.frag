#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// ==== picture bloom ==== (HOST, Community Edition; not TU3) the Graphics Overhaul's Bloom (vk_renderer.cpp record_picture_bloom; research/OVERHAUL_BLOOM.md).
// The filters: Jimenez, "Next Generation Post Processing in Call of Duty: Advanced Warfare" (SIGGRAPH 2014), 13 taps down, a 3 x 3 tent up. Stages:
//  0  the scene -> level 0 (half size): its bright light, each group of taps weighted by 1 / (1 + its brightness), so a tiny bright pixel does not flicker,
//     times level 0's weight (so each level holds that much, and what stage 2 leaves in level 0 is the whole glow);
//  1  level n - 1 -> level n;
//  2  level n + 1 -> level n, added to it (the blend), times what it counts for beside level n;
//  3  the scene and the glow over it, in light, back through the tone curve, for the game's own last colour step.
#include "picture_bloom.glsl"
layout(binding = 0) uniform sampler2D source;
layout(binding = 1) uniform sampler2D glow; // stage 3: level 0
layout(push_constant) uniform Push { vec4 target; } pc; // the target's size, the stage, its factor (stage 3: the strength)
layout(location = 0) out vec4 result;

vec3 light_of(vec3 c) { return vec3(picture_bloom_light(c.r), picture_bloom_light(c.g), picture_bloom_light(c.b)); }
float brightest(vec3 c) { return max(c.r, max(c.g, c.b)); }
vec3 bright(vec3 shown) {
    const vec3 light = light_of(shown);
    return light * picture_bloom_share(brightest(light));
}
vec3 tap(vec2 uv) { const vec3 c = textureLod(source, uv, 0.0).rgb; return pc.target.z < 0.5 ? bright(c) : c; }
vec3 tent(sampler2D image, vec2 uv) {
    const vec2 t = 1.0 / vec2(textureSize(image, 0));
    vec3 c = textureLod(image, uv, 0.0).rgb * 4.0;
    c += (textureLod(image, uv + vec2(t.x, 0.0), 0.0).rgb + textureLod(image, uv - vec2(t.x, 0.0), 0.0).rgb +
          textureLod(image, uv + vec2(0.0, t.y), 0.0).rgb + textureLod(image, uv - vec2(0.0, t.y), 0.0).rgb) * 2.0;
    c += textureLod(image, uv + t, 0.0).rgb + textureLod(image, uv - t, 0.0).rgb + textureLod(image, uv + vec2(t.x, -t.y), 0.0).rgb + textureLod(image, uv + vec2(-t.x, t.y), 0.0).rgb;
    return c / 16.0;
}

void main() {
    const vec2 uv = gl_FragCoord.xy / pc.target.xy;
    const int stage = int(pc.target.z + 0.5);
    if (stage == 2) { result = vec4(tent(source, uv) * pc.target.w, 0.0); return; }
    if (stage == 3) {
        const vec4 scene = texelFetch(source, ivec2(gl_FragCoord.xy), 0);
        // only what is brighter than the pixel's own share of it: a wide bright wall or sky gets no brighter by its own light
        const vec3 over = max(tent(glow, uv) - bright(scene.rgb), vec3(0.0)), add = over * picture_bloom_kept(brightest(over)) * pc.target.w;
        const vec3 light = light_of(scene.rgb) + add;
        vec3 shown = vec3(picture_bloom_shown(light.r), picture_bloom_shown(light.g), picture_bloom_shown(light.b));
        // under half an 8-bit step of noise either way: a wide soft glow without bands; where nothing is added the pixel comes out as it went in
        const float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
        shown = mix(scene.rgb, max(shown + noise * (0.98 / 255.0), scene.rgb), greaterThan(add, vec3(0.0)));
        result = vec4(shown, scene.a); // (the alpha: Skate 1's bloom weight)
        return;
    }
    const vec2 t = 1.0 / vec2(textureSize(source, 0));
    const vec3 a = tap(uv + t * vec2(-2.0, -2.0)), b = tap(uv + t * vec2(0.0, -2.0)), c = tap(uv + t * vec2(2.0, -2.0));
    const vec3 d = tap(uv + t * vec2(-2.0, 0.0)), e = tap(uv), f = tap(uv + t * vec2(2.0, 0.0));
    const vec3 g = tap(uv + t * vec2(-2.0, 2.0)), h = tap(uv + t * vec2(0.0, 2.0)), i = tap(uv + t * vec2(2.0, 2.0));
    const vec3 j = tap(uv + t * vec2(-1.0, -1.0)), k = tap(uv + t * vec2(1.0, -1.0)), l = tap(uv + t * vec2(-1.0, 1.0)), m = tap(uv + t * vec2(1.0, 1.0));
    // the four corner boxes count 0.125 each, the middle one 0.5
    const vec3 box[5] = vec3[5]((a + b + d + e) * 0.25, (b + c + e + f) * 0.25, (d + e + g + h) * 0.25, (e + f + h + i) * 0.25, (j + k + l + m) * 0.25);
    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int n = 0; n < 5; ++n) {
        const float w = (n == 4 ? 0.5 : 0.125) * (stage == 0 ? 1.0 / (1.0 + brightest(box[n]) / picture_bloom_white) : 1.0);
        sum += box[n] * w;
        weights += w;
    }
    result = vec4(sum / weights * pc.target.w, 1.0);
}
