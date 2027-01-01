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
// the picture's size or less; ray_history.frag and ray_smooth.frag even it out. Added to the lamps' light (map.frag s3_ray_glow).
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
#include "ray_scene.glsl"
#include "ray_emitters.glsl"
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size;
    uvec4 what; // y the frame's number, z the lights a pixel picks (the upper half: where the frames before have plenty)
} pc;
#include "ray_part.glsl"
layout(location = 0) out vec4 result; // rgb the light, a the pixel's distance

// A light with `share` of all the light so far takes the picks it wins from the ones before; what is left of each number is a new one. (Not a number at a time out of an array:
// the card keeps those in memory. Most pixels pick one.)
void take(int what, float share, bool one, inout vec4 pick, inout ivec4 chosen) {
    if (one) {
        const bool wins = pick.x < share;
        pick.x = wins ? pick.x / share : (pick.x - share) / (1.0 - share);
        if (wins) chosen.x = what;
        return;
    }
    const bvec4 win = lessThan(pick, vec4(share));
    pick = mix((pick - share) / (1.0 - share), pick / share, win);
    chosen = mix(chosen, ivec4(what), win);
}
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
    const ivec2 px = whole_of(ivec2(gl_FragCoord.xy));
    result = vec4(0.0, 0.0, 0.0, 6e4); // (the sky: about as much as a half float holds)
    if (texelFetch(scene_depth, px, 0).r <= 1e-6) return;
    const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
    float distance, other;
    const vec3 p = place_at(px, distance), world = pc.camera.xyz + p;
    result.a = distance;
    const int first = glow_cell(world);
    const int arrows = min(int(s3_frame.host_neon_params.x), 6);
    uint two = first >= 0 ? glow_two(first, 0) : 0u;
    if (two == 0u && arrows == 0) return;
    const vec3 right = place_at(px + ivec2(1, 0), other) - p, left = p - place_at(px - ivec2(1, 0), other);
    const vec3 down = place_at(px + ivec2(0, 1), other) - p, up = p - place_at(px - ivec2(0, 1), other);
    vec3 n = normalize(cross(dot(down, down) < dot(up, up) ? down : up, dot(right, right) < dot(left, left) ? right : left));
    if (dot(n, p) > 0.0) n = -n;

    const ivec2 own = ivec2(gl_FragCoord.xy);
    const float turn = float(((own.x ^ own.y) & 1) << 3 | (own.y & 1) << 2 | ((own.x ^ own.y) & 2) | (own.y & 2) >> 1); // 0 8 2 10, 12 4 14 6, 3 11 1 9, 15 7 13 5
    // one pass over them all, for each of the picks: a light takes it from the ones before with its share of the light so far. Another pick every frame.
    int picks = clamp(int(pc.what.z & 0xffffu), 1, 4);
    if (picks > int(pc.what.z >> 16) && ray_seen(vec3((vec2(px) + 0.5) / pc.size.xy * 2.0 - 1.0, texelFetch(scene_depth, px, 0).r), distance, true, pc.size.xy, each()) >= RAY_PLENTY) picks = max(int(pc.what.z >> 16), 1);
    const float begin = turn + fract(52.9829189 * fract(dot(vec2(own >> 2), vec2(0.06711056, 0.00583715)))) + 9.8885438 * float(pc.what.y & 1023u); // (16 x the golden ratio's part)
    const bool one = picks == 1;
    vec4 pick = (vec4(0.0, 1.0, 2.0, 3.0) + fract(begin / 16.0)) / float(picks);
    ivec4 chosen = ivec4(-1); // an emitter, or 1000000 + an arrow's point
    float total = 0.0;
    const float points = glow_points();
    for (int k = 1; two != 0u; ++k) {
        const uint now = two;
        two = glow_two(first, k);
        const vec2 w = glow_from_two(now, world, n, points);
        if (w.x > 0.0) total += w.x, take(int(now & 0xffffu) - 1, w.x / total, one, pick, chosen);
        if (w.y > 0.0) total += w.y, take(int(now >> 16) - 1, w.y / total, one, pick, chosen);
    }
    const float scale = arrow_scale();
    for (int a = 0; a < arrows; ++a) {
        const vec4 ball = s3_frame.host_neon_arrows[a]; // (none of its five points reaches further)
        const vec3 off = ball.xyz - world;
        if (dot(off, off) > ball.w * ball.w) continue;
        const float bright = dot(s3_frame.host_neon_colours[a].rgb, luma) * scale;
        for (int k = a * 5; k < a * 5 + 5; ++k) {
            const float w = glow_from_arrow(k, world, n) * bright;
            if (w <= 0.0) continue;
            total += w;
            take(1000000 + k, w / total, one, pick, chosen);
        }
    }
    if (total < glow_unseen()) return;
    const vec3 at = world + n * (0.004 + 0.0012 * distance);
    const vec4 over = pick; // (numbered through from here on: the walk's own stay out of memory)
    const ivec4 which = chosen;
    for (int j = 0; j < picks; ++j) {
        if (which[j] < 0) continue;
        vec3 goal, colour;
        if (which[j] >= 1000000) {
            const int k = which[j] - 1000000;
            goal = s3_frame.host_neon_points[k].xyz;
            colour = s3_frame.host_neon_colours[k / 5].rgb / max(dot(s3_frame.host_neon_colours[k / 5].rgb, luma), 1e-5);
        } else {
            goal = glow_place(uint(which[j]), world, over[j], (begin + 16.0 * float(j)) * 2.3999632);
            colour = glow_colour(uint(which[j]));
        }
        const vec3 to = goal - at;
        const float far = length(to);
        if (far <= 0.12 || !ray_blocked(at, to / far, 0.0, far - 0.1, RAY_ALL, 1.0)) result.rgb += colour * (total / float(picks));
    }
}
