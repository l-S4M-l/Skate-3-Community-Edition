#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3): the Clouds pack's clouds into the scene, at their own distance: the depth test puts whatever is
// nearer in front of them, sample by sample, and what is behind them under them.
#include "clouds.glsl"
layout(location = 0) out vec4 result;

void main() {
    const vec2 uv = gl_FragCoord.xy / c.size.zw;
    // a smooth (cubic B-spline) enlargement: four filtered taps
    const vec2 at = uv * c.size.xy - 0.5, f = fract(at), base = floor(at);
    const vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0, w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0, w3 = f * f * f / 6.0, w2 = 1.0 - w0 - w1 - w3;
    const vec2 g0 = w0 + w1, g1 = w2 + w3;
    const vec2 p0 = (base + 0.5 - 1.0 + w1 / g0) / c.size.xy, p1 = (base + 0.5 + 1.0 + w3 / g1) / c.size.xy;
    const vec4 smoothed = (textureLod(cloud_colour, p0, 0.0) * g0.x + textureLod(cloud_colour, vec2(p1.x, p0.y), 0.0) * g1.x) * g0.y +
                       (textureLod(cloud_colour, vec2(p0.x, p1.y), 0.0) * g0.x + textureLod(cloud_colour, p1, 0.0) * g1.x) * g1.y;
    // and what that smooths away, put back where it is an edge or a wisp, not where it is the march's own grain
    const vec4 filtered = textureLod(cloud_colour, uv, 0.0);
    const vec4 lost = filtered - smoothed;
    const float much = dot(abs(lost), vec4(0.25));
    vec4 cloud = max(smoothed + lost * (smoothstep(0.0, 0.03, much) * mix(1.6, 0.6, smoothstep(0.02, 0.06, much))), vec4(0.0)); // (a hard bright edge would show the small picture's steps)
    cloud.a = min(cloud.a, 1.0);
    if (cloud.a < 0.004) discard;
    // the nearest cloud of the four pixels round this one
    float t = reach;
    for (int i = 0; i < 4; ++i) {
        const float d = texelFetch(cloud_place, clamp(ivec2(base) + ivec2(i & 1, i >> 1), ivec2(0), ivec2(c.size.xy) - 1), 0).r;
        if (d > 0.0) t = min(t, d);
    }
    const vec4 far = c.to_world * vec4(uv * 2.0 - 1.0, 1e-4, 1.0);
    const vec4 clip = c.to_clip * vec4(normalize(far.xyz / far.w) * t, 1.0);
    gl_FragDepth = clamp(clip.z / clip.w, 2e-7, 1.0); // reverse-Z; the sky dome stands at 1e-7 (map.vert)
    const float grain = (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) / 255.0; // no bands in 8 bits
    // the lightning, here and not in the march: that one averages frames
    const float toward = max(dot(normalize(far.xyz / far.w), c.flash.xyz), 0.0);
    const vec3 lightning = vec3(0.78, 0.84, 1.0) * (c.flash.w * (0.2 + 0.8 * pow(toward, 5.0)) * (0.5 + 0.5 * cloud.a));
    result = vec4(cloud.rgb / cloud.a + lightning + grain, cloud.a);
}
