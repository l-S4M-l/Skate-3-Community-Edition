#version 460
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3) ==== ray tracing ==== (research/RAY_TRACING.md) Reflections: what the shiny surface at a pixel reflects, for the
// world pass's own look-ups of a reflection (map.frag s3_host_cube, the wet ground). First which surface that is: a pane of glass in front of the
// pre-pass's surface (in no depth: the glass is drawn later), else that surface itself where its material has a reflection in the game, or where it
// is wet ground. Then one mirror ray off its bumps, a little to the side by its grain, and what it finds as the game would draw it. Where it finds the sky the game's own reflection stays.
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
#include "host_outdoors.glsl"
#include "ray_scene.glsl"
#include "ray_shade.glsl"
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size;  // xy the picture in pixels, w the frame's exposure (map.frag pc.extra.y x .z)
    uvec4 what;
} pc;
layout(location = 0) out vec4 result; // rgb the reflection (display values, as the cubes'), a the distance of the surface that shows it, 0 none, below 0 the water on wet ground. A ray that met the sky: -1 - what the lamps add to it

vec3 tone(vec3 x) { // map.frag tone_out
    const vec3 t = clamp(1.0 - x, 0.0, 1.0);
    return clamp(sqrt(max((max(x * 0.25 + 0.75, vec3(1.0)) - t * t) * 0.5, vec3(0.0))) * 1.41, 0.0, 1.0);
}

// The fog and the weather's haze over what is reflected, by its own distance (map.frag host_fog_amount, host_fog_colour)
vec3 veiled(vec3 shown, vec3 direction, float distance) {
    const int mode = int(s3_frame.host_atmos.x);
    float clear = 1.0;
    if (mode > 0) {
        const bool look = s3_frame.host_fog_look.w > 0.0;
        const float most = mode == 1 ? 0.6 : mode == 2 ? 0.75 : 0.88, density = look ? s3_frame.host_fog_look.x : 1.0;
        clear = 1.0 - (1.0 - pow(1.0 - most, density)) * (1.0 - exp(-max(distance - (look ? s3_frame.host_fog_look.y : 60.0), 0.0) / (mode == 1 ? 400.0 : mode == 2 ? 200.0 : 100.0) * density));
    }
    if (s3_frame.host_weather_haze.y > 0.0)
        clear *= 1.0 - s3_frame.host_weather_haze.y * (1.0 - exp(-max(distance - s3_frame.host_weather_haze.z, 0.0) / s3_frame.host_weather_haze.x));
    if (clear >= 1.0) return shown;
    vec3 fog = vec3(0.62, 0.66, 0.72);
    if (s3_frame.host_sky.x != 0.0) fog = tone(ray_sky_diffuse(normalize(vec3(direction.x, 0.6 * length(direction.xz) + 1e-3, direction.z))) / 3.14159265 * s3_frame.host_sky.z);
    if (s3_frame.host_fog_look.w > 0.0) {
        const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
        if (s3_frame.host_fog_tint.w > 0.0) fog = s3_frame.host_fog_tint.rgb * (dot(fog, luma) / max(dot(s3_frame.host_fog_tint.rgb, luma), 1e-4));
        fog = clamp(fog * s3_frame.host_fog_look.z, 0.0, 1.0);
    }
    return mix(mix(fog, s3_frame.host_weather_fog.rgb, s3_frame.host_weather_fog.w), shown, clear);
}

vec3 map_there(uint id, vec2 uv, float per_pixel) {
    const vec2 texels = vec2(textureSize(sampler2D(textures[nonuniformEXT(id)], samplers[0]), 0));
    return textureLod(sampler2D(textures[nonuniformEXT(id)], samplers[0]), uv, log2(max(per_pixel * sqrt(texels.x * texels.y), 1.0))).rgb;
}
// How a surface lies there, as its own program in the game has it (RECOVERED: the generated s3_world_baseenvironmentreflective_defaultPS, Skate 2's baseenvironment, Skate 1's environmentmap):
// the corners' normal turned by its normal map and the fine one over it, `bumps` of them. grain: how far its smallest facets lean (their tangent), from the power of the sun's highlight on it:
// 10 .. 300 by its gloss map's green in Skate 3 (Skate 2 keeps half of it there), one number a material in Skate 1. A pane of glass has no normal map there.
vec3 surface_of(RayHit hit, vec3 view, float pixel, float bumps, out float grain) {
    vec3 n = dot(hit.smooth_normal, hit.smooth_normal) > 0.25 ? normalize(hit.smooth_normal) : hit.normal;
    if (dot(n, hit.normal) < 0.0) n = -n;
    grain = 0.04; // (a surface without its own program: the smoothest there is with one)
    if (hit.bank == 0u) return n;
    const bool skate1 = (hit.ramp & 536870912u) != 0u; // (map.frag SKATE1_RAMP_BIT)
    const uint normal = ray_bank[hit.bank + 33u], gloss = ray_bank[hit.bank + 34u], fine = ray_bank[hit.bank + 36u]; // (its words 34, 35, 37)
    const float per_pixel = hit.uv_metre * pixel * hit.distance / sqrt(max(-dot(n, view), 0.1)) * 0.25; // (two mips finer than one ray's: sixteen pixels add up)
    const float shine = skate1 || gloss == 0u ? 1.0 : min(map_there(gloss, hit.uv, per_pixel).g * ((hit.flags & 8192u) != 0u ? 2.0 : 1.0), 1.0);
    grain = min(skate1 ? sqrt(2.0 / (2.0 + max(uintBitsToFloat(ray_bank[hit.bank + 61u]), 0.0))) : 1.0 / sqrt(20.0 + 580.0 * shine), 0.25);
    if (normal == 0u || bumps <= 0.0) return n;
    vec3 bump = 2.0 * map_there(normal, hit.uv, per_pixel) - 1.0;
    if (fine != 0u && !skate1) {
        const float scale = uintBitsToFloat(ray_bank[hit.bank + 20u]);
        bump.xy += 2.0 * map_there(fine, vec2(0.0, 1.0) + (hit.uv - vec2(0.0, 1.0)) * scale, per_pixel * scale).xy - 1.0;
    }
    return normalize((cross(hit.binormal.xyz, hit.smooth_normal) * (hit.binormal.w * bump.x) + hit.binormal.xyz * bump.y) * bumps + n * max(bump.z, 0.1));
}

// The street lamps in wet ground: their own light off its grain toward the eye (Beckmann's facets, as the rays lean), each where nothing stands between. The few rays would meet one by chance.
// HOST: a fiftieth of it, and never more than white. Truly a lamp is hundreds of times brighter than the ground it lights: a white pool round every glint.
vec3 lamps_in(vec3 p, vec3 n, vec3 view, float grain) {
    vec3 sum = vec3(0.0);
    if (s3_frame.host_lamp_params.x <= 0.0) return sum;
    const vec3 base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature);
    const float wide = 2.0 * grain * grain + 0.0003; // (the bumps the block cannot hold, and the lamp's own size)
    uvec2 lamps = host_lamp_cell(p);
    while ((lamps.x | lamps.y) != 0u) {
        const int i = host_next_light(lamps);
        vec3 l;
        const float reach = host_lamp_reach(i, p, l), c = dot(n, normalize(l - view)), c2 = c * c, far = distance(s3_frame.host_lamps[i].xyz, p);
        if (reach <= 0.0 || c <= 0.2 || l.y <= 0.0) continue;
        const vec3 light = host_lamp_colour(i, base) * (0.02 * 15.0 * pc.size.w * s3_frame.host_lamp_params.z * reach * exp((c2 - 1.0) / (c2 * wide)) / (4.0 * wide * c2 * c2 * max(-dot(n, view), 0.1)));
        if (max(light.r, light.g) > 0.02 && !(far > 0.8 && ray_blocked(p, l, 0.0, far - 0.7, RAY_ALL, 2.0))) sum += light; // (short of its own housing, as ray_light.frag)
    }
    return tone(sum / (1.0 + sum));
}

void main() {
    result = vec4(0.0);
    const float depth = texelFetch(scene_depth, ivec2(gl_FragCoord.xy), 0).r;
    const vec4 h = pc.clip_to_world * vec4(gl_FragCoord.xy / pc.size.xy * 2.0 - 1.0, max(depth, 1e-6), 1.0);
    const float along = 1.0 / h.w;                // the pixel's distance along the view, as gl_FragCoord.w has it
    const float far = min(length(h.xyz) * along, 400.0);
    const float slope = fwidth(far);
    const vec3 view = normalize(h.xyz);
    const float pixel = length(dFdx(view));
    RayHit seen = ray_find(pc.camera.xyz, view, far, RAY_GLASS, 0.0005);
    bool wet = false;
    if (!seen.found) {
        if (depth <= 1e-6) return;
        // the pre-pass's own surface, by a ray that starts just before it
        const float back = 0.02 + 0.004 * far + min(slope, 0.5 * far); // (4x: the depth is the pixel's first sample's)
        seen = ray_find(pc.camera.xyz + view * (far - back), view, 2.0 * back, RAY_STILL, 0.0005);
        if (!seen.found) return;
        seen.distance += far - back;
        wet = (s3_frame.host_weather_ground.y > 0.0 || s3_frame.host_weather_extra.w > 0.0) && seen.normal.y > 0.7 && (seen.flags & 262144u) == 0u && // (map.frag FLAG_SOFT_GROUND)
              ray_rained_on(seen.place) > 0.0;
        if (!seen.shiny && !wet && (pc.what.x & 256u) == 0u) return; // (256, SKATE3_RAYS alone: every surface as a mirror would show it, beside the real picture)
    }
    float grain, pool = 0.0;
    if (wet) {
        const float field = host_puddle_field(seen.place.xz), stands = host_puddle_stands();
        pool = smoothstep(0.975, 0.995, seen.normal.y) * max(host_puddle(field) * s3_frame.host_weather_ground.y, s3_frame.host_weather_extra.w > 0.0 ? smoothstep(stands - 0.015, stands + 0.015, field) : 0.0);
    }
    vec3 n = surface_of(seen, view, pixel, wet ? 0.6 * (1.0 - pool) : 1.0, grain);
    if (wet) {
        // damp ground keeps most of its bumps; standing water lies flat over them, broken up by what falls into it: its rings, and small waves
        const float rain = s3_frame.host_weather.x >= 2.0 ? s3_frame.host_weather_extra.x : 0.0;
        if (pool > 0.0) {
            const vec2 at = seen.place.xz * 7.0, drift = vec2(0.9, 0.4) * s3_frame.host_weather.z;
            vec2 waves = (vec2(wx_noise(at + drift), wx_noise(at + 7.7 - drift)) - 0.5) * (0.01 + 0.05 * rain);
            if (rain > 0.0) waves += host_rain_ripples(seen.place.xz, s3_frame.host_weather.z, 0.6 + 0.8 * s3_frame.host_weather_ground.w) * rain;
            n = normalize(n - vec3(waves.x, 0.0, waves.y) * pool);
        }
        grain = mix(0.1, 0.005 + 0.02 * rain, pool);
    }
    // each pixel of a 4 x 4 block by another of the grain's facets: the world pass takes the block's mean (map.frag s3_ray_block)
    vec3 t, b;
    frame_of(n, t, b);
    const float turn = ray_turn(ivec2(gl_FragCoord.xy)), lean = grain * sqrt(-log(1.0 - (turn + 0.5) / 16.0)), way = turn * 2.3999632;
    vec3 mirrored = reflect(view, normalize(n + lean * (cos(way) * t + sin(way) * b)));
    mirrored = normalize(mirrored + seen.normal * max(0.02 - dot(mirrored, seen.normal), 0.0)); // (never into the surface itself)
    const bool itself = (pc.what.x & 256u) != 0u;
    const RayHit there = itself ? seen : ray_find(seen.place, mirrored, 300.0, RAY_ALL, max(0.002, grain));
    const vec3 lamps = wet && !itself ? lamps_in(seen.place, n, view, grain) : vec3(0.0);
    result.a = (wet ? -seen.distance : seen.distance) / length(h.xyz);
    if (!there.found) { result.rgb = -1.0 - lamps; return; }
    if (there.glow > 0.0) { result.rgb = veiled(tone(there.colour * there.glow * pc.size.w), mirrored, there.distance); result.rgb += lamps * (1.0 - result.rgb); return; }
    vec3 light = ray_lamp_light(there.place, there.normal);
    const vec3 baked = s3_frame.host_light.x == 0.0 ? ray_baked(there) : vec3(-1.0);
    if (baked.x >= 0.0) light += baked * ((ray_own_sky() ? host_sky_level() : 1.0) * mix(1.0, s3_frame.host_weather_light.z, s3_frame.host_weather.y)); // without Dynamic Lighting: the lightmap's light, the sun in it
    else {
        light += ray_sky_light(there.normal) * ray_baked_open(there);
        const vec3 sun = ray_sun_direction();
        const float facing = dot(there.normal, sun);
        if (facing > 0.0 && !ray_blocked(there.place, sun, 0.0, 2000.0, RAY_ALL, 2.0)) light += ray_sun_light() * facing;
    }
    if ((there.flags & 8192u) != 0u) light /= ray_foreign_scale(there); // ==== skate 1 / skate 2 worlds ==== they are drawn at their own games' brightness
    light *= there.piece; // ==== city layer ====
    light *= 1.0 + 2.2 * s3_frame.host_weather.w; // ==== weather ==== the lightning's
    // what the world's own programs make of the same light: their overlays, details and terms dim the bare picture x light, each by its own amount. HOST, measured
    // (SKATE3_RAYS=272 beside the picture itself, University by day and by night): sunlit ground 0.35, trees 0.43, walls 0.29 .. 0.48, the median pixel 0.6.
    const float shown = 0.45;
    result.rgb = veiled(tone(there.colour * light * (pc.size.w * shown)), mirrored, there.distance);
    result.rgb += lamps * (1.0 - result.rgb);
}
