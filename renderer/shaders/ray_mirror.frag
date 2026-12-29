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
// is wet ground. Then one mirror ray, and what it finds as the game would draw it. Where it finds the sky the game's own reflection stays.
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
#include "ray_scene.glsl"
#include "ray_shade.glsl"
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size;  // xy the picture in pixels, w the frame's exposure (map.frag pc.extra.y x .z)
    uvec4 what;
} pc;
layout(location = 0) out vec4 result; // rgb the reflection (display values, as the cubes'), a the distance of the surface that shows it, 0 none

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

void main() {
    result = vec4(0.0);
    const float depth = texelFetch(scene_depth, ivec2(gl_FragCoord.xy), 0).r;
    const vec4 h = pc.clip_to_world * vec4(gl_FragCoord.xy / pc.size.xy * 2.0 - 1.0, max(depth, 1e-6), 1.0);
    const float along = 1.0 / h.w;                // the pixel's distance along the view, as gl_FragCoord.w has it
    const float far = min(length(h.xyz) * along, 400.0);
    const float slope = fwidth(far);
    const vec3 view = normalize(h.xyz);
    RayHit seen = ray_find(pc.camera.xyz, view, far, RAY_GLASS, 0.0005);
    if (!seen.found) {
        if (depth <= 1e-6) return;
        // the pre-pass's own surface, by a ray that starts just before it
        const float back = 0.02 + 0.004 * far + min(slope, 0.5 * far); // (4x: the depth is the pixel's first sample's)
        seen = ray_find(pc.camera.xyz + view * (far - back), view, 2.0 * back, RAY_STILL, 0.0005);
        if (!seen.found) return;
        seen.distance += far - back;
        const bool wet = (s3_frame.host_weather_ground.y > 0.0 || s3_frame.host_weather_extra.w > 0.0) && seen.normal.y > 0.7;
        if (!seen.shiny && !wet && (pc.what.x & 256u) == 0u) return; // (256, SKATE3_RAYS alone: every surface as a mirror would show it, beside the real picture)
    }
    const vec3 mirrored = reflect(view, seen.normal);
    const bool itself = (pc.what.x & 256u) != 0u;
    const RayHit there = itself ? seen : ray_find(seen.place, mirrored, 300.0, RAY_ALL, 0.002);
    if (!there.found) return;
    if (there.glow > 0.0) { result = vec4(veiled(tone(there.colour * there.glow * pc.size.w), mirrored, there.distance), seen.distance / length(h.xyz)); return; }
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
    result = vec4(veiled(tone(there.colour * light * (pc.size.w * shown)), mirrored, there.distance), seen.distance / length(h.xyz));
}
