#version 460
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3) ==== ray tracing ==== (research/RAY_TRACING.md; vk_renderer.cpp record_rays) what light reaches each
// pixel of the world's depth pre-pass, by ray queries, for the world pass that follows (map.frag s3_read_rays):
//  r the sun (1 lit .. 0 shaded), g the share of the street lamps' light that arrives, b how open the place is, for the sky's light.
// One ray a pixel each (two for b; Ray Quality: what.z times as many), another direction for each pixel of a 4 x 4 block; ray_blur.frag adds the block up. Nothing depends on
// the frame's number, so a still camera gives a still picture and a rendered video the game's own.
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
#include "ray_scene.glsl"
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(push_constant) uniform Push {
    mat4 clip_to_world; // clip -> world round the camera
    vec4 camera;        // its place, w: the sun's half width (tangent)
    vec4 size;          // xy the picture in pixels, z the occlusion's reach (m), w unused
    uvec4 what;         // x as s3_frame.host_rays.x, z the rays a pixel
} pc;
layout(location = 0) out vec4 result;

vec3 place_of(ivec2 px, float depth, out float distance) { // round the camera; distance: along the view, as gl_FragCoord.w has it
    const vec4 p = pc.clip_to_world * vec4((vec2(px) + 0.5) / pc.size.xy * 2.0 - 1.0, depth, 1.0);
    distance = 1.0 / p.w;
    return p.xyz / p.w;
}
vec3 place_at(ivec2 px) {
    float distance;
    // (outside the picture: as far as can be, or a border pixel would measure its slope against itself)
    const bool outside = any(lessThan(px, ivec2(0))) || any(greaterThanEqual(px, ivec2(pc.size.xy)));
    return place_of(px, outside ? 1e-7 : max(texelFetch(scene_depth, px, 0).r, 1e-7), distance);
}
void frame_of(vec3 n, out vec3 t, out vec3 b) {
    t = normalize(cross(abs(n.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), n));
    b = cross(n, t);
}
vec2 disc(float k, float n) { // the k-th of n points spread evenly over a disc
    const float r = sqrt((k + 0.5) / n), a = k * 2.3999632;
    return r * vec2(cos(a), sin(a));
}

void main() {
    result = vec4(1.0);
    const ivec2 px = ivec2(gl_FragCoord.xy);
    const float depth = texelFetch(scene_depth, px, 0).r;
    if (depth <= 1e-6) return; // the sky (map.vert puts it at 1e-7)
    float distance;
    const vec3 p = place_of(px, depth, distance);
    // the surface: of the two neighbours on each axis the nearer one, so no normal across an edge
    const vec3 right = place_at(px + ivec2(1, 0)) - p, left = p - place_at(px - ivec2(1, 0));
    const vec3 down = place_at(px + ivec2(0, 1)) - p, up = p - place_at(px - ivec2(0, 1));
    vec3 n = normalize(cross(dot(down, down) < dot(up, up) ? down : up, dot(right, right) < dot(left, left) ? right : left));
    if (dot(n, p) > 0.0) n = -n;
    const vec3 at = pc.camera.xyz + p + n * (0.004 + 0.0012 * distance);
    const int order[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    const float turn = float(order[(px.y & 3) * 4 + (px.x & 3)]); // 0 .. 15, each once in a block
    const float lod = clamp(log2(distance * 0.12), 0.0, 4.0);
    vec3 t, b;
    const int rays = max(int(pc.what.z), 1);
    const float each = 1.0 / float(rays);

    if ((pc.what.x & 65u) != 0u) {
        vec3 sun = normalize(s3_frame.host_sun.xyz);
        if (sun.y < 0.0) sun = -sun;
        const bool lightning = (pc.what.x & 64u) != 0u; // ==== weather ====
        if (lightning) sun = normalize(s3_frame.host_weather_flash.xyz);
        const bool moving_only = (pc.what.x & 128u) != 0u; // the lightmap has everything else's shadow: what moves, where the sun would reach
        if (dot(n, sun) <= (moving_only ? 0.0 : -0.05)) result.r = moving_only ? 1.0 : 0.0;
        else {
            frame_of(sun, t, b);
            result.r = 0.0;
            for (int k = 0; k < rays; ++k) {
                const vec2 d = disc(turn + 16.0 * float(k), 16.0 * float(rays)) * (lightning ? 0.004 : pc.camera.w);
                const vec3 to = normalize(sun + t * d.x + b * d.y);
                result.r += ray_blocked(at, to, 0.0, 2000.0, moving_only ? RAY_MOVING : RAY_ALL, lod) && !(moving_only && ray_blocked(at, to, 0.0, 2000.0, RAY_STILL, lod)) ? 0.0 : each;
            }
        }
    }
    if ((pc.what.x & 2u) != 0u) {
        // One of the lamps in reach, each as likely as the share of the light it gives here (as map.frag host_lamp_light has it): over the
        // block, how many of the picked ones are seen is the share of that light that arrives.
        const vec3 lamp_base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature), world = pc.camera.xyz + p;
        float total = 0.0;
        const uvec2 mask = host_lamp_cell(world);
        uvec2 lamps = mask;
        while ((lamps.x | lamps.y) != 0u) {
            const int i = host_next_light(lamps);
            vec3 l;
            const float reach = host_lamp_reach(i, world, l);
            if (reach > 0.0) total += reach * max((dot(n, l) + 0.4) / 1.4, 0.0) * dot(host_lamp_colour(i, lamp_base), vec3(0.2126, 0.7152, 0.0722));
        }
        if (total > 0.0) result.g = 0.0;
        for (int k = 0; total > 0.0 && k < rays; ++k) {
            float left_over = total * (mod(turn * 5.0 + 3.0, 16.0) + (float(k) + 0.5) * each) / 16.0;
            vec3 to = vec3(0.0);
            lamps = mask;
            while ((lamps.x | lamps.y) != 0u) {
                const int i = host_next_light(lamps);
                vec3 l;
                const float reach = host_lamp_reach(i, world, l);
                if (reach <= 0.0) continue;
                left_over -= reach * max((dot(n, l) + 0.4) / 1.4, 0.0) * dot(host_lamp_colour(i, lamp_base), vec3(0.2126, 0.7152, 0.0722));
                to = s3_frame.host_lamps[i].xyz - at;
                if (left_over <= 0.0) break;
            }
            // (stops short of the lamp: its own housing and the top of its post stand there)
            const float far = length(to);
            frame_of(to / far, t, b);
            const vec2 d = disc(turn + 16.0 * float(k), 16.0 * float(rays)) * 0.12;
            result.g += far > 0.8 && ray_blocked(at, normalize(to + t * d.x + b * d.y), 0.0, far - 0.7, RAY_ALL, lod) ? 0.0 : each;
        }
    }
    if ((pc.what.x & 4u) != 0u) {
        frame_of(n, t, b);
        float open = 0.0;
        for (int k = 0; k < 2 * rays; ++k) {
            const vec2 d = disc(turn + 16.0 * float(k), 32.0 * float(rays));
            open += ray_blocked(at, normalize(t * d.x + b * d.y + n * sqrt(max(1.0 - dot(d, d), 0.02))), 0.0, pc.size.z, RAY_ALL, lod) ? 0.0 : 0.5 * each;
        }
        result.b = open;
    }
}
