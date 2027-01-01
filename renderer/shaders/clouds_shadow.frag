#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3): the Clouds pack's shadow map. Each texel is one sun ray, named by where it meets height 0: how much of the sun
// comes through the clouds along it.
#include "clouds.glsl"
#include "clouds_density.glsl"
layout(location = 0) out vec4 result;
void main() {
    const vec2 foot = c.ground.xy + (gl_FragCoord.xy / vec2(256.0) * 2.0 - 1.0) * c.ground.z;
    const float part = (c.layer.y - c.layer.x) / 6.0;
    float cloud = 0.0;
    for (int i = 0; i < 6; ++i) {
        const float h = c.layer.x + (float(i) + 0.5) * part;
        const vec3 at = vec3(foot.x + sun_slope().x * h, h, foot.y + sun_slope().y * h);
        cloud += density(at, sky_at(at), true) * part;
    }
    result = vec4(exp(-cloud * 0.012));
}
