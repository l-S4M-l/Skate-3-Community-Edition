#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3): the Clouds pack's march. Each pixel of a small target walks through the
// cloud layer, a flat slab of the world, a little further along its ray each frame, and is averaged with where the same air was in the
// last frame's picture.
#include "clouds.glsl"
#include "clouds_density.glsl"
layout(location = 0) out vec4 colour;
layout(location = 1) out vec4 place;

float toward_sun(vec3 at, Sky s) { // how much cloud stands between here and the sun
    float sum = 0.0, step_length = 28.0;
    vec3 p = at;
    for (int i = 0; i < 5; ++i) {
        p += c.sun.xyz * step_length;
        sum += density(p, s, false) * step_length;
        step_length *= 1.8;
    }
    return sum;
}
float phase(float cosine, float g) { return (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * cosine, 1.5); }

// The last frame's picture between its pixels, without the blur plain filtering adds each frame (Catmull-Rom in five taps, its corners left out)
vec4 sharp(vec2 uv) {
    const vec2 at = uv * c.size.xy, mid = floor(at - 0.5) + 0.5, f = at - mid;
    const vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f), w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), w12 = w1 + w2;
    const vec2 p0 = (mid - 1.0) / c.size.xy, p1 = (mid + w2 / w12) / c.size.xy, p3 = (mid + 2.0) / c.size.xy;
    const vec4 sum = textureLod(cloud_colour, vec2(p1.x, p0.y), 0.0) * (w12.x * w0.y) + textureLod(cloud_colour, vec2(p0.x, p1.y), 0.0) * (w0.x * w12.y) + textureLod(cloud_colour, p1, 0.0) * (w12.x * w12.y) +
                     textureLod(cloud_colour, vec2(p3.x, p1.y), 0.0) * (w3.x * w12.y) + textureLod(cloud_colour, vec2(p1.x, p3.y), 0.0) * (w12.x * w3.y);
    return clamp(sum / (w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y), vec4(0.0), vec4(8.0, 8.0, 8.0, 1.0));
}
// The same air in the last frame's picture: where it was then, the view and the wind taken back.
bool last_frame(float t, vec3 dir, out vec4 old, out vec4 old_place) {
    if (c.look.w < 0.5) return false;
    vec3 was = c.camera.xyz + dir * t - c.last_camera.xyz;
    was.xz -= c.layer.zw * c.last_camera.w;
    const vec4 q = c.last_clip * vec4(was, 1.0);
    const vec2 uv = q.xy / q.w * 0.5 + 0.5;
    if (q.w <= 0.0 || any(lessThan(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) return false;
    old = sharp(uv);
    old_place = texelFetch(cloud_place, ivec2(uv * c.size.xy), 0);
    return true;
}

// One ray through the slab from near_t to far_t.
void walk(vec3 dir, float near_t, float far_t) {
    const int steps = int(c.look.y);
    const float step_length = (far_t - near_t) / float(steps);
    const float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + c.look.z * 0.61803399);
    const float cosine = dot(dir, c.sun.xyz);
    // the display's colours, not physical light: the game's sky is a picture in them (before its x 1.41)
    const float low = 1.0 - smoothstep(0.05, 0.45, c.sun.y); // a low sun is warmer
    const float dull = c.storm.w;
    // under a night map's own sky (sun.w, its light, is low) the moon lights them, in that sky's hue: their shaded side sinks into it, and what
    // the town throws up hangs warm under them
    const float night = c.map.z > 0.0 ? (1.0 - smoothstep(0.25, 0.55, c.sun.w)) * (1.0 - dull) : 0.0;
    const vec3 hue = mix(vec3(1.0), vec3(c.map.z, 1.0, c.map.w) / dot(vec3(c.map.z, 1.0, c.map.w), vec3(0.2126, 0.7152, 0.0722)), night), town = vec3(0.26, 0.17, 0.08) * night;
    // fair weather: white, light grey below; under the Weather mod's sky: its own grey
    const vec3 lit = mix(mix(vec3(0.76, 0.755, 0.745), vec3(0.76, 0.63, 0.50), low), c.storm.rgb * 1.12, dull) * (1.0 + 0.45 * night);
    const vec3 shade = mix(mix(vec3(0.49, 0.535, 0.60), vec3(0.43, 0.41, 0.48), low) * c.map.x, c.storm.rgb * 0.80, dull) * (1.0 - 0.50 * night);
    const float glow = mix(phase(cosine, 0.75), phase(cosine, -0.2), 0.6) * 0.5;
    float clear = 1.0, distance_sum = 0.0;
    vec3 light = vec3(0.0);
    for (int i = 0; i < steps; ++i) {
        const float t = near_t + (float(i) + jitter) * step_length;
        const vec3 at = c.camera.xyz + dir * t;
        const Sky s = sky_at(at);
        const float d = density(at, s, true);
        if (d <= 0.0) continue;
        const float shadow = toward_sun(at, s) * mix(0.0085, 0.010, dull);
        const float sunlight = (0.65 * exp(-shadow) + 0.35 * exp(-shadow * 0.22)) * (1.0 - 0.2 * exp(-d * 6.0)); // thin edges scatter less
        const float h = (at.y - c.layer.x) / (c.layer.y - c.layer.x);
        // a closed sky has no sunlit sides to show its shape: heavy bellies and thinner, lighter places instead
        float belly = 1.0;
        if (dull > 0.0) {
            const vec3 p = air(at);
            const float lumps = 0.65 * texture(cloud_noise, p / vec3(2400.0, 1200.0, 2400.0) + 0.37).r + 0.35 * texture(cloud_noise, p / 800.0).r;
            belly = 1.0 + dull * mix(0.6, 0.17, smoothstep(0.25, 0.5, c.storm.g)) * (0.95 - 2.0 * smoothstep(0.1, 0.9, lumps)); // a storm's stronger than a white sky's
        }
        // fair weather: a flat underside in its own, bluer shade where the cloud is thick, a wisp lit through; the brightest toward the sun with little cloud before it
        const float deep = 1.0 - exp(-shadow * 1.3);
        const vec3 under = mix(vec3(1.08), mix(vec3(0.86, 0.875, 0.895), vec3(1.08), smoothstep(0.0, 0.5, h)) * (1.0 - 0.12 * d), deep);
        const vec3 fair = shade * under + (lit - shade * 0.8) * sunlight * (0.74 + min(glow, 1.2) * (0.20 + 0.50 * exp(-shadow * 1.5)));
        const vec3 closed = belly * (shade * mix(0.9, 1.08, h) + (lit - shade * 0.8) * sunlight * 0.85);
        const vec3 here = mix(fair, closed, dull) * hue + town * (1.0 - smoothstep(0.0, 0.45, h));
        const float stop = exp(-d * mix(0.011 + 0.012 * d, 0.018, dull) * step_length), taken = clear * (1.0 - stop);
        light += here * taken;
        distance_sum += t * taken;
        clear *= stop;
        if (clear < 0.02) { light /= 1.0 - clear; distance_sum /= 1.0 - clear; clear = 0.0; break; } // (what is left is taken as more of the same)
    }
    float cover = 1.0 - clear;
    if (cover > 0.001) {
        const float t = distance_sum / cover, keep = exp(-pow(t / (reach * 0.62), 2.0)); // into the sky's own haze
        // the farther the paler, its light and its dark side alike: near and far pieces come apart
        light = mix((mix(shade, lit, 0.55) * hue + town * 0.5) * cover, light, mix(exp(-t / 11000.0), 1.0, dull));
        colour = vec4(light * c.sun.w, cover) * keep;
        place = vec4(t, 1.0, 0.0, 0.0);
    } else place = vec4(0.0, 1.0, 0.0, 0.0);
}

void main() {
    colour = vec4(0.0);
    place = vec4(0.0);
    const vec4 far = c.to_world * vec4(gl_FragCoord.xy / c.size.xy * 2.0 - 1.0, 1e-4, 1.0);
    const vec3 dir = normalize(far.xyz / far.w);
    // the part of the ray in the slab
    float near_t = 0.0, far_t = reach;
    if (abs(dir.y) > 1e-4) {
        const float a = (c.layer.x - c.camera.y) / dir.y, b = (c.layer.y - c.camera.y) / dir.y;
        near_t = max(min(a, b), 0.0);
        far_t = min(max(a, b), reach);
    } else if (c.camera.y < c.layer.x || c.camera.y > c.layer.y) far_t = -1.0;
    const bool inside = far_t > near_t;
    far_t = min(far_t, near_t + 5000.0);

    // every other block of four pixels walks this frame; the rest take theirs from the last one
    const ivec2 at = ivec2(gl_FragCoord.xy), block = at / 2;
    vec4 old, old_place;
    bool walks = inside;
    if (inside && ((block.x + block.y + int(c.look.z)) & 1) != 0) {
        const float seen = texelFetch(cloud_place, at, 0).r;
        if (last_frame(seen > 0.0 ? seen : mix(near_t, far_t, 0.5), dir, old, old_place) && old_place.g > 0.5) {
            colour = old;
            place = old_place;
            walks = false;
        }
    }
    if (walks) walk(dir, near_t, far_t);

    // The least and the most of what the block's four pixels found (they all walk, or none does). The last frames may not say anything far outside it: that is
    // where a cloud was and is no more, or has just come.
    const vec2 side = vec2(1 - 2 * (at & 1));
    const vec4 beside = colour + side.x * dFdxFine(colour);
    vec4 least = min(colour, beside), most = max(colour, beside);
    least = min(least, least + side.y * dFdyFine(least));
    most = max(most, most + side.y * dFdyFine(most));
    if (walks && last_frame(place.r > 0.0 ? place.r : mix(near_t, far_t, 0.5), dir, old, old_place)) {
        const vec4 room = (most - least) * 0.3 + 0.01, held = clamp(old, min(least, colour - room), max(most, colour + room));
        // up to twelve frames where nothing changes, down to four where much does
        const float frames = min(old_place.g + 1.0, 12.0 - 8.0 * clamp(length(held - old) * 8.0, 0.0, 1.0));
        colour = mix(held, colour, 1.0 / frames);
        place.r = place.r > 0.0 && old_place.r > 0.0 ? mix(old_place.r, place.r, 0.15) : max(place.r, old_place.r);
        place.g = frames;
    }
}
