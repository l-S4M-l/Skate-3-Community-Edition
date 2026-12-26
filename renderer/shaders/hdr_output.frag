#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// ==== hdr ==== the finished window picture (encoded values, above 1 = highlights) -> HDR10: light, the screen's peak, BT.2020, PQ.
#include "hdr_math.glsl"
layout(set = 0, binding = 0) uniform sampler2D picture; // the window's size: read texel for texel
layout(push_constant) uniform HdrPush { vec4 levels; } pc; // x white, y peak (nits), z 1 = the peak test squares over the picture
layout(location = 0) out vec4 out_colour;
void main() {
    vec3 light = pow(max(texelFetch(picture, ivec2(gl_FragCoord.xy), 0).rgb, vec3(0.0)), vec3(hdr_gamma));
    const float brightest = max(light.r, max(light.g, light.b));
    if (brightest > 1.0) light *= hdr_to_screen(brightest, pc.levels.y / pc.levels.x) / brightest;
    vec3 nits = light * pc.levels.x;
    if (pc.levels.z > 0.5) { // the brightest the signal has, with a square at the chosen peak in it: it goes at the screen's own peak
        const vec2 size = vec2(textureSize(picture, 0));
        const vec2 at = abs(gl_FragCoord.xy / size.y - vec2(0.318, 0.66)); // (under the HDR page's rows, on its dark side: settings_tabs.hpp)
        const float square = max(at.x, at.y);
        if (square < 0.05) nits = vec3(pc.levels.y);
        else if (square < 0.1) nits = vec3(10000.0);
    }
    const mat3 to_2020 = mat3(0.627404, 0.069097, 0.016391, 0.329283, 0.919540, 0.088013, 0.043313, 0.011362, 0.895595); // ITU-R BT.2087
    nits = to_2020 * nits;
    out_colour = vec4(hdr_pq(nits.r), hdr_pq(nits.g), hdr_pq(nits.b), 1.0);
}
