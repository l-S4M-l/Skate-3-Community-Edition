// SPDX-License-Identifier: GPL-3.0-only
// ==== ray tracing ==== (HOST; research/RAY_TRACING.md) what a ray finds, and the light on it, in map.frag host_dynamic_light's units (a sunlit floor
// 0.45): the surface's own picture under the sun (by a shadow ray), the sky and the street lamps. After frame_block.glsl,
// host_lamp_reach.glsl, host_outdoors.glsl and ray_scene.glsl.
layout(set = 0, binding = 14) uniform texture2D host_sky_map; // map.frag's

// map.frag's of the same names (host_sky_radiance, host_sky_diffuse), for the light a direction or a surface gets from the sky
vec3 ray_sky_turn(vec3 d) {
    const float c = cos(s3_frame.host_sky.y), s = sin(s3_frame.host_sky.y);
    return vec3(c * d.x + s * d.z, d.y, -s * d.x + c * d.z);
}
vec3 ray_sky_diffuse(vec3 n) {
    n = ray_sky_turn(n);
    const vec3 e = s3_frame.host_sky_sh[0].rgb * 0.282095
                 + s3_frame.host_sky_sh[1].rgb * (0.488603 * n.y) + s3_frame.host_sky_sh[2].rgb * (0.488603 * n.z) + s3_frame.host_sky_sh[3].rgb * (0.488603 * n.x)
                 + s3_frame.host_sky_sh[4].rgb * (1.092548 * n.x * n.y) + s3_frame.host_sky_sh[5].rgb * (1.092548 * n.y * n.z)
                 + s3_frame.host_sky_sh[6].rgb * (0.315392 * (3.0 * n.z * n.z - 1.0)) + s3_frame.host_sky_sh[7].rgb * (1.092548 * n.x * n.z)
                 + s3_frame.host_sky_sh[8].rgb * (0.546274 * (n.x * n.x - n.y * n.y));
    return max(e, vec3(0.0));
}
bool ray_own_sky() { return s3_frame.host_sky.x != 0.0 && s3_frame.host_sky.w > 0.0; }
// host_dynamic_light's sky light on a surface that faces n, all of it open
vec3 ray_sky_light(vec3 n) {
    vec3 light = ray_own_sky() ? ray_sky_diffuse(n) * s3_frame.host_sky_sun.w * (0.16 / (3.14159265 * 0.35)) : 0.16 * mix(vec3(0.62, 0.56, 0.48), vec3(0.95, 1.0, 1.1), n.y * 0.5 + 0.5);
    if (s3_frame.host_weather.y > 0.0) light = mix(light, vec3(dot(light, vec3(0.2126, 0.7152, 0.0722))), s3_frame.host_weather_light.w) * s3_frame.host_weather_light.y;
    return light;
}
vec3 ray_sun_direction() {
    const vec3 sun = normalize(s3_frame.host_sun.xyz);
    return sun.y < 0.0 ? -sun : sun;
}
vec3 ray_sun_light() { // host_dynamic_light's sun, square on
    vec3 sun = vec3(1.0, 0.95, 0.86) * 0.45;
    if (ray_own_sky())
        sun = dot(s3_frame.host_sky_sun.rgb, vec3(1.0)) > 0.0 ? min(s3_frame.host_sky_sun.rgb * s3_frame.host_sky_sun.w * (0.45 / (4.0 * 3.14159265 * 0.35)), vec3(0.9)) : sun * host_sky_level();
    if (s3_frame.host_weather.y > 0.0) sun *= s3_frame.host_weather_light.x;
    return host_source_colour(sun, s3_frame.host_sun_temperature);
}

// ==== weather ==== what a ray finds under the open sky is as wet or as snowed over as the world pass draws it (map.frag host_snow_cover and the wet
// ground, without their fine noise), by the same map of what stands over it (host_weather_open, one cell of it).
layout(set = 0, binding = 20) uniform texture2D host_weather_occlusion;
float ray_rained_on(vec3 p) {
    const vec4 o = s3_frame.host_weather_occl;
    const vec2 uv = (p.xz - o.xy) * o.z;
    if (o.w == 0.0 || any(lessThanEqual(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) return 1.0;
    const ivec2 size = textureSize(sampler2D(host_weather_occlusion, samplers[0]), 0);
    const float depth = texelFetch(sampler2D(host_weather_occlusion, samplers[0]), ivec2(uv * vec2(size)), 0).r;
    return p.y + 0.3 > s3_frame.host_weather_occl_depth.x - depth * s3_frame.host_weather_occl_depth.y ? 1.0 : 0.0;
}
vec3 ray_weathered(vec3 colour, vec3 p, vec3 n) {
    const float up = smoothstep(0.35, 0.8, n.y), snow = s3_frame.host_weather_ground.x, wet = s3_frame.host_weather_ground.y;
    if (up <= 0.0 || (snow <= 0.0 && wet <= 0.0)) return colour;
    const float open = up * ray_rained_on(p);
    return mix(colour * (1.0 - 0.45 * wet * open), vec3(0.72, 0.75, 0.80), smoothstep(0.98 - snow, 1.18 - snow, 0.85 * open));
}

struct RayHit { bool found, shiny; float distance; vec3 place, normal, colour; vec2 lightmap_uv; uint lightmap, flags, ramp; float glow, piece; vec3 smooth_normal; vec4 binormal; vec2 uv; float uv_metre; uint bank; }; // shiny: it has a reflection in the game; colour: linear;
// glow: how bright what is made to glow is, 0 what is not: the lit signs' programs show their picture (linear) x m_params.y (Skate 3 0.25 .. 1, Skate 2 to 10) x the exposure, whatever
// the light (map.frag s3_world_baseincandescent_defaultPS and its kin: bank words 1 and 32).
// piece: ==== city layer ==== a built skate.Park piece's light scale in this world (map.frag city_piece), 1 for everything else.
// smooth_normal .. uv_metre: the corners' own (map.vert native_n, native_b, its handedness in w) and how much of its picture a metre holds; bank: 1 + its program's first word, 0 none.
layout(set = 0, binding = 25, std430) readonly buffer RayWorldBank { uint ray_bank[]; }; // map.frag world_bank
// The nearest surface along a ray. `spread`: how wide the ray grows a metre (which of the picture's mips it sees).
RayHit ray_find(vec3 from, vec3 direction, float farthest, uint mask, float spread) {
    RayHit hit;
    hit.found = false;
    rayQueryEXT q;
    rayQueryInitializeEXT(q, ray_world, gl_RayFlagsNoneEXT, mask, from, 0.0, direction, farthest);
    while (rayQueryProceedEXT(q))
        if (ray_solid(rayQueryGetIntersectionInstanceCustomIndexEXT(q, false) + rayQueryGetIntersectionGeometryIndexEXT(q, false),
                      rayQueryGetIntersectionPrimitiveIndexEXT(q, false), rayQueryGetIntersectionBarycentricsEXT(q, false), 2.0))
            rayQueryConfirmIntersectionEXT(q);
    if (rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT) return hit;
    hit.found = true;
    hit.distance = rayQueryGetIntersectionTEXT(q, true);
    const RayGeometry g = ray_geometry[rayQueryGetIntersectionInstanceCustomIndexEXT(q, true) + rayQueryGetIntersectionGeometryIndexEXT(q, true)];
    const uint primitive = rayQueryGetIntersectionPrimitiveIndexEXT(q, true);
    const vec2 at = rayQueryGetIntersectionBarycentricsEXT(q, true);
    RayWords indices = RayWords(g.indices), vertices = RayWords(g.vertices);
    vec3 p[3];
    vec2 uv[3], lm[3];
    uint material = 0u;
    const vec3 weight = vec3(1.0 - at.x - at.y, at);
    hit.smooth_normal = vec3(0.0), hit.binormal = vec4(0.0);
    for (uint k = 0u; k < 3u; ++k) {
        const uint v = indices.w[g.first_index + 3u * primitive + k] * 14u;
        p[k] = uintBitsToFloat(uvec3(vertices.w[v], vertices.w[v + 1u], vertices.w[v + 2u]));
        uv[k] = uintBitsToFloat(uvec2(vertices.w[v + 6u], vertices.w[v + 7u]));
        lm[k] = abs(uintBitsToFloat(uvec2(vertices.w[v + 8u], vertices.w[v + 9u])));
        material = vertices.w[v + 10u];
        hit.smooth_normal += weight[k] * uintBitsToFloat(uvec3(vertices.w[v + 3u], vertices.w[v + 4u], vertices.w[v + 5u]));
        hit.binormal += weight[k] * unpackSnorm4x8(vertices.w[v + 13u]);
    }
    const vec3 across = cross(p[1] - p[0], p[2] - p[0]);
    const float area = max(length(across), 1e-9);
    hit.normal = across / area;
    if (dot(hit.normal, direction) > 0.0) hit.normal = -hit.normal;
    hit.place = from + direction * hit.distance + hit.normal * (0.004 + 0.001 * hit.distance);
    hit.lightmap_uv = weight.x * lm[0] + weight.y * lm[1] + weight.z * lm[2];
    const uvec4 m = materials[3u * material];
    hit.lightmap = m.y;
    hit.flags = materials[3u * material + 1u].w;
    hit.shiny = materials[3u * material + 2u].y != 0u;
    hit.ramp = materials[3u * material + 2u].z;
    uint picture = m.x;
    // (a sign without its own program, a Skate 1 / 2 one in a build that lacks theirs, is drawn by its lightmap: no light of its own)
    hit.glow = (hit.flags & (1u << 26)) != 0u && ((hit.flags & 64u) != 0u || m.y == 0u) ? 1.0 : 0.0;
    if (hit.glow > 0.0 && (hit.flags & 64u) != 0u && materials[3u * material + 2u].w != 0u) {
        const uint row = (material - 1u) * 96u;
        const float bright = uintBitsToFloat(ray_bank[row + 1u]);
        if (bright > 0.0 && bright < 64.0 && ray_bank[row + 32u] != 0u) hit.glow = bright, picture = ray_bank[row + 32u];
    }
    hit.piece = (hit.flags & 64u) != 0u && materials[3u * material + 2u].w != 0u && ray_bank[(material - 1u) * 96u + 26u] == 3u ? uintBitsToFloat(ray_bank[(material - 1u) * 96u + 20u]) : 1.0;
    const vec2 a = uv[1] - uv[0], b = uv[2] - uv[0], texels = vec2(textureSize(sampler2D(textures[nonuniformEXT(picture)], samplers[0]), 0));
    hit.uv = weight.x * uv[0] + weight.y * uv[1] + weight.z * uv[2];
    hit.uv_metre = sqrt(abs(a.x * b.y - a.y * b.x) / area);
    hit.bank = (hit.flags & 64u) != 0u && materials[3u * material + 2u].w != 0u ? (material - 1u) * 96u + 1u : 0u;
    const float a_metre = hit.uv_metre * sqrt(texels.x * texels.y); // texels
    const float lod = max(log2(max(a_metre * hit.distance * spread, 1.0)), 0.0);
    vec3 texel = textureLod(sampler2D(textures[nonuniformEXT(picture)], samplers[0]), hit.uv, lod).rgb;
    // the season's leaves, as map.frag has them (without the snow on them)
    const int season = int(s3_frame.host_glow_params.z);
    if (season > 0 && (hit.flags & 520u) == 0u) { // (8, 512: what moves, its look in the plant's bits)
        const uint plant = (hit.flags >> 16) & 3u, family = materials[3u * material + 2u].x;
        if (season < 5 && (plant == 1u || plant == 2u)) texel = mix(texel, dot(texel, vec3(0.2126, 0.7152, 0.0722)) * host_leaf_tint(season, plant == 1u, hit.place), host_leaf(texel) * 0.92);
        else if (season == 5 && (family == 9u || family == 10u)) texel = host_blossom(texel, hit.place);
    }
    hit.colour = ray_weathered(texel * texel, hit.place, hit.normal); // (the game's pictures are square roots of light)
    return hit;
}
// map.frag host_foreign_baked_scale (a Skate 1 / Skate 2 material's)
float ray_foreign_scale(RayHit hit) { return (hit.ramp & 536870912u) != 0u ? 0.7 : 0.33; }
// The baked lightmap there, as light; below 0: it has none, or another game's (which this does not decode).
vec3 ray_baked(RayHit hit) {
    if (hit.lightmap == 0u || (hit.flags & (8192u | 33554432u)) != 0u) return vec3(-1.0);
    const vec3 lit = textureLod(sampler2D(textures[nonuniformEXT(hit.lightmap)], samplers[1]), hit.lightmap_uv, 0.0).rgb;
    return lit * lit;
}
// How open to the sky the lightmap has it (map.frag host_dynamic_light's occlusion); without one: a bit over half.
float ray_baked_open(RayHit hit) {
    const vec3 lit = ray_baked(hit);
    return lit.x < 0.0 ? 0.6 : clamp(dot(lit, vec3(0.2126, 0.7152, 0.0722)) / 0.12, 0.15, 1.0);
}
// The street lamps' light at p, unshadowed (map.frag host_lamp_light)
vec3 ray_lamp_light(vec3 p, vec3 n) {
    if (s3_frame.host_lamp_params.x <= 0.0) return vec3(0.0);
    const vec3 lamp_base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature);
    vec3 sum = vec3(0.0);
    uvec2 lamps = host_lamp_cell(p);
    while ((lamps.x | lamps.y) != 0u) {
        const int i = host_next_light(lamps);
        vec3 l;
        const float reach = host_lamp_reach(i, p, l);
        if (reach > 0.0) sum += host_lamp_colour(i, lamp_base) * (reach * max((dot(n, l) + 0.4) / 1.4, 0.0));
    }
    return sum * 15.0 * s3_frame.host_lamp_params.z;
}
