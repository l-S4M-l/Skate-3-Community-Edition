#version 460
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3) ==== ray traced shafts ==== (research/RAY_TRACING.md 8; vk_renderer.cpp fit_god_ray_frame, record_half_post):
// the Graphics Overhaul's God Rays while ray tracing is drawn. Takes the place of the first, half-size stage of god_rays.frag and lamp_rays.frag:
// rays instead of their shadow maps, so what moves (the skater, boards, other players, dropped objects) cuts the light too, however far off, and
// the lightning lights the haze. (Signs and bulbs do not: a few rays a pixel made a cloud of crawling blotches round every string of lights; driifty, 2026-12-30.) lamp_rays.frag's own stages follow: the blur that adds the 4 x 4 block up, then the blend.
// Nothing depends on the frame's number: a still camera gives a still picture, a rendered video the game's own.
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
#include "ray_scene.glsl"
layout(set = 3, binding = 0) uniform sampler2D scene_depth; // full size, single-sampled
struct Lamp { vec4 at, axis, right, up, colour; };          // lamp_rays.frag's
layout(set = 3, binding = 3) uniform Lamps { Lamp lamp[16]; uvec4 count; } lamps;
layout(push_constant) uniform Push {
    mat4 inverse_view_projection; // clip -> world position round the camera
    vec4 camera;                  // its place, w: the steps along a view ray
    vec4 what;                    // x the sun's share (0 none), y the sun's half width (tangent), z unused, w the lightning's share
    vec4 sun;                     // xyz away from it, w the rays a lamp gets
    vec2 size;                    // the full size in pixels
    float stage;
    uint tint;                    // packUnorm4x8(the atmosphere's colour, strength / 2)
} pc;
layout(location = 0) out vec4 result; // rgb the light in the air, a the pixel's distance

const float fall = 60.0, farthest = 200.0; // metres: the air's weight falls to 1 / e, and ends
float turn;                                // 0 .. 15, each once in a 4 x 4 block

vec2 disc(float k, float n) {
    const float r = sqrt((k + 0.5) / n), a = k * 2.3999632;
    return r * vec2(cos(a), sin(a));
}
float leaf_lod(float t) { return clamp(log2(t * 0.24), 0.0, 5.0); }
// How thick the air is: 0 clear, 1 the heaviest Fog; rain about 0.4, snow 0.6 (map.frag host_fog_amount_own, host_weather_haze_amount near the camera)
float thickness() {
    const int mode = int(s3_frame.host_atmos.x);
    float each_metre = mode <= 0 ? 0.0 : (mode == 1 ? 0.6 / 400.0 : mode == 2 ? 0.75 / 200.0 : 0.88 / 100.0) * (s3_frame.host_fog_look.w > 0.0 ? s3_frame.host_fog_look.x : 1.0);
    if (s3_frame.host_weather_haze.y > 0.0) each_metre += s3_frame.host_weather_haze.y / s3_frame.host_weather_haze.x;
    return min(sqrt(each_metre / 0.0088), 1.5);
}
// Metres of air along the view ray lit from `toward`: as god_rays.frag counts it, lit air beside shaded air (1.2 or 3.5 m across the light), so that
// gaps in trees and edges stand out and open ground stays as it was; of open air `everywhere`.
float lit_air(vec3 dir, float distance, vec3 toward, float width, float everywhere) {
    const int steps = int(pc.camera.w);
    const float whole = 1.0 - exp(-min(distance, farthest) / fall);
    const vec3 t = normalize(cross(abs(toward.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), toward)), b = cross(toward, t);
    float sum = 0.0;
    for (int i = 0; i < steps; ++i) {
        const float k = turn + 16.0 * float(i), at = -fall * log(1.0 - whole * (float(i) + (turn + 0.5) / 16.0) / float(steps)); // (more of them near)
        const vec3 p = pc.camera.xyz + dir * at;
        const vec2 d = disc(k, 16.0 * float(steps)) * width;
        const vec3 to = normalize(toward + t * d.x + b * d.y);
        if (ray_blocked(p, to, 0.0, 2000.0, RAY_ALL, leaf_lod(at))) continue;
        const float angle = k * 2.3999632, side = (int(turn) + i) % 2 == 0 ? 1.2 : 3.5;
        sum += everywhere + (ray_blocked(p + (t * cos(angle) + b * sin(angle)) * side, to, 0.0, 2000.0, RAY_ALL, leaf_lod(at)) ? 1.0 : 0.0);
    }
    return sum * fall * whole / float(steps);
}
// The lamps' cones as lamp_rays.frag has them, and the share of that light rays find: each stands for as much of it as the next, wherever along the cone that is
vec3 lamp_air(vec3 dir, float distance) {
    const float radius = 10.0;
    const int steps = 10, rays = int(pc.sun.w);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < int(lamps.count.x); ++i) {
        const vec3 at = lamps.lamp[i].at.xyz;
        const float middle = dot(dir, at), inside = middle * middle - dot(at, at) + radius * radius;
        if (inside <= 0.0) continue;
        const float from = max(middle - sqrt(inside), 0.0), end = min(middle + sqrt(inside), distance);
        if (end <= from) continue;
        const float stride = (end - from) / float(steps);
        float light[10], total = 0.0;
        for (int k = 0; k < steps; ++k) {
            const vec3 v = dir * (from + (float(k) + 0.5) * stride) - at;
            const float d = length(v), fade = max(1.0 - d * d / (radius * radius), 0.0);
            light[k] = smoothstep(lamps.lamp[i].axis.w, lamps.lamp[i].right.w, dot(v, lamps.lamp[i].axis.xyz) / max(d, 1e-4)) * fade * fade / (1.0 + 0.3 * d * d);
            total += light[k];
        }
        if (total * stride * lamps.lamp[i].at.w < 0.004) continue;
        float seen = 0.0;
        for (int r = 0; r < rays; ++r) {
            float pick = total * (float(r) + (mod(turn * 5.0 + 3.0 * float(i), 16.0) + 0.5) / 16.0) / float(rays);
            int k = 0;
            while (k < steps - 1 && pick > light[k]) pick -= light[k++];
            const float t = from + (float(k) + min(pick / max(light[k], 1e-6), 1.0)) * stride;
            const vec3 v = dir * t - at;
            const float d = length(v);
            // (stops short of the lamp: its own housing and the top of its post stand there)
            seen += d > 0.8 && ray_blocked(pc.camera.xyz + at + v, -v / d, 0.0, d - 0.7, RAY_ALL, leaf_lod(t)) ? 0.0 : 1.0;
        }
        sum += lamps.lamp[i].colour.rgb * (total * stride * lamps.lamp[i].at.w * seen / float(rays));
    }
    return sum;
}
void main() {
    const int order[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    const ivec2 own = ivec2(gl_FragCoord.xy), full = min(own * 2, ivec2(pc.size) - 1);
    turn = float(order[(own.y & 3) * 4 + (own.x & 3)]);
    const float depth = texelFetch(scene_depth, full, 0).r;
    const bool sky = depth <= 1e-6; // reverse-Z: the sky dome stands at 1e-7 (map.vert), an empty pixel at 0
    const vec4 p = pc.inverse_view_projection * vec4((vec2(full) + 0.5) / pc.size * 2.0 - 1.0, max(depth, 1e-6), 1.0);
    const vec3 to = p.xyz / p.w, dir = to / max(length(to), 1e-4);
    const float distance = sky ? 1000.0 : min(length(to), 1000.0), thick = thickness();
    vec3 light = vec3(0.0);
    if (pc.what.x > 0.0) {
        // more light toward the sun (Henyey-Greenstein, g 0.45), little before the sky: god_rays.frag's numbers in lamp_rays.frag's blend
        const float g = 0.45, phase = (1.0 - g * g) / pow(1.0 + g * g + 2.0 * g * dot(dir, pc.sun.xyz), 1.5);
        light += unpackUnorm4x8(pc.tint).rgb * (lit_air(dir, distance, -pc.sun.xyz, pc.what.y, 0.015 + 0.05 * thick) * pc.what.x * phase * (sky ? 0.14 : 0.385));
        // Down a long street toward the sun it adds up to a white veil that hid the houses: lamp_rays.frag covers up to
        // a half of the picture with it, the sun's goes no further than `most` of it. A thin beam stays about as it is.
        const float much = max(light.r, max(light.g, light.b)) * unpackUnorm4x8(pc.tint).a * 0.8, most = 0.2; // (lamp_rays.frag's sum)
        if (much > 1e-4) light *= -log(1.0 - 2.0 * most * (1.0 - exp(-0.5 * much / most))) / much;
    }
    if (pc.what.w > 0.0) light += vec3(0.8, 0.85, 1.0) * (lit_air(dir, distance, s3_frame.host_weather_flash.xyz, 0.004, 0.05 + 0.1 * thick) * pc.what.w * (sky ? 0.1 : 0.3));
    if (lamps.count.x > 0u) light += lamp_air(dir, distance) * (1.0 + thick);
    result = vec4(light, distance);
}
