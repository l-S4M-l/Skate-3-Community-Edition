#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 effects ==== (Classic Look, docs/MODDING.md; the constants: assets/skate1_postfx.hpp skate1_post_constants) Skate 1's post
// effects in the order its PostFX draws them (Render 0x827432E0). Every formula is RECOVERED from the pixel programs inside its default.xex,
// read instruction by instruction; the address stands at each. Stages (pc.target.z), with the image drawn and what `image0` / `image1` are:
//    0  bright pass 0x821129B0       level 0 [0]   the scene
//    1  downsample 0x82112C38        level 1 [0]   level 0 [0]
//    2  blur across 0x82112E38       level 0 [1]   level 0 [0]
//    3  the same                     level 1 [1]   level 1 [0]
//    4  blur down, the same program  level 1 [0]   level 1 [1]
//    5  combine 0x821130E8           level 0 [0]   level 0 [1], level 1 [0]
//    6  composite 0x82115550         full size     the scene, level 0 [0]
//    7  half size 0x821167F8         half [0]      the composite
//    8  blur across + motion 0x82113DF0  half [1]  half [0]
//    9  blur down 0x82113400         half [0]      half [1]
//   10  final 0x82114F40             the scene     the composite, half [0]
//   11  the light meter              32 x 16       level 0 [0], the mean of its alpha (0x8273F028 reads the mean of its smallest level's)
// Every target is 8-bit, as there, so each pass cuts to 0 .. 1. Left out: the shade under the deck (the port draws its own), and what the
// game's values keep off: the mix by the stencil, the film noise (x 0 + 1), the last matrix (identity).
//
// WHAT THE SCENE IMAGE HOLDS. 8 bits a channel, every game's picture before the last x 1.41 (bloom.frag stage 5): Skate 1's programs and sky
// give display values and map.frag divides them by 1.41; Skate 3's and Skate 2's give their tone curve's sqrt(tm / 2), which the x 1.41
// takes to display values. So on every map scene x 1.41, cut at 1, is the 8-bit picture Skate 1's first pass reads, and nothing here is
// turned to linear light. What differs is above white. Skate 1 writes a pixel's bloom weight, luminance / 8 of the uncut value, into the
// scene's alpha: see bloom_weight.
layout(set = 0, binding = 0) uniform sampler2D image0;
layout(set = 0, binding = 1) uniform sampler2D image1;
layout(set = 0, binding = 2) uniform sampler2D scene_depth; // full size, one sample, reverse-Z (0 the sky)
layout(set = 0, binding = 3) uniform sampler2D marks;       // the skater 1 (park_char_mark.frag), read with u.distance.w alone
layout(set = 0, binding = 4) uniform sampler2D grunge;      // CoreX_Grunge
layout(set = 0, binding = 5) uniform sampler2D colour_lut;  // the colour cube, bloom.frag's 1024 x 32 layout
layout(set = 0, binding = 6) uniform sampler2D scene;       // stage 10 in HDR alone: the 8-bit scene
layout(set = 0, binding = 7, std140) uniform Skate1Post {   // assets::Skate1PostConstants
    vec4 scene;       // gain, 1 / brightness, tone curve, hdr
    vec4 bloom;       // threshold, level 0's and level 1's weight, 1 = the scene's alpha is the bloom weight
    vec4 sky;         // the sky's bloom weight, the scene pixels a side of one bloom pixel
    vec4 bloom_step;  // uv: level 0 xy, level 1 zw
    vec4 near_set[5]; // the matrix rows, colour + intensity, post modulate + brightness
    vec4 far_set[5];
    vec4 distance_;   // near, far, the near plane, the mark is there
    vec4 blur;        // from, 1 / length, scale; motion
    vec4 blur_step;   // uv xy, the taps' size, any blur
    vec4 lens;        // adjust xy, powers: warp, vignette
    vec4 lens_scale;  // upscale xy, warp xy
    vec4 grunge_;     // centre xy, radius, 1 / feather
    vec4 finish;      // vignette, colour cube, hard corners: radius, 1 / feather
    vec4 killed_it[3];
    mat4 reproject;
} u;
layout(push_constant) uniform Push { vec4 target; } pc; // the target's width and height, the stage
layout(location = 0) out vec4 result;
#include "hdr_math.glsl"

const vec3 luma = vec3(0.3, 0.6, 0.1);

// ---- the scene
float depth_at(ivec2 px) { return texelFetch(scene_depth, clamp(px, ivec2(0), textureSize(scene_depth, 0) - 1), 0).r; }
float metres(float depth) { return depth > 0.0 ? u.distance_.z / depth : 1e6; }

// Skate 1 has no tone curve: its values above white are light it cuts at the target. HOST: Skate 3's and Skate 2's curve taken back, so a
// highlight weighs as much as it would there (tm = 2 s^2; below white tm = 1 - (1 - x)^2, above it x / 4 + 3 / 4; their light is a square).
vec3 without_tone_curve(vec3 s) {
    const vec3 tm = 2.0 * s * s;
    return sqrt(mix(1.0 - sqrt(max(1.0 - tm, vec3(0.0))), max(4.0 * tm - 3.0, vec3(0.0)), greaterThan(tm, vec3(1.0))));
}
// The scene's alpha in Skate 1: saturate(luminance / 8) of the uncut colour (common_defines.h PS_Fog_Bloom_Tone); the sky's is
// saturate(its colour before the exposure . sky_bloom_intensity) (sky.psh), under what the sun and the lamps' flares put over it.
// u.bloom.w: map.frag wrote it. Else from the colour, HOST: the scene is cut at 1.41, so a surface brighter than that weighs no more than one at it.
float bloom_weight(vec4 s, bool sky) {
    const vec3 shown = u.scene.z != 0.0 ? without_tone_curve(s.rgb) : s.rgb * u.scene.x;
    if (sky) return mix(clamp(dot(shown, u.sky.rgb), 0.0, 1.0), 1.0, u.bloom.w != 0.0 ? s.a : 0.0);
    if (u.bloom.w != 0.0) return s.a;
    return clamp(dot(shown * u.scene.y, luma) / 8.0, 0.0, 1.0);
}

// ---- the bloom
vec3 gaussian9(vec2 uv, vec2 texel) { // 0x82737998: sigma 3 texels, two neighbours by one bilinear tap (bloom.frag's blur)
    const float norm = 1.0 / (3.0 * sqrt(6.28318530718));
    vec3 sum = texture(image0, uv).rgb * norm;
    for (int k = 2; k < 10; k += 2) {
        const float near_ = exp(-float((k - 1) * (k - 1)) / 18.0) * norm, far_ = exp(-float(k * k) / 18.0) * norm;
        const vec2 o = texel * (float(k) - near_ / (near_ + far_));
        sum += (texture(image0, uv + o).rgb + texture(image0, uv - o).rgb) * (near_ + far_);
    }
    return sum;
}

// ---- the blurs
// Twice a pixel's way across the screen since the previous camera, the programs' (last - now) x 2 in uv: their view position through
// g_MotionBlurMatrix, w no less than half this depth. Here clip = depth's place / its distance, so half of it is 0.5.
vec2 motion(vec2 uv, float depth) {
    const vec2 now = uv * 2.0 - 1.0;
    const vec4 before = u.reproject * vec4(now, depth, 1.0);
    return (before.xy / max(before.w, 0.5) - now) * u.blur.w;
}
float far_amount(float z) { return clamp((z - u.blur.x) * u.blur.y, 0.0, 1.0); }
// The skater near the camera stays sharp: saturate(0.2 (10 - z) s), s = saturate(2 stencil - 1).
float skater(ivec2 px, float z) {
    if (u.distance_.w == 0.0) return 0.0;
    const float stencil = texelFetch(marks, clamp(px, ivec2(0), textureSize(marks, 0) - 1), 0).r;
    return clamp(0.2 * (10.0 - z) * clamp(2.0 * stencil - 1.0, 0.0, 1.0), 0.0, 1.0);
}
// 0x82737BF0: tap k of 9 lies at t = (k - 4) 2 / 9 of the blur's size, weighed ((1 - t^2) / size + 0.05) over the nine's sum.
vec2 tap(int k) {
    const float t = float(k - 4) * 0.222222224, size = u.blur_step.z;
    return vec2(t * size, ((1.0 - t * t) / size + 0.05) / ((9.0 - 240.0 / 81.0) / size + 0.45));
}

// ---- the grade
// A bail's corners (0x82115550): from the ring on, colours above the pixel's own brightness L go up and those below it down, c^2 + 2 L c (1 - c).
vec3 graded(vec4 set[5], vec3 c, float corner) {
    const vec4 c1 = vec4(c, 1.0);
    const vec3 f = vec3(dot(set[0], c1), dot(set[1], c1), dot(set[2], c1));
    const vec3 g = clamp(f * (dot(f, luma) * set[3].w + set[3].rgb), 0.0, 1.0) * set[4].x + set[4].y;
    return mix(g, g * (g + 2.0 * floor(dot(g, luma) * 255.0) / 255.0 * (1.0 - g)), corner);
}
vec3 cube(vec3 c) { // tfetch3D at (g, 1 - r, b) as they are: texel c x 32 - 1 / 2 (Skate 3's program goes from texel centre to centre)
    const vec3 p = clamp(vec3(c.g, 1.0 - c.r, c.b) * 32.0 - 0.5, 0.0, 31.0);
    const float z = floor(p.z), y = (p.y + 0.5) / 32.0;
    return mix(texture(colour_lut, vec2((p.x + 0.5 + 32.0 * z) / 1024.0, y)).rgb,
               texture(colour_lut, vec2((p.x + 0.5 + 32.0 * min(z + 1.0, 31.0)) / 1024.0, y)).rgb, p.z - z);
}

void main() {
    const int stage = int(pc.target.z);
    const vec2 uv = gl_FragCoord.xy / pc.target.xy;
    const ivec2 px = ivec2(gl_FragCoord.xy);
    result = vec4(0.0, 0.0, 0.0, 1.0);
    if (stage == 0) {
        // Four bilinear taps average the 4 x 4 scene pixels under this one; HOST: as many as lie under it at a higher resolution.
        const int side = int(u.sky.w);
        const ivec2 last = textureSize(image0, 0) - 1, first = ivec2(floor(uv * vec2(last + 1) - 0.5 * float(side) + 0.5));
        vec4 sum = vec4(0.0);
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                const ivec2 at = clamp(first + ivec2(x, y), ivec2(0), last);
                const vec4 s = texelFetch(image0, at, 0);
                sum += vec4(clamp(s.rgb * u.scene.x, 0.0, 1.0), bloom_weight(s, depth_at(at) <= 1e-6)); // (map.vert puts the dome at 1e-7)
            }
        sum /= float(side * side);
        result.rgb = clamp(sum.rgb * clamp((sum.a - u.bloom.x) / (1.00000012 - u.bloom.x), 0.0, 1.0), 0.0, 1.0);
        result.a = clamp(dot(sum.rgb, vec3(0.3, 0.5, 0.2)) * (0.5 + sum.a), 0.0, 1.0); // for the light meter
    } else if (stage == 1) {
        const vec2 texel = 1.0 / vec2(textureSize(image0, 0));
        result.rgb = 0.25 * (texture(image0, uv - texel).rgb + texture(image0, uv + texel).rgb +
                             texture(image0, uv + vec2(texel.x, -texel.y)).rgb + texture(image0, uv + vec2(-texel.x, texel.y)).rgb);
    } else if (stage == 2) {
        result.rgb = gaussian9(uv, vec2(u.bloom_step.x, 0.0));
    } else if (stage == 3) {
        result.rgb = gaussian9(uv, vec2(u.bloom_step.z, 0.0));
    } else if (stage == 4) {
        result.rgb = gaussian9(uv, vec2(0.0, u.bloom_step.w));
    } else if (stage == 5) {
        result.rgb = clamp(gaussian9(uv, vec2(0.0, u.bloom_step.y)) * u.bloom.y + texture(image1, uv).rgb * u.bloom.z, 0.0, 1.0);
    } else if (stage == 6) {
        const vec3 shown = clamp(texelFetch(image0, px, 0).rgb * u.scene.x, 0.0, 1.0);
        const vec3 glow = u.bloom.y + u.bloom.z > 0.0 ? texture(image1, uv).rgb : vec3(0.0);
        const vec3 c = shown + (1.0 - shown) * glow; // a screen blend
        const float depth = depth_at(px), z = metres(depth);
        const float corner = clamp((length((uv - u.grunge_.xy) * 2.0) - u.finish.z) * u.finish.w, 0.0, 1.0);
        result.rgb = clamp(mix(graded(u.near_set, c, corner), graded(u.far_set, c, corner), clamp((z - u.distance_.x) / (u.distance_.y - u.distance_.x), 0.0, 1.0)), 0.0, 1.0);
        // alpha: how much of the blurred picture the final pass takes
        const float moving = u.blur.w > 0.0 ? clamp(length(motion(uv, depth)), 0.0, 1.0) * (1.0 - skater(px, z)) : 0.0;
        result.a = max(clamp(far_amount(z) * u.blur.z, 0.0, 1.0), moving);
    } else if (stage == 7) {
        // four full size pixels, each by how far away it is and not at all the skater
        const ivec2 last = textureSize(image0, 0) - 1;
        vec3 sum = vec3(0.0);
        float weight = 0.0;
        for (int k = 0; k < 4; ++k) {
            const ivec2 at = min(px * 2 + ivec2(k & 1, k >> 1), last);
            const float z = metres(depth_at(at)), w = clamp(far_amount(z) + 0.01, 0.0, 1.0) * (1.0 - skater(at, z)) + 0.001;
            sum += texelFetch(image0, at, 0).rgb * w;
            weight += w;
        }
        result = vec4(sum / weight, 0.25 * weight);
    } else if (stage == 8) {
        const float own = texture(image0, uv).a;
        const vec2 m = u.blur.w > 0.0 ? motion(uv, depth_at(px * 2)) : vec2(0.0);
        const float l = clamp(length(m), 0.0, 1.0);
        // across it is the far blur while still and the motion once that is a texel long; both axes go by the width's texel, as its code has it
        const vec2 reach = vec2(mix(max(own, 0.3), m.x, l), m.y * l) * u.blur_step.x;
        vec3 sum = vec3(0.0);
        float weight = 0.0;
        for (int k = 0; k < 9; ++k) {
            const vec4 s = texture(image0, uv + reach * tap(k).x);
            const float w = clamp(tap(k == 4 || k == 5 ? k - 1 : k).y + l, 0.0, 1.0) * s.a + 9.99999975e-05; // (its taps 4 and 5 take 3's and 4's weight)
            sum += s.rgb * w;
            weight += w;
        }
        result = vec4(sum / weight, max(own, 0.00392156886));
    } else if (stage == 9) {
        const float own = texture(image0, uv).a, reach = max(own, 0.3) * u.blur_step.y;
        vec3 sum = vec3(0.0);
        float weight = 0.0;
        for (int k = 0; k < 9; ++k) {
            const vec2 at = tap(k);
            const vec4 s = texture(image0, uv + vec2(0.0, reach * at.x));
            sum += s.rgb * at.y * s.a;
            weight += at.y * s.a;
        }
        result = vec4(sum / weight, own);
    } else if (stage == 11) {
        const ivec2 size = textureSize(image0, 0), from = px * size / ivec2(pc.target.xy), to = (px + 1) * size / ivec2(pc.target.xy);
        float sum = 0.0;
        for (int y = from.y; y < to.y; ++y)
            for (int x = from.x; x < to.x; ++x) sum += texelFetch(image0, ivec2(x, y), 0).a;
        result = vec4(sum / float(max((to.x - from.x) * (to.y - from.y), 1)));
    } else {
        const vec2 p = (uv - 0.5) * u.lens.xy;
        const float d2 = max(dot(p, p), 1e-12);
        const vec2 at = 0.5 + (p + p * pow(d2, u.lens.z) * u.lens_scale.zw) * u.lens_scale.xy;
        const vec4 own = texture(image0, at);
        vec3 c = u.blur_step.w != 0.0 ? mix(own.rgb, texture(image1, at).rgb, own.a) : own.rgb;
        const float dark = max(1.0 - u.finish.x * pow(d2, u.lens.w), 0.0);
        const float corners = clamp((length((uv - u.grunge_.xy) * 2.0) - u.grunge_.z) * u.grunge_.w, 0.0, 1.0);
        const vec3 dirt = 1.0 - clamp(corners * texture(grunge, at).rgb, 0.0, 1.0);
        c *= dark;
        c = vec3(dot(u.killed_it[0], vec4(c, 1.0)), dot(u.killed_it[1], vec4(c, 1.0)), dot(u.killed_it[2], vec4(c, 1.0))); // HOST: Skate 3's effect, as bloom.frag
        if (u.finish.y != 0.0) c = cube(c);
        c = clamp(c, 0.0, 1.0) * dirt;
        if (u.scene.w != 0.0) { // ==== hdr ==== HOST: what the 8-bit passes cut off at white
            const vec3 shown = texture(scene, at).rgb * u.scene.x;
            c *= hdr_gain(max(shown.r, max(shown.g, shown.b)), min(c.r, min(c.g, c.b)));
        }
        result.rgb = c;
    }
}
