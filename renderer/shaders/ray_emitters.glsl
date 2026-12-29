// SPDX-License-Identifier: GPL-3.0-only
// ==== ray tracing ==== (HOST; research/RAY_TRACING.md 3) the glowing things as lights (vk_renderer.cpp "emissive lights"), for ray_glow.frag and
// ray_bounce.frag. After ray_scene.glsl.
struct RayEmitter {
    vec4 at;     // xyz its middle, w its size (m2; a point's: 0)
    vec4 facing; // xyz the way it shines, 0 all round; w its light: what a surface square on to it, 1 m off, gets
    vec4 colour; // rgb (brightness 1), a its picture's texture (bits; 0 none: the colour alone)
    vec4 uv;     // xy where on that picture, z how much of it (0..1)
};
layout(set = 2, binding = 4, std430) readonly buffer RayEmitters { RayEmitter ray_emitters[]; };
const int GLOW_CELLS = 48, GLOW_KEPT = 24; // vk_renderer.cpp ray_glow_cells, ray_glow_kept
// xy the low corner (x, z), z 1 / a cell's size; then per cell its strongest emitters, their number + 1, two a word, 0 where they end
layout(set = 2, binding = 5, std430) readonly buffer RayGlowGrid { vec4 glow_grid; uint glow_cells[]; };
int glow_cell(vec3 p) { // the first word of the list at p, -1 outside the grid
    const ivec2 cell = ivec2(floor((p.xz - glow_grid.xy) * glow_grid.z));
    return all(greaterThanEqual(cell, ivec2(0))) && all(lessThan(cell, ivec2(GLOW_CELLS))) ? (cell.y * GLOW_CELLS + cell.x) * (GLOW_KEPT / 2) : -1;
}
uint glow_in_cell(int first, int k) { return (glow_cells[first + k / 2] >> (16 * (k & 1))) & 0xffffu; }
// What emitter i gives a surface at p that faces n, its colour aside
float glow_from(uint i, vec3 p, vec3 n) {
    const RayEmitter e = ray_emitters[i];
    const vec3 to = e.at.xyz - p;
    const float d2 = dot(to, to);
    const vec3 l = to * inversesqrt(max(d2, 1e-6));
    const float away = dot(e.facing.xyz, e.facing.xyz) > 0.0 ? max(0.05 + 0.95 * dot(-l, e.facing.xyz), 0.0) : 1.0;
    const float reach = 900.0 * e.facing.w; // (vk_renderer.cpp: as far as it gives 1 / 900)
    const float edge = clamp(1.0 - (d2 * d2) / (reach * reach), 0.0, 1.0);
    // (a point is fairy lights: by day they are next to nothing, as the location arrows are, map.frag host_neon_scale)
    const float day = e.at.w > 0.0 ? 1.0 : mix(0.12, 1.0, s3_frame.host_sky.x != 0.0 ? 1.0 - smoothstep(0.25, 0.5, host_sky_level()) : 0.0);
    return e.facing.w * day * away * edge * edge * max((dot(n, l) + 0.15) / 1.15, 0.0) / (d2 + 0.32 * e.at.w + 0.02);
}
vec3 glow_colour(uint i) { // what its part of its picture looks like from afar
    const RayEmitter e = ray_emitters[i];
    const uint picture = floatBitsToUint(e.colour.a);
    if (picture == 0u) return e.colour.rgb;
    const ivec2 size = textureSize(sampler2D(textures[nonuniformEXT(picture)], samplers[0]), 0);
    const vec3 texel = textureLod(sampler2D(textures[nonuniformEXT(picture)], samplers[0]), e.uv.xy, log2(max(float(max(size.x, size.y)) * e.uv.z, 1.0))).rgb;
    return e.colour.rgb * texel * texel;
}
vec3 glow_place(uint i, vec3 from, float r, float a) { // somewhere on it (r 0..1, a an angle): a big sign's shadow is soft
    const RayEmitter e = ray_emitters[i];
    const vec3 axis = dot(e.facing.xyz, e.facing.xyz) > 0.0 ? e.facing.xyz : normalize(e.at.xyz - from);
    const vec3 t = normalize(cross(abs(axis.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), axis)), b = cross(axis, t);
    const float far = sqrt(r) * sqrt(e.at.w / 3.14159265) * 0.8;
    return e.at.xyz + t * (far * cos(a)) + b * (far * sin(a));
}
