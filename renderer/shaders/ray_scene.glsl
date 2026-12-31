// SPDX-License-Identifier: GPL-3.0-only
// ==== ray tracing ==== (HOST; research/RAY_TRACING.md) the world as rays see it (vk_renderer.cpp "ray tracing"): the acceleration structure
// and, for cut-out triangles (leaves, wire), their vertices. Included by the ray passes alone, never by map.frag.
layout(set = 0, binding = 0) uniform texture2D textures[];
layout(set = 0, binding = 1, std430) readonly buffer Materials { uvec4 materials[]; }; // map.frag's, three words of four a material
layout(set = 0, binding = 2) uniform sampler samplers[4];
layout(set = 2, binding = 0) uniform accelerationStructureEXT ray_world;
layout(buffer_reference, std430, buffer_reference_align = 4) readonly buffer RayWords { uint w[]; };
// a cut-out triangle of the map, its three texture coordinates, its picture and that one's least alpha side by side (vk_renderer.cpp RayCut): one read where the
// indices and vertices take ten. `least` below 0: `what` is its material, which says both
struct RayCut { vec4 uv01; vec2 uv2; uint what; float least; };
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer RayCuts { RayCut c[]; };
// all that ray_find (ray_shade.glsl) wants of a triangle of the map (vk_renderer.cpp pack_ray_triangle): the first corner's texture coordinate without its whole tiles
// (unorm 16) and the way to the other two (halves), the three of the lightmap (unorm 16), the normal (octahedron, snorm 16), its material (20 bits) and how many
// times its picture lies on a square metre (log2, 1 / 64 steps from -40)
struct RayTri { uint uv, edge1, edge2, light0, light1, light2, normal, material; };
layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer RayTris { RayTri t[]; };
// one an instance's geometry (instanceCustomIndex + the geometry's index): where its own first index and its vertices are (SkateVertex, 14 words), its RayCuts and its RayTris (0: none)
struct RayGeometry { uvec2 indices; uvec2 vertices; uvec2 cuts; uvec2 tris; };
layout(set = 2, binding = 2, std430) readonly buffer RayGeometries { RayGeometry ray_geometry[]; };
const uint RAY_STILL = 1u, RAY_MOVING = 2u, RAY_GLASS = 4u, RAY_ALL = 3u; // instance masks (glass stops no light: only the reflections look for it)

// Whether a cut-out triangle is there where the ray meets it: its picture's alpha against the material's own cutoff.
bool ray_solid(uint geometry, uint primitive, vec2 at, float lod) {
    const vec3 weight = vec3(1.0 - at.x - at.y, at);
    vec2 uv = vec2(0.0);
    uint material = 0u, picture = 0u;
    float least = -1.0;
    const uvec2 cuts = ray_geometry[geometry].cuts;
    if ((cuts.x | cuts.y) != 0u) {
        const RayCut c = RayCuts(cuts).c[primitive];
        uv = weight.x * c.uv01.xy + weight.y * c.uv01.zw + weight.z * c.uv2;
        material = picture = c.what;
        least = c.least;
    } else {
        const RayGeometry g = ray_geometry[geometry];
        RayWords indices = RayWords(g.indices), vertices = RayWords(g.vertices);
        for (uint k = 0u; k < 3u; ++k) {
            const uint v = indices.w[3u * primitive + k] * 14u;
            uv += weight[k] * vec2(uintBitsToFloat(vertices.w[v + 6u]), uintBitsToFloat(vertices.w[v + 7u]));
            material = vertices.w[v + 10u];
        }
    }
    if (least < 0.0) {
        const uvec4 m = materials[3u * material];
        picture = m.x;
        least = m.z == 1u ? uintBitsToFloat(m.w) : 0.25;
    }
    return textureLod(sampler2D(textures[nonuniformEXT(picture)], samplers[0]), uv, lod).a >= least;
}
bool ray_blocked(vec3 from, vec3 direction, float nearest, float farthest, uint mask, float lod) {
    rayQueryEXT q;
    rayQueryInitializeEXT(q, ray_world, gl_RayFlagsTerminateOnFirstHitEXT, mask, from, nearest, direction, farthest);
    while (rayQueryProceedEXT(q))
        if (ray_solid(rayQueryGetIntersectionInstanceCustomIndexEXT(q, false) + rayQueryGetIntersectionGeometryIndexEXT(q, false),
                      rayQueryGetIntersectionPrimitiveIndexEXT(q, false), rayQueryGetIntersectionBarycentricsEXT(q, false), lod)) return true;
    return rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT;
}
float ray_turn(ivec2 px) { // 0 .. 15, each once in a block of 4 x 4 pixels: 0 8 2 10, 12 4 14 6, 3 11 1 9, 15 7 13 5
    return float(((px.x ^ px.y) & 1) << 3 | (px.y & 1) << 2 | ((px.x ^ px.y) & 2) | (px.y & 2) >> 1);
}
void frame_of(vec3 n, out vec3 t, out vec3 b) {
    t = normalize(cross(abs(n.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), n));
    b = cross(n, t);
}
