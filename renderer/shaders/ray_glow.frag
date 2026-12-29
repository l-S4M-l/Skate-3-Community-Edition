#version 460
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3) ==== ray tracing ==== (research/RAY_TRACING.md 3) Emissive Lights: what is made to glow lights what stands
// round it (user 2026-12-29: "make sure the things that are designed to be emissive like the lights and christmas deco and glowing arrows all
// emmis"): the lit signs, neon, a custom map's emission, the Christmas glow and fairy lights (vk_renderer.cpp gather_ray_emitters) and the location
// arrows. Of the ones that reach a pixel one (Ray Quality: up to four) is picked, each as likely as its share of the light, and a ray says whether it is seen. At half
// the picture's size; ray_history.frag and ray_smooth.frag even it out. Added to the lamps' light (map.frag s3_ray_glow).
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
#include "ray_scene.glsl"
#include "ray_emitters.glsl"
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size;
    uvec4 what; // y the frame's number, z the lights a pixel picks
} pc;
layout(location = 0) out vec4 result; // rgb the light, a the pixel's distance

vec3 place_at(ivec2 px, out float distance) {
    // (outside the picture: as far as can be, or a border pixel would measure its slope against itself)
    const bool outside = any(lessThan(px, ivec2(0))) || any(greaterThanEqual(px, ivec2(pc.size.xy)));
    const vec4 p = pc.clip_to_world * vec4((vec2(px) + 0.5) / pc.size.xy * 2.0 - 1.0, outside ? 1e-7 : max(texelFetch(scene_depth, px, 0).r, 1e-7), 1.0);
    distance = 1.0 / p.w;
    return p.xyz / p.w;
}
float arrow_scale() { // map.frag host_neon_scale
    return mix(0.15, 1.0, s3_frame.host_sky.x != 0.0 ? 1.0 - smoothstep(0.25, 0.5, host_sky_level()) : 0.0);
}
float glow_from_arrow(int k, vec3 p, vec3 n) { // map.frag host_neon_light, one of its points
    const vec3 to = s3_frame.host_neon_points[k].xyz - p;
    const float d2 = dot(to, to), range2 = s3_frame.host_neon_params.y * s3_frame.host_neon_params.y;
    if (d2 >= range2) return 0.0;
    const float x = d2 / range2;
    return max((dot(n, to * inversesqrt(max(d2, 1e-6))) + 0.4) / 1.4, 0.0) * (1.0 - x * x) * (1.0 - x * x) / (d2 + s3_frame.host_neon_params.z);
}

void main() {
    const ivec2 px = min(ivec2(gl_FragCoord.xy) * 2, ivec2(pc.size.xy) - 1);
    result = vec4(0.0, 0.0, 0.0, 6e4); // (the sky: about as much as a half float holds)
    if (texelFetch(scene_depth, px, 0).r <= 1e-6) return;
    const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
    float distance, other;
    const vec3 p = place_at(px, distance), world = pc.camera.xyz + p;
    result.a = distance;
    const int first = glow_cell(world);
    const int arrows = min(int(s3_frame.host_neon_params.x), 6);
    if ((first < 0 || glow_cells[first] == 0u) && arrows == 0) return;
    const vec3 right = place_at(px + ivec2(1, 0), other) - p, left = p - place_at(px - ivec2(1, 0), other);
    const vec3 down = place_at(px + ivec2(0, 1), other) - p, up = p - place_at(px - ivec2(0, 1), other);
    vec3 n = normalize(cross(dot(down, down) < dot(up, up) ? down : up, dot(right, right) < dot(left, left) ? right : left));
    if (dot(n, p) > 0.0) n = -n;

    const int order[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    const ivec2 own = ivec2(gl_FragCoord.xy);
    const float turn = float(order[(own.y & 3) * 4 + (own.x & 3)]);
    // one pass over them all, for each of the picks: a light takes it from the ones before with its share of the light so far. Another pick every frame.
    const int picks = clamp(int(pc.what.z), 1, 4);
    const float begin = turn + fract(52.9829189 * fract(dot(vec2(own >> 2), vec2(0.06711056, 0.00583715)))) + 9.8885438 * float(pc.what.y & 1023u); // (16 x the golden ratio's part)
    float pick[4], total = 0.0;
    int chosen[4]; // an emitter, or 1000000 + an arrow's point
    for (int j = 0; j < 4; ++j) pick[j] = (float(j) + fract(begin / 16.0)) / float(picks), chosen[j] = -1;
    for (int k = 0; first >= 0 && k < GLOW_KEPT; ++k) {
        const uint i = glow_in_cell(first, k);
        if (i == 0u) break;
        const float w = glow_from(i - 1u, world, n);
        if (w <= 0.0) continue;
        total += w;
        const float share = w / total;
        for (int j = 0; j < picks; ++j)
            if (pick[j] < share) chosen[j] = int(i - 1u), pick[j] /= share;
            else pick[j] = (pick[j] - share) / (1.0 - share);
    }
    const float scale = arrow_scale();
    for (int k = 0; k < arrows * 5; ++k) {
        const float w = glow_from_arrow(k, world, n) * dot(s3_frame.host_neon_colours[k / 5].rgb, luma) * scale;
        if (w <= 0.0) continue;
        total += w;
        const float share = w / total;
        for (int j = 0; j < picks; ++j)
            if (pick[j] < share) chosen[j] = 1000000 + k, pick[j] /= share;
            else pick[j] = (pick[j] - share) / (1.0 - share);
    }
    if (total < 1e-5) return;
    const vec3 at = world + n * (0.004 + 0.0012 * distance);
    for (int j = 0; j < picks; ++j) {
        if (chosen[j] < 0) continue;
        vec3 goal, colour;
        if (chosen[j] >= 1000000) {
            const int k = chosen[j] - 1000000;
            goal = s3_frame.host_neon_points[k].xyz;
            colour = s3_frame.host_neon_colours[k / 5].rgb / max(dot(s3_frame.host_neon_colours[k / 5].rgb, luma), 1e-5);
        } else {
            goal = glow_place(uint(chosen[j]), world, pick[j], (begin + 16.0 * float(j)) * 2.3999632);
            colour = glow_colour(uint(chosen[j]));
        }
        const vec3 to = goal - at;
        const float far = length(to);
        if (far <= 0.12 || !ray_blocked(at, to / far, 0.0, far - 0.1, RAY_ALL, 1.0)) result.rgb += colour * (total / float(picks));
    }
}
