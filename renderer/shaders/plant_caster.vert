#version 450
#extension GL_GOOGLE_include_directive : require
// ==== grown plants ==== shadow_caster_alpha.vert for the plants: the same vertex at the same place as map.vert puts it (host_plant.glsl). eye: the
// frame's camera, so that a plant casts the cards it shows.
#include "host_plant.glsl"
layout(location = 0) in vec3 in_position;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec2 in_lightmap_uv;
layout(location = 3) in uint in_material;
layout(location = 4) in vec2 in_decal_uv;
layout(location = 5) in uvec3 in_normal_bits;
layout(location = 6) in vec4 in_tangent;
layout(set = 1, binding = 0, std140) uniform ShadowFrame { layout(offset = 336) vec4 water_time; layout(offset = 7088) vec4 host_sun; layout(offset = 36592) vec4 plant_reach; } s3_frame;
layout(push_constant) uniform Push { mat4 cascade; vec4 eye; } pc;
layout(location = 0) out vec2 uv;
layout(location = 1) flat out uint material;
void main() {
    plant_share = abs(pc.eye.w); plant_casts = true; plant_own_leaves = pc.eye.w < 0.0; plant_reach = s3_frame.plant_reach;
    const HostPlantVertex v = host_plant_vertex(gl_InstanceIndex, in_position, in_normal_bits, in_uv, in_lightmap_uv, in_decal_uv, in_tangent, in_material, pc.eye.xyz, s3_frame.water_time.x, s3_frame.water_time.w, s3_frame.host_sun.xyz);
    gl_Position = pc.cascade * vec4(v.position, 1.0);
    gl_Position.z = clamp(gl_Position.z, 0.0, gl_Position.w); // (the cascades hold 6 m above and below the skater: a crown over that casts from the top of it)
    if (!plant_own_leaves) gl_Position.xy *= (1.0 + plant_reach.z) / (1.0 + plant_reach.z * abs(gl_Position.xy)); // (the wide map, finer in its middle: map.frag host_plant_shade_of)
    uv = v.uv;
    material = v.material;
}
