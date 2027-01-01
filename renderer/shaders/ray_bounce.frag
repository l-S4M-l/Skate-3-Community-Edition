#version 460
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3) ==== ray tracing ==== (research/RAY_TRACING.md) Path Tracing: the light that comes to a pixel of the world from
// everywhere but the sun and the lamps themselves, followed along paths that bounce off what they meet: the open sky where a path leaves, else the
// light on the surface it finds (the sun, and one of the lamps and glowing things round it, each by a shadow ray) in that surface's colour, and on from there. At half the picture's size or less;
// ray_history.frag and ray_smooth.frag make the few paths a pixel into an even light. Takes the place of host_dynamic_light's sky term (map.frag s3_ray_bounce).
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
#include "host_outdoors.glsl"
#include "ray_scene.glsl"
#include "ray_shade.glsl"
#include "ray_emitters.glsl"
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
#ifndef SUN_MAP
#define SUN_MAP 0 // 1, a sweep's try: at a hit that the still world's shadow map has in the sun, only what moves can stand in the sun's way
#endif
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size;  // xy the picture in pixels, z each()
    uvec4 what; // x (from bit 16 on) which of the short cuts below (vk_renderer.cpp perf_ray_even ..), y the frame's number, z the paths a pixel (the upper half: where the frames before have plenty), w the bounces
} pc;
#include "ray_part.glsl"
layout(location = 0) out vec4 result; // rgb the light, a the pixel's distance
const uint EVEN = 0x10000u, REST = 0x20000u, CHANCE = 0x40000u, WEAK = 0x80000u;

vec3 place_at(ivec2 px, out float distance) {
    // (outside the picture: as far as can be, or a border pixel would measure its slope against itself)
    const bool outside = any(lessThan(px, ivec2(0))) || any(greaterThanEqual(px, ivec2(pc.size.xy)));
    const vec4 p = pc.clip_to_world * vec4((vec2(px) + 0.5) / pc.size.xy * 2.0 - 1.0, outside ? 1e-7 : max(texelFetch(scene_depth, px, 0).r, 1e-7), 1.0);
    distance = 1.0 / p.w;
    return p.xyz / p.w;
}
// Two numbers of a pixel, path and bounce that fill 0..1 evenly over neighbours, and over the frames (golden ratio and R2 steps)
uint mixed(uint v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }
vec2 even(uvec2 px, uint k, uint turn) {
    const float a = 52.9829189 * fract(dot(vec2(px) + 5.588238 * float(k & 63u), vec2(0.06711056, 0.00583715)));
    const uint h = mixed(px.x * 1973u + px.y * 9277u + k * 26699u);
    const float frame = float((turn * (2u * k + 1u)) & 1023u); // (another step for each number of a path: by one step they stayed tied, and a pixel settled on a wrong mean)
    return fract(vec2(a + 0.61803399 * frame, float(h & 0xffffffu) / 16777216.0 + 0.56984029 * frame));
}
// EVEN: the numbers of a bounce, xy its direction, z the light it picks, w whether the path goes on. Even over the pixels round this one (two dither patterns of
// different kinds, turned round for every other bounce) and over a pixel's paths, one after another through the frames, each number by a step of its own. (The
// numbers above step by the golden ratio x (2k + 1), for some k next to a half or a whole: the second path's directions and its third bounce were worse than chance.)
const vec4 STEPS[4] = vec4[4](vec4(0.559230, 0.296931, 0.128717, 0.618034), vec4(0.531631, 0.628863, 0.781606, 0.414214),
                              vec4(0.228224, 0.580273, 0.378792, 0.302776), vec4(0.563799, 0.765761, 0.628960, 0.192582));
vec4 numbers(uint path, uint paths, uint bounce, uint turn) {
    if ((pc.what.x & EVEN) == 0u) return vec4(even(uvec2(gl_FragCoord.xy), path * 8u + bounce, turn), even(uvec2(gl_FragCoord.xy), path * 8u + bounce + 4u, turn).yx);
    const vec2 own = floor(gl_FragCoord.xy), p = ((bounce & 1u) == 0u ? own : own.yx) + 5.588238 * float(bounce);
    const float a = 52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))), b = dot(p, vec2(0.75487767, 0.56984029));
    const float c = 52.9829189 * fract(dot(p + vec2(61.7, 13.1), vec2(0.00583715, 0.06711056)));
    return fract(vec4(a, b, c, a + 2.0 * b) + float((turn & 1023u) * paths + path) * STEPS[bounce & 3u]);
}
vec3 toward(vec3 n, vec2 u) { // cosine weighted
    const vec3 t = normalize(cross(abs(n.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), n)), b = cross(n, t);
    const float r = sqrt(u.x), a = 6.2831853 * u.y;
    return normalize(t * (r * cos(a)) + b * (r * sin(a)) + n * sqrt(max(1.0 - u.x, 0.0)));
}
// The sky in a direction, so that all of an open sky gives what ray_sky_light gives. Its sun is lit apart (ray_sun_light): cut off.
vec3 clouded(vec3 light) { // ==== weather ==== (host_weather_overcast)
    return s3_frame.host_weather.y > 0.0 ? mix(light, vec3(dot(light, vec3(0.2126, 0.7152, 0.0722))), s3_frame.host_weather_light.w) * s3_frame.host_weather_light.y : light;
}
vec3 sky_toward(vec3 d) {
    if (!ray_own_sky()) return clouded(0.16 * mix(vec3(0.62, 0.56, 0.48), vec3(0.95, 1.0, 1.1), smoothstep(-0.2, 0.4, d.y)));
    const vec3 e = ray_sky_turn(vec3(d.x, max(d.y, 0.0175), d.z));
    const vec2 at = vec2(atan(e.x, -e.z) * (0.5 / 3.14159265) + 0.5, acos(clamp(e.y, -1.0, 1.0)) / 3.14159265);
    const vec3 seen = textureLod(sampler2D(host_sky_map, samplers[0]), at, 0.0).rgb;
    const float scale = s3_frame.host_sky_sun.w * (0.16 / 0.35), most = 6.0 * max(s3_frame.host_light.z, 1e-3);
    return clouded(seen * min(1.0, most / max(dot(seen, vec3(0.2126, 0.7152, 0.0722)), 1e-6)) * scale);
}
// One of the lamps and the glowing things that reach p (`pick` 0..1), each as likely as its share of the light, and a ray to it: right on the average.
// `carried`: how much of the light there its path takes back to the pixel
vec3 near_light(vec3 p, vec3 n, float pick, float carried) {
    const vec3 luma = vec3(0.2126, 0.7152, 0.0722), lamp_base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature);
    vec3 chosen = vec3(0.0), goal = p;
    float total = 0.0, its = 1.0, housing = 0.7; // (a lamp's own housing and the top of its post stand round it)
    int glow = -1;
    uvec2 lamps = s3_frame.host_lamp_params.x > 0.0 ? host_lamp_cell(p) : uvec2(0u);
    while ((lamps.x | lamps.y) != 0u) {
        const int i = host_next_light(lamps);
        vec3 l;
        const float reach = host_lamp_reach(i, p, l);
        if (reach <= 0.0) continue;
        const vec3 light = host_lamp_colour(i, lamp_base) * (reach * max((dot(n, l) + 0.4) / 1.4, 0.0) * 15.0 * s3_frame.host_lamp_params.z);
        const float w = dot(light, luma);
        if (w <= 0.0) continue;
        total += w;
        const float share = w / total;
        if (pick < share) chosen = light, its = w, goal = s3_frame.host_lamps[i].xyz, pick /= share;
        else pick = (pick - share) / (1.0 - share);
    }
    const int first = glow_cell(p);
    const float points = glow_points();
    uint two = first >= 0 ? glow_two(first, 0) : 0u;
    for (int k = 1; two != 0u; ++k) {
        const uint now = two;
        two = glow_two(first, k);
        const vec2 both = glow_from_two(now, p, n, points);
        for (int j = 0; j < 2; ++j) {
            const float w = j == 0 ? both.x : both.y;
            if (w <= 0.0) continue;
            total += w;
            const float share = w / total;
            if (pick < share) glow = int(j == 0 ? now & 0xffffu : now >> 16) - 1, its = w, pick /= share;
            else pick = (pick - share) / (1.0 - share);
        }
    }
    if (total * carried <= glow_unseen()) return vec3(0.0);
    if (glow >= 0) chosen = glow_colour(uint(glow)) * its, goal = ray_emitters[glow].at.xyz, housing = 0.1;
    const vec3 to = goal - p;
    const float far = length(to);
    if (far > housing + 0.1 && ray_blocked(p, to / far, 0.0, far - housing, RAY_ALL, 2.0)) return vec3(0.0);
    return chosen * (total / its);
}
#if SUN_MAP
layout(set = 0, binding = 11) uniform texture2D shadow_world_depth; // map.frag's (host_world_shadow): the still world as the sky's sun sees it, 58 m round the camera
layout(set = 0, binding = 6) uniform sampler shadow_point_sampler;
uint sun_stops(RayHit hit) { // what can stand between the sun and a hit
    if (s3_frame.host_light.y != 1.0) return RAY_ALL; // (the lightmap's sun, or no map this frame)
    const vec4 p = vec4(hit.place + hit.normal * 0.08, 1.0);
    const vec3 at = vec3(dot(s3_frame.world_row[0], p), dot(s3_frame.world_row[1], p), dot(s3_frame.world_row[2], p));
    if (max(abs(at.x), abs(at.y)) >= 0.99) return RAY_ALL;
    const vec4 depth = textureGather(sampler2D(shadow_world_depth, shadow_point_sampler), vec2(at.x * 0.5 + 0.5, 0.5 - at.y * 0.5));
    return all(greaterThanEqual(depth, vec4(at.z - 0.0015))) ? RAY_MOVING : RAY_ALL; // (leaves are solid in the map: what it has in the shade may be in the sun)
}
#else
uint sun_stops(RayHit hit) { return RAY_ALL; }
#endif
vec3 light_on(RayHit hit, float pick, float carried) {
    vec3 light = near_light(hit.place, hit.normal, pick, carried);
    const vec3 sun = ray_sun_direction();
    const float facing = dot(hit.normal, sun);
    const vec3 shines = ray_sun_light(); // (none under thick clouds: no ray)
    if (facing > 0.0 && any(greaterThan(shines, vec3(0.0))) && !ray_blocked(hit.place, sun, 0.0, 2000.0, sun_stops(hit), 2.0)) light += shines * facing;
    return light;
}

void main() {
    const ivec2 px = whole_of(ivec2(gl_FragCoord.xy));
    result = vec4(0.0, 0.0, 0.0, 6e4); // (the sky: about as much as a half float holds)
    const float depth = texelFetch(scene_depth, px, 0).r;
    if (depth <= 1e-6) return;
    float distance, other;
    const vec3 p = place_at(px, distance);
    uint paths = pc.what.z & 0xffffu, turn = pc.what.y;
    const uint few = pc.what.z >> 16;
    const bool rests = (pc.what.x & REST) != 0u;
    const vec3 clip = vec3((vec2(px) + 0.5) / pc.size.xy * 2.0 - 1.0, depth);
    const uint seen = paths > few || rests ? ray_seen(clip, distance, false, pc.size.xy, each()) : 0u;
    if (seen >= RAY_PLENTY) paths = min(paths, few);
    // REST: once 24 frames' light is there every other tile of 8 x 8 rests, and gives back the light it has (ray_history.frag adds it to itself). Tiles, not single
    // pixels: the card works through whole groups of neighbours. Of two frames a tile traces one, by chance the first or the second: by strict turns a place that moves
    // on by a tile a frame would never have been traced. Not round the skater (ray_known.zw), where the light changes as he moves. Where 60 frames' light is there (ray_history.frag
    // counts on past the ones it holds) one frame of four: each new ray counts as much as before, so the light is as even, but follows a change in twice the frames. Hence not within 12 m of
    // him: from 3 m on his own soft shadow stayed behind him for up to 2.6 % of the light more than by one of two; from 12 m on 0.8 %.
    const vec2 off = pc.camera.xz + p.xz - ray_known.zw;
    if (rests && seen >= 24u && dot(off, off) > 9.0) {
        const uvec2 tile = uvec2(gl_FragCoord.xy) >> 3;
        const uint s = seen >= 60u && dot(off, off) > 144.0 ? 2u : 1u, now = turn;
        turn >>= s; // (its numbers go on one by one)
        if (((((tile.x + tile.y) & 1u | (tile.y & 1u) << 1) ^ now ^ mixed(turn)) & ((1u << s) - 1u)) != 0u) {
            const vec4 h = ray_to_last * vec4(clip, 1.0), kept = texelFetch(history, ivec2((h.xy / h.w * 0.5 + 0.5) * pc.size.xy) / each(), 0);
            if (abs(kept.a - h.w * distance) <= 0.015 * h.w * distance + 0.03) { result = vec4(kept.rgb, distance); return; } // (ray_history.frag's own test: it keeps this light)
        }
    }
    const vec3 right = place_at(px + ivec2(1, 0), other) - p, left = p - place_at(px - ivec2(1, 0), other);
    const vec3 down = place_at(px + ivec2(0, 1), other) - p, up = p - place_at(px - ivec2(0, 1), other);
    vec3 n = normalize(cross(dot(down, down) < dot(up, up) ? down : up, dot(right, right) < dot(left, left) ? right : left));
    if (dot(n, p) > 0.0) n = -n;
    const vec3 at = pc.camera.xyz + p + n * (0.004 + 0.0012 * distance);
    vec3 sum = vec3(0.0);
    for (uint path = 0u; path < paths; ++path) {
        vec3 from = at, facing = n, through = vec3(1.0);
        for (uint bounce = 0u; bounce < pc.what.w; ++bounce) {
            const vec4 number = numbers(path, paths, bounce, turn);
            const vec3 direction = toward(facing, number.xy);
            const RayHit hit = ray_find(from, direction, 400.0, RAY_ALL, 0.3);
            if (!hit.found) { sum += through * sky_toward(direction); break; }
            if (hit.glow > 0.0) break; // (its light is near_light's, and on the first surface ray_glow.frag's: met by chance it was a bright speck)
            through *= hit.colour;
            sum += min(through * light_on(hit, number.z, (pc.what.x & WEAK) != 0u ? dot(through, vec3(0.2126, 0.7152, 0.0722)) : 1.0), vec3(3.0));
            if (bounce + 1u == pc.what.w) { sum += through * ray_sky_light(hit.normal) * ray_baked_open(hit); break; } // where the path is cut off
            if ((pc.what.x & CHANCE) != 0u) { // a path that carries little goes on only now and then, and then counts for the ones that ended
                const float goes = clamp(2.0 * max(through.r, max(through.g, through.b)), 0.25, 1.0);
                if (number.w >= goes) break;
                through /= goes;
            }
            from = hit.place, facing = hit.normal;
        }
    }
    result = vec4(sum / float(paths), distance);
}
