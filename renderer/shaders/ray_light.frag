#version 460
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#extension GL_KHR_shader_subgroup_quad : require
#extension GL_EXT_control_flow_attributes : require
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
layout(set = 2, binding = 3) uniform sampler2D first; // FIRST's
layout(push_constant) uniform Push {
    mat4 clip_to_world; // clip -> world round the camera
    vec4 camera;        // its place, w: the sun's half width (tangent)
    vec4 size;          // xy the picture in pixels, z the occlusion's reach (m), w unused
    uvec4 what;         // x as s3_frame.host_rays.x, y the ways below, z the rays a pixel
} pc;
layout(location = 0) out vec4 result; // a: the three in one byte, for ray_blur.frag's looks at four pixels at once
// ==== ray quality ==== (vk_renderer.cpp RayQuality::first) FIRST: one ray for 2 x 2 pixels, at half size: r what it found (coded), g 64 / the distance. MEAN: then every pixel takes the mean of those
// round it on its own surface (which ray_blur.frag then need not make), and sends a ray itself only where there is none. (Tried, and slower than a ray for each pixel: rays again
// wherever those round it do not all say the same, +0.6 ms at University.)
const uint FIRST = 2u, MEAN = 4u;
layout(constant_id = 2) const uint WAY = 9u; // the what.y this program is drawn with, so that it holds no other's code (9: any)
// The pixel a FIRST one stands for: another corner of its 2 x 2 than its neighbours', so that a shadow one pixel wide falls on some whichever way it runs
ivec2 first_place(ivec2 h) { return 2 * h + ivec2((h.x ^ h.y) & 1, h.x & 1); }

vec3 place_of(ivec2 px, float depth, out float distance) { // round the camera; distance: along the view, as gl_FragCoord.w has it
    const vec4 p = pc.clip_to_world * vec4((vec2(px) + 0.5) / pc.size.xy * 2.0 - 1.0, depth, 1.0);
    distance = 1.0 / p.w;
    return p.xyz / p.w;
}
float depth_at(ivec2 px) { // (outside the picture: as far as can be, or a border pixel would measure its slope against itself)
    const bool outside = any(lessThan(px, ivec2(0))) || any(greaterThanEqual(px, ivec2(pc.size.xy)));
    return outside ? 1e-7 : max(texelFetch(scene_depth, px, 0).r, 1e-7);
}
vec3 place_at(ivec2 px) {
    float distance;
    return place_of(px, depth_at(px), distance);
}
void frame_of(vec3 n, out vec3 t, out vec3 b) {
    t = normalize(cross(abs(n.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), n));
    b = cross(n, t);
}
vec2 disc(float k, float n) { // the k-th of n points spread evenly over a disc
    const float r = sqrt((k + 0.5) / n), a = k * 2.3999632;
    return r * vec2(cos(a), sin(a));
}

// What FIRST found as one number: above 0 where the lamp is seen, its size 1 + the occlusion in halves (0 .. 2) + 10 in the sun. So a clamp gives the sun, a clamp the lamps and the
// size the occlusion, for four of them at once: nothing turned into a whole number and back, which the card does at an eighth of its speed.
float coded(vec3 open) { return (1.0 + 2.0 * open.b + 10.0 * open.r) * (open.g > 0.5 ? 1.0 : -1.0); }
vec4 suns(vec4 code) { return clamp(abs(code) - 10.0, 0.0, 1.0); }
vec4 lamps(vec4 code) { return clamp(code, 0.0, 1.0); }
vec3 decoded(vec4 sum) { // sum: of the weights, weight x sun, weight x lamps, weight x the code's size (never below 0: map.frag takes that for "not traced")
    const vec3 mean = sum.yzw / sum.x;
    return vec3(mean.xy, clamp(0.5 * (mean.z - 1.0 - 10.0 * mean.x), 0.0, 1.0));
}
// How far the four pixels that one look at FIRST's brings (a textureGather whose upper left is h) lie from this pixel: first_place, in the look's order. from: 2 x h, from this pixel.
void places(ivec2 h, vec2 from, out vec4 x, out vec4 y) {
    const float p = ((h.x ^ h.y) & 1) != 0 ? 1.0 : 0.0, q = (h.x & 1) != 0 ? 1.0 : 0.0;
    x = from.x + vec4(1.0 - p, 2.0 + p, 3.0 - p, p);
    y = from.y + vec4(2.0 + q, 3.0 - q, 1.0 - q, q);
}
// How far off a pixel's plane they are, as a part of its own depth. plane: x FIRST's g -> a depth over the pixel's own, yz how much of itself the depth changes by in a pixel.
vec4 off_plane(vec3 plane, vec4 x, vec4 y, vec4 g) { return abs(g * plane.x - (1.0 + plane.y * x + plane.z * y)); }
// The weights of two of the five columns (rows) round a pixel, the b-th pair of 0 1, 2 3 and 3 4 (the second 3 counts no more): the outer ones c and 1 - c.
vec2 pair_of(int b, float c) { return b == 0 ? vec2(c, 1.0) : b == 1 ? vec2(1.0) : vec2(0.0, 1.0 - c); }
vec4 share_of(vec2 column, vec2 row) { return column.xyyx * row.yyxx; }
vec4 added(vec4 w, vec4 code) { return vec4(dot(w, vec4(1.0)), dot(w, suns(code)), dot(w, lamps(code)), dot(w, abs(code))); }
// Few of them on its plane (leaves, wire, an edge): the mean by nearness in depth, to 3 % off; false: there is none.
bool mean_near(ivec2 start, vec2 odd, vec2 begin, vec2 base, vec2 texel, vec3 plane, out vec3 found) {
    vec4 sum = vec4(0.0), x, y;
    [[unroll]] for (int k = 0; k < 9; ++k) {
        const ivec2 b = ivec2(k % 3, k / 3), o = min(2 * b, ivec2(3));
        const vec2 at = (base + vec2(o)) * texel;
        places(start + o, vec2(2 * o) - 4.0 - odd, x, y);
        const vec4 off = off_plane(plane, x, y, textureGather(first, at, 1));
        sum += added(share_of(pair_of(b.x, begin.x), pair_of(b.y, begin.y)) * max(1.0 - off / 0.03, 0.0), textureGather(first, at, 0));
    }
    found = decoded(max(sum, vec4(1e-3, 0.0, 0.0, 0.0)));
    return sum.x >= 0.25;
}
// The mean of FIRST's 5 x 5 round px, the outer ones by 1/4 and 3/4 (each of the 16 directions counts the same), those on this pixel's plane; where that is less than a quarter of it: mean_near.
// The four pixels of a 2 x 2 look at the same ones, so each looks at a quarter of them (two looks of four; the last one of the 25 by itself), works out what they add to the sums of all
// four, and they give each other the sums: they must all come here together.
bool mean_round(ivec2 px, out float depth, out vec3 found) {
    const ivec2 start = (px >> 1) - 2, side = px & 1;
    const vec2 odd = vec2(side), base = vec2(start + 1), full = 1.0 / pc.size.xy, texel = 1.0 / floor(0.5 * pc.size.xy + 0.5); // (not by textureSize: that is a look too, and the others wait for it)
    // the depth is straight across the screen on a plane: how much it changes in a pixel, toward the neighbour nearer in depth (two looks for five depths, as ray_smooth.frag)
    const vec4 before = textureGather(scene_depth, (gl_FragCoord.xy - 0.5) * full), after = textureGather(scene_depth, (gl_FragCoord.xy + 0.5) * full);
    const vec2 on = mix(after.zx - before.y, vec2(1e9), greaterThan(gl_FragCoord.xy + 1.0, pc.size.xy)), back = mix(before.y - before.xz, vec2(1e9), lessThan(gl_FragCoord.xy, vec2(1.0)));
    depth = before.y;
    const float one = 1.0 / max(depth, 1e-7);
    const vec3 plane = vec3(one / (64.0 * pc.clip_to_world[2].w), mix(on, back, lessThan(abs(back), abs(on))) * one);
    // of the 3 x 3 looks that hold the 25 this pixel's two: one of the first 2 x 2, and one of the last column's or row's (the ninth has but one of the 25 that no other has: `last`)
    const ivec2 b1 = side.x == 0 ? ivec2(2, side.y) : ivec2(side.y, 2), o0 = 2 * side, o1 = min(2 * b1, ivec2(3));
    const vec2 at0 = (base + 2.0 * odd) * texel, at1 = (base + vec2(o1)) * texel;
    const vec4 code0 = textureGather(first, at0, 0), code1 = textureGather(first, at1, 0);
    const vec2 last = textureLod(first, (base + 3.5) * texel, 0.0).rg;
    // Nearly all of a picture is in full light or full shadow: all of them the same, and one of the nearest four of this surface
    const float code = last.x, said = all(equal(code0, vec4(code))) && all(equal(code1, vec4(code))) ? code : 99.0;
    const vec3 others = vec3(subgroupQuadSwapHorizontal(said), subgroupQuadSwapVertical(said), subgroupQuadSwapDiagonal(said)); // (all four pixels ask all three: not within the "if")
    vec4 x, y;
    if (said != 99.0 && all(equal(others, vec3(said)))) {
        places(start + 1 + side, odd - 2.0, x, y);
        found = decoded(added(vec4(1.0, 0.0, 0.0, 0.0), vec4(code)));
        return any(lessThan(off_plane(plane, x, y, textureGather(first, (base + 1.0 + odd) * texel, 1)), vec4(0.03)));
    }
    const vec2 begin = 0.75 - 0.5 * odd;
    const vec3 plane_h = subgroupQuadSwapHorizontal(plane), plane_v = subgroupQuadSwapVertical(plane), plane_d = subgroupQuadSwapDiagonal(plane);
    const vec2 to = 1.0 - 2.0 * odd, other = 1.0 - begin; // (the others of the 2 x 2: how far they lie from this pixel, and their outer columns' weights)
    vec4 own = vec4(0.0), sum_h = vec4(0.0), sum_v = vec4(0.0), sum_d = vec4(0.0);
    [[unroll]] for (int n = 0; n < 2; ++n) {
        const ivec2 b = n == 0 ? side : b1, o = n == 0 ? o0 : o1;
        const vec4 what = n == 0 ? code0 : code1, g = textureGather(first, n == 0 ? at0 : at1, 1);
        const vec2 column = pair_of(b.x, begin.x), row = pair_of(b.y, begin.y), column_o = pair_of(b.x, other.x), row_o = pair_of(b.y, other.y);
        places(start + o, vec2(2 * o) - 4.0 - odd, x, y);
        own += added(share_of(column, row) * clamp(1.5 - 150.0 * off_plane(plane, x, y, g), 0.0, 1.0), what); // (ray_blur.frag's weights)
        sum_h += added(share_of(column_o, row) * clamp(1.5 - 150.0 * off_plane(plane_h, x - to.x, y, g), 0.0, 1.0), what);
        sum_v += added(share_of(column, row_o) * clamp(1.5 - 150.0 * off_plane(plane_v, x, y - to.y, g), 0.0, 1.0), what);
        sum_d += added(share_of(column_o, row_o) * clamp(1.5 - 150.0 * off_plane(plane_d, x - to.x, y - to.y, g), 0.0, 1.0), what);
    }
    const vec2 far = vec2(first_place(start + 4) - px);
    const float w = other.x * other.y * clamp(1.5 - 150.0 * abs(last.y * plane.x - (1.0 + dot(plane.yz, far))), 0.0, 1.0);
    const vec4 sum = own + subgroupQuadSwapHorizontal(sum_h) + subgroupQuadSwapVertical(sum_v) + subgroupQuadSwapDiagonal(sum_d) + added(vec4(w, 0.0, 0.0, 0.0), vec4(code));
    if (sum.x < 4.0) return mean_near(start, odd, begin, base, texel, plane, found);
    found = decoded(sum);
    return true;
}
void main() {
    result = vec4(1.0);
    const uint way = WAY == 9u ? pc.what.y : WAY;
    const bool at_half = (way & FIRST) != 0u, by_mean = (way & MEAN) != 0u;
    const ivec2 own = ivec2(gl_FragCoord.xy), px = at_half ? min(first_place(own), ivec2(pc.size.xy) - 1) : own;
    float depth;
    vec3 found;
    const bool known = by_mean && mean_round(px, depth, found);
    if (!by_mean) depth = texelFetch(scene_depth, px, 0).r;
    const bool there = depth > 1e-6; // (else the sky: map.vert puts it at 1e-7)
    if (by_mean) {
        if (known || !there) { result = there ? vec4(found, 1.0 / (depth * pc.clip_to_world[2].w)) : vec4(1.0, 1.0, 1.0, 1e6); return; } // (as ray_blur.frag's: a the distance)
    } else if (at_half && !there) { result.rg = vec2(coded(vec3(1.0)), 64.0 / 6e4); return; } // (all open, as what lies round it mostly is: mean_round's short way)
    float distance;
    const vec3 p = place_of(px, max(depth, 1e-7), distance);
    // the surface: of the two neighbours on each axis the nearer one, so no normal across an edge
    const vec3 right = place_at(px + ivec2(1, 0)) - p, left = p - place_at(px - ivec2(1, 0));
    const vec3 down = place_at(px + ivec2(0, 1)) - p, up = p - place_at(px - ivec2(0, 1));
    vec3 n = normalize(cross(dot(down, down) < dot(up, up) ? down : up, dot(right, right) < dot(left, left) ? right : left));
    if (dot(n, p) > 0.0) n = -n;
    const vec3 at = pc.camera.xyz + p + n * (0.004 + 0.0012 * distance);
    // (which of the 16 directions a pixel of the 4 x 4 has: worked out for soft shadow edges, one for ray_blur.frag's sum and one for MEAN's. A fifth less error than a dither pattern's)
    const int order[16] = at_half ? int[16](14, 8, 2, 10, 5, 7, 6, 3, 0, 11, 12, 13, 9, 1, 4, 15) : int[16](2, 6, 0, 9, 8, 13, 11, 10, 4, 12, 14, 1, 5, 7, 15, 3);
    const float turn = by_mean ? 0.0 : float(order[(own.y & 3) * 4 + (own.x & 3)]); // 0 .. 15, each once in a block (MEAN's own rays, for things of a pixel or two, by the middle one)
    const float lod = clamp(log2(distance * 0.12), 0.0, 4.0);
    vec3 t, b;
    const int rays = at_half || by_mean ? 1 : max(int(pc.what.z), 1); // (vk_renderer.cpp says 1 to both)
    const float each = 1.0 / float(rays);

    if ((pc.what.x & 65u) != 0u) {
        vec3 sun = normalize(s3_frame.host_sun.xyz);
        if (sun.y < 0.0) sun = -sun;
        const bool lightning = (pc.what.x & 64u) != 0u; // ==== weather ====
        if (lightning) sun = normalize(s3_frame.host_weather_flash.xyz);
        const bool moving_only = (pc.what.x & 128u) != 0u; // the lightmap has everything else's shadow: what moves, where the sun would reach
        const bool faces = there && dot(n, sun) > (moving_only ? 0.0 : -0.05);
        frame_of(sun, t, b);
        float open = -1.0;
        for (int k = 0; k < rays; ++k) {
            if (!faces) continue;
            const vec2 d = disc(turn * float(rays) + float(k), 16.0 * float(rays)) * (lightning ? 0.004 : pc.camera.w);
            const vec3 to = normalize(sun + t * d.x + b * d.y);
            const float through = ray_blocked(at, to, 0.0, 2000.0, moving_only ? RAY_MOVING : RAY_ALL, lod) && !(moving_only && ray_blocked(at, to, 0.0, 2000.0, RAY_STILL, lod)) ? 0.0 : 1.0;
            open = k == 0 ? through : (open * float(k) + through) / float(k + 1);
        }
        if (there) result.r = faces ? open : moving_only ? 1.0 : 0.0;
    }
    if ((pc.what.x & 2u) != 0u) {
        // One of the lamps in reach, each as likely as the share of the light it gives here (as map.frag host_lamp_light has it): over the
        // block, how many of the picked ones are seen is the share of that light that arrives.
        const vec3 lamp_base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature), world = pc.camera.xyz + p;
        float total = 0.0, lights[64]; // each lamp's, for the pick below; -1: out of reach
        int count = 0;
        const uvec2 mask = there ? host_lamp_cell(world) : uvec2(0u);
        uvec2 lamps = mask;
        while ((lamps.x | lamps.y) != 0u) {
            const int i = host_next_light(lamps);
            vec3 l;
            const float reach = host_lamp_reach(i, world, l);
            const float light = reach > 0.0 ? reach * max((dot(n, l) + 0.4) / 1.4, 0.0) * dot(host_lamp_colour(i, lamp_base), vec3(0.2126, 0.7152, 0.0722)) : -1.0;
            total += max(light, 0.0);
            lights[count++] = light;
        }
        float open = -1.0;
        for (int k = 0; k < rays; ++k) {
            if (total <= 0.0) continue;
            float left_over = total * (mod(turn * 5.0 + 3.0, 16.0) + (float(k) + 0.5) * each) / 16.0;
            vec3 to = vec3(0.0);
            lamps = mask;
            count = 0;
            while ((lamps.x | lamps.y) != 0u) {
                const int i = host_next_light(lamps);
                const float light = lights[count++];
                if (light < 0.0) continue;
                left_over -= light;
                to = s3_frame.host_lamps[i].xyz - at;
                if (left_over <= 0.0) break;
            }
            // (stops short of the lamp: its own housing and the top of its post stand there)
            const float far = length(to);
            frame_of(to / far, t, b);
            const vec2 d = disc(turn * float(rays) + float(k), 16.0 * float(rays)) * 0.12;
            const float through = far > 0.8 && ray_blocked(at, normalize(to + t * d.x + b * d.y), 0.0, far - 0.7, RAY_ALL, lod) ? 0.0 : 1.0;
            open = k == 0 ? through : (open * float(k) + through) / float(k + 1);
        }
        if (open >= 0.0) result.g = open;
    }
    if (there && (pc.what.x & 4u) != 0u) {
        frame_of(n, t, b);
        float open = 0.0;
        for (int k = 0; k < 2 * rays; ++k) {
            const vec2 d = disc(turn + 16.0 * float(k), 32.0 * float(rays));
            open += ray_blocked(at, normalize(t * d.x + b * d.y + n * sqrt(max(1.0 - dot(d, d), 0.02))), 0.0, pc.size.z, RAY_ALL, lod) ? 0.0 : 0.5 * each;
        }
        result.b = open;
    }
    if (at_half) result = vec4(coded(result.rgb), 64.0 / distance, 0.0, 0.0);
    else if (by_mean) result.a = distance;
    else result.a = dot(floor(result.rgb * vec3(4.0, 4.0, 8.0) + 0.5), vec3(1.0, 5.0, 25.0)) / 255.0; // (1, 2 or 4 rays a pixel: quarters, for b eighths; vk_renderer.cpp ray_qualities)
}
