// SPDX-License-Identifier: GPL-3.0-only
// ==== ray tracing ==== (HOST; research/RAY_TRACING.md) the world as rays see it (vk_renderer.cpp "ray tracing"): the acceleration structure
// and, for cut-out triangles (leaves, wire), their vertices. Included by the ray passes alone, never by map.frag.
layout(set = 0, binding = 0) uniform texture2D textures[];
layout(set = 0, binding = 1, std430) readonly buffer Materials { uvec4 materials[]; }; // map.frag's, three words of four a material
layout(set = 0, binding = 2) uniform sampler samplers[4];
layout(set = 2, binding = 0) uniform accelerationStructureEXT ray_world;
layout(buffer_reference, std430, buffer_reference_align = 4) readonly buffer RayWords { uint w[]; };
// one an instance's geometry (instanceCustomIndex + the geometry's index): where its indices and its vertices are (SkateVertex, 14 words)
struct RayGeometry { uvec2 indices; uvec2 vertices; uint first_index; uint pad; };
layout(set = 2, binding = 2, std430) readonly buffer RayGeometries { RayGeometry ray_geometry[]; };
const uint RAY_STILL = 1u, RAY_MOVING = 2u, RAY_GLASS = 4u, RAY_ALL = 3u; // instance masks (glass stops no light: only the reflections look for it)

// Whether a cut-out triangle is there where the ray meets it: its picture's alpha against the material's own cutoff.
bool ray_solid(uint geometry, uint primitive, vec2 at, float lod) {
    const RayGeometry g = ray_geometry[geometry];
    RayWords indices = RayWords(g.indices), vertices = RayWords(g.vertices);
    vec2 uv = vec2(0.0);
    uint material = 0u;
    const vec3 weight = vec3(1.0 - at.x - at.y, at);
    for (uint k = 0u; k < 3u; ++k) {
        const uint v = indices.w[g.first_index + 3u * primitive + k] * 14u;
        uv += weight[k] * vec2(uintBitsToFloat(vertices.w[v + 6u]), uintBitsToFloat(vertices.w[v + 7u]));
        material = vertices.w[v + 10u];
    }
    const uvec4 m = materials[3u * material];
    return textureLod(sampler2D(textures[nonuniformEXT(m.x)], samplers[0]), uv, lod).a >= (m.z == 1u ? uintBitsToFloat(m.w) : 0.25);
}
bool ray_blocked(vec3 from, vec3 direction, float nearest, float farthest, uint mask, float lod) {
    rayQueryEXT q;
    rayQueryInitializeEXT(q, ray_world, gl_RayFlagsTerminateOnFirstHitEXT, mask, from, nearest, direction, farthest);
    while (rayQueryProceedEXT(q))
        if (ray_solid(rayQueryGetIntersectionInstanceCustomIndexEXT(q, false) + rayQueryGetIntersectionGeometryIndexEXT(q, false),
                      rayQueryGetIntersectionPrimitiveIndexEXT(q, false), rayQueryGetIntersectionBarycentricsEXT(q, false), lod))
            rayQueryConfirmIntersectionEXT(q);
    return rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT;
}
float ray_turn(ivec2 px) { // 0 .. 15, each once in a block of 4 x 4 pixels
    const int order[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    return float(order[(px.y & 3) * 4 + (px.x & 3)]);
}
void frame_of(vec3 n, out vec3 t, out vec3 b) {
    t = normalize(cross(abs(n.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), n));
    b = cross(n, t);
}
