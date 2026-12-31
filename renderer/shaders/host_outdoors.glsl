// SPDX-License-Identifier: GPL-3.0-only
// ==== weather ==== where water stands on wet ground, and the seasons' leaves (after frame_block.glsl): for the world pass (map.frag) and what the rays find there (ray_shade.glsl,
// ray_mirror.frag). HOST display choices, not retail data. Hashes without sine (D. Hoskins), value noise and a four-octave fbm, in world metres.
float wx_hash(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
vec2 wx_hash2(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.xx + p3.yz) * p3.zy);
}
float wx_noise(vec2 p) {
    const vec2 i = floor(p), f = fract(p);
    const vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(wx_hash(i), wx_hash(i + vec2(1.0, 0.0)), u.x), mix(wx_hash(i + vec2(0.0, 1.0)), wx_hash(i + vec2(1.0, 1.0)), u.x), u.y);
}
float wx_fbm(vec2 p) {
    float sum = 0.0, amplitude = 0.5;
    for (int i = 0; i < 4; ++i) {
        sum += amplitude * wx_noise(p);
        p = mat2(1.6, 1.2, -1.2, 1.6) * p + vec2(17.3, -9.1);
        amplitude *= 0.5;
    }
    return sum / 0.9375;
}
// the puddle field (render/weather.hpp WeatherSystem::puddle_field has the same numbers, for the spray: keep them in step)
float host_puddle_field(vec2 xz) { return wx_fbm(xz * 0.16) + 0.25 * wx_noise(xz * 1.3); }
// how much of the field's low places the rain has filled, 0 .. 1 at a place
float host_puddle(float field) { return smoothstep(0.64, 0.71, field + 0.22 * (s3_frame.host_weather_ground.y - 1.0) + 0.1 * s3_frame.host_weather_ground.w); }
// the field's level where water still stands after the rain (WeatherSystem::puddle_threshold)
float host_puddle_stands() { return 0.75 + 0.2 * pow(1.0 - clamp(s3_frame.host_weather_extra.w, 0.0, 1.0), 1.5); }
// Raindrops landing in standing water: rings spreading from random points in 0.5 m cells, each cell its own beat. Returns the slope (xz)
// the rings give the water's surface.
vec2 host_rain_ripples(vec2 xz, float t, float rate) {
    vec2 slope = vec2(0.0);
    const vec2 cell = floor(xz * 2.0);
    for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i) {
            const vec2 c = cell + vec2(float(i), float(j));
            const vec2 h = wx_hash2(c);
            const vec2 d = xz - (c + h) * 0.5;
            const float r = length(d);
            if (r > 0.5) continue; // (its rings never reach here: most of the nine cells, skipped before the sine and the exponential)
            const float phase = fract(t * (0.8 + 0.6 * h.y) * rate + h.x * 7.13);
            const float x = (r - phase * 0.42) * 38.0;
            const float fade = (1.0 - phase) * (1.0 - phase);
            slope += d / max(r, 1e-4) * (sin(x) * exp(-0.05 * x * x) * fade);
        }
    return slope * 0.12;
}
// ---- Foliage Season (host_glow_params.z; research/modding/FOLIAGE_SEASON.md)
// How far a plant's texel is a leaf, not the bark painted beside it: how far its green stands over the mean of its red and blue (measured on the
// three games' textures: bark at most 0.09, brown and grey alike; leaves 0.13 and up, olive and dark ones too)
float host_leaf(vec3 texel) { return smoothstep(0.05, 0.14, (texel.g - 0.5 * (texel.r + texel.b)) / max(texel.g, 0.03)); }
// Spring .. Winter's (1 .. 4) colour of a leaf at p, over its own brightness. leafy: not an evergreen
vec3 host_leaf_tint(int season, bool leafy, vec3 p) {
    // the shade of this tree against the next (by its place, so every level of detail of it agrees), and a little of each branch's
    const float grove = clamp(wx_noise(p.xz * 0.13) + 0.3 * (wx_noise(p.xz * 0.9 + p.y * 0.8) - 0.5), 0.0, 1.0);
    if (season == 1) return leafy ? mix(vec3(0.98, 1.22, 0.50), vec3(1.18, 1.29, 0.55), grove) : vec3(0.90, 1.12, 0.68);
    if (season == 2) return leafy ? mix(vec3(0.50, 0.79, 0.36), vec3(0.61, 0.86, 0.38), grove) : vec3(0.64, 0.92, 0.56);
    if (season == 3) return !leafy ? vec3(0.96, 1.02, 0.62)
                                   : mix(mix(vec3(1.62, 1.14, 0.34), vec3(1.66, 0.80, 0.28), smoothstep(0.22, 0.45, grove)), vec3(1.42, 0.50, 0.30), smoothstep(0.55, 0.75, grove));
    return leafy ? vec3(0.86, 0.76, 0.62) : vec3(0.66, 0.86, 0.76); // winter: withered, and the evergreens' cold green
}
// Cherry Blossom (5) on a tree's pixel: pale-to-mid pink, a smooth per-place shade so neighbouring trees differ, lifted so blossom reads lighter than leaves.
vec3 host_blossom(vec3 colour, vec3 p) {
    const float lum = dot(colour, vec3(0.2126, 0.7152, 0.0722));
    const float leaf = smoothstep(0.01, 0.21, (colour.g - colour.r) / max(colour.g, 0.035));
    const float green = clamp((colour.g - colour.b) / max(colour.g, 0.035), 0.0, 1.0);
    const float shade = 0.5 + 0.5 * sin(dot(p.xz, vec2(0.173, 0.119))) * sin(dot(p.xz, vec2(-0.091, 0.157)) + 1.3);
    const vec3 pink = mix(mix(vec3(1.78, 0.74, 1.04), vec3(1.56, 1.10, 1.22), shade), vec3(1.40, 1.16, 1.22), green * 0.3);
    return mix(colour, (lum * 2.0 + 0.07) * pink, leaf * 0.9); // (1.5 and 0.05 until 2026-12-29: from afar the trees read as maroon)
}
