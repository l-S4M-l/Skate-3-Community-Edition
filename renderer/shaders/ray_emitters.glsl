// SPDX-License-Identifier: GPL-3.0-only
// ==== ray tracing ==== (HOST; research/RAY_TRACING.md 3) the glowing things as lights (vk_renderer.cpp "emissive lights"), for ray_glow.frag and
// ray_bounce.frag. After ray_scene.glsl.
struct RayEmitter {
    vec4 at;     // xyz its middle, w its size (m2; a point's: 0)
    vec4 facing; // xyz the way it shines, 0 all round; w its light: what a surface square on to it, 1 m off, gets
    vec4 colour; // rgb (brightness 1), a its picture's texture (bits; 0 none: the colour alone)
    vec4 uv;     // xy where on that picture, zw how much of it, across and down (0..1)
};
layout(set = 2, binding = 4, std430) readonly buffer RayEmitters { RayEmitter ray_emitters[]; };
const int GLOW_CELLS = 48, GLOW_KEPT = 24; // vk_renderer.cpp ray_glow_cells, ray_glow_kept
// xy the low corner (x, z), z 1 / a cell's size; then per cell its strongest emitters, their number + 1, two a word, 0 where they end
// before them, for ray_seen: this frame's clip -> the last one's, x (1 / this frame's distance), and whether the last frame left the paths' (x) and the glow's (y) light
layout(set = 2, binding = 5, std430) readonly buffer RayGlowGrid { vec4 glow_grid; mat4 ray_to_last; vec4 ray_known; uint glow_cells[]; };
layout(set = 2, binding = 6) uniform sampler2D history; // ray_history.frag's last results
layout(set = 2, binding = 8) uniform sampler2D history_glow;
// How many frames' light the pixel at `clip` (its place in the picture, its depth) already has: where it has plenty, fewer new rays do. `whole`: the picture's
// size, of which those pictures have one pixel for each x each
uint ray_seen(vec3 clip, float distance, bool glow, vec2 whole, int each) {
    if ((glow ? ray_known.y : ray_known.x) == 0.0) return 0u;
    const vec4 h = ray_to_last * vec4(clip, 1.0);
    if (h.w <= 0.0) return 0u;
    const vec2 at = h.xy / h.w * 0.5 + 0.5;
    if (any(lessThan(at, vec2(0.0))) || any(greaterThanEqual(at, vec2(1.0)))) return 0u;
    const ivec2 own = ivec2(at * whole) / each;
    const float then = h.w * distance, kept = glow ? texelFetch(history_glow, own, 0).a : texelFetch(history, own, 0).a;
    return abs(kept - then) > 0.03 * then + 0.05 ? 0u : floatBitsToUint(kept) & 63u;
}
const uint RAY_PLENTY = 12u; // frames
int glow_cell(vec3 p) { // the first word of the list at p, -1 outside the grid
    const ivec2 cell = ivec2(floor((p.xz - glow_grid.xy) * glow_grid.z));
    return all(greaterThanEqual(cell, ivec2(0))) && all(lessThan(cell, ivec2(GLOW_CELLS))) ? (cell.y * GLOW_CELLS + cell.x) * (GLOW_KEPT / 2) : -1;
}
uint glow_two(int first, int k) { // the k-th word of the list: two of them, 0 where it has ended
    const uint two = glow_cells[first + min(k, GLOW_KEPT / 2 - 1)];
    return k < GLOW_KEPT / 2 ? two : 0u;
}
// Light so far under the open sky's own that it cannot be seen beside it: no ray is spent on it (by day most of what the signs give; on a clear night next to nothing)
float glow_unseen() { return 0.003 * 0.16 * (s3_frame.host_sky.x != 0.0 ? host_sky_level() : 1.0); }
// What emitter i gives a surface at p that faces n, its colour aside
// (`points`: glow_points(), once for a whole list)
float glow_from(vec4 at, vec4 facing, vec3 p, vec3 n, float points) {
    const vec3 to = at.xyz - p;
    const float d2 = dot(to, to);
    const float reach = 900.0 * facing.w; // (vk_renderer.cpp: as far as it gives 1 / 900)
    const vec3 l = to * inversesqrt(max(d2, 1e-6));
    const float faces = (dot(n, l) + 0.15) / 1.15;
    if (d2 >= reach || !(faces > 0.0)) return 0.0; // (neighbours agree on this: a whole group of pixels is done here)
    const float away = max(1.0 - length(facing.xyz) + dot(-l, facing.xyz), 0.0); // (its facing is as long as its light goes to the front: 0.95 a lit board's, 0.5 a neon's, 0 a point's)
    const float edge = clamp(1.0 - (d2 * d2) / (reach * reach), 0.0, 1.0);
    return facing.w * (at.w > 0.0 ? 1.0 : points) * away * edge * edge * faces / (d2 + 0.32 * at.w + 0.02);
}
// Both of a word (`two`, not 0; the second may be none). Read together, as the next word is before them (the walks): a read that waits for another is most of what a walk takes
vec2 glow_from_two(uint two, vec3 p, vec3 n, float points) {
    const uint i = (two & 0xffffu) - 1u, j = max(two >> 16, 1u) - 1u;
    const vec4 at = ray_emitters[i].at, facing = ray_emitters[i].facing, at_j = ray_emitters[j].at, facing_j = ray_emitters[j].facing;
    return vec2(glow_from(at, facing, p, n, points), two > 0xffffu ? glow_from(at_j, facing_j, p, n, points) : 0.0);
}
float glow_points() { // how much of its light a point gives now (they are fairy lights: by day next to nothing, as the location arrows, map.frag host_neon_scale)
    return mix(0.04, 1.0, s3_frame.host_sky.x != 0.0 ? 1.0 - smoothstep(0.25, 0.5, host_sky_level()) : 0.0);
}
vec3 glow_colour(uint i) { // what its part of its picture looks like from afar
    const RayEmitter e = ray_emitters[i];
    const uint picture = floatBitsToUint(e.colour.a);
    if (picture == 0u) return e.colour.rgb;
    // (in 4 x 4 pieces, each squared by itself: thin letters on black, squared as one, gave a fifth of their light)
    const vec2 size = vec2(textureSize(sampler2D(textures[nonuniformEXT(picture)], samplers[0]), 0)) * e.uv.zw;
    const float lod = log2(max(max(size.x, size.y) * 0.25, 1.0));
    vec3 sum = vec3(0.0);
    for (int k = 0; k < 4; ++k) {
        const vec3 texel = textureLod(sampler2D(textures[nonuniformEXT(picture)], samplers[0]), e.uv.xy + (vec2(k & 1, k >> 1) - 0.5) * 0.5 * e.uv.zw, lod).rgb;
        sum += texel * texel;
    }
    return e.colour.rgb * sum * 0.25;
}
vec3 glow_place(uint i, vec3 from, float r, float a) { // somewhere on it (r 0..1, a an angle): a big sign's shadow is soft
    const RayEmitter e = ray_emitters[i];
    const vec3 axis = normalize(dot(e.facing.xyz, e.facing.xyz) > 0.0 ? e.facing.xyz : e.at.xyz - from);
    const vec3 t = normalize(cross(abs(axis.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), axis)), b = cross(axis, t);
    const float far = sqrt(r) * sqrt(e.at.w / 3.14159265) * 0.8;
    return e.at.xyz + t * (far * cos(a)) + b * (far * sin(a));
}
