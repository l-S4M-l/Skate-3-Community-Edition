#version 450
// SPDX-License-Identifier: GPL-3.0-only
// ==== motion blur ==== (HOST, Community Edition; TU3 has one in parks alone, park_postfx.frag) Video Settings > Motion Blur (vk_renderer.cpp
// record_motion_blur): each pixel is the light met along its way across the screen since the previous camera. Only the camera's own motion is
// known, so what moves by itself is smeared as if it stood still; characters and boards near the camera (the marks) stay sharp, as in TU3's.
layout(binding = 0) uniform sampler2D scene;       // before the last colour step: a colour's square is its light; alpha: Skate 1's bloom weight
layout(binding = 1) uniform sampler2D scene_depth; // reverse-Z, 0 = the sky, one sample
layout(binding = 2) uniform sampler2D marks;       // characters and boards 1 (park_char_mark.frag)
layout(push_constant) uniform Push {
    mat4 reproject; // this frame's clip position over its depth -> the previous camera's
    vec4 a;         // the share of the way that is smeared, the near plane
} pc;
layout(location = 0) out vec4 result;

const int taps = 16;
const float longest = 0.06; // of the picture's height

// 1: a character or board within 5 m of the camera, none from 10 m on (Skate 1's and TU3's rule)
float kept(ivec2 px) {
    if (texelFetch(marks, px, 0).r < 0.75) return 0.0;
    return clamp(0.2 * (10.0 - pc.a.y / max(texelFetch(scene_depth, px, 0).r, 1e-6)), 0.0, 1.0);
}

void main() {
    const ivec2 px = ivec2(gl_FragCoord.xy), last = textureSize(scene, 0) - 1;
    const vec2 size = vec2(last + 1), uv = gl_FragCoord.xy / size, now = uv * 2.0 - 1.0;
    const vec4 own = texelFetch(scene, px, 0), before = pc.reproject * vec4(now, texelFetch(scene_depth, px, 0).r, 1.0);
    vec2 way = 0.5 * (now - before.xy / max(before.w, 0.5)) * pc.a.x * size; // pixels (w under half this depth: it was at or behind that camera)
    const float far_ = length(way), keep = kept(px);
    result = own;
    if (far_ < 0.5 || keep >= 1.0) return;
    way *= min(1.0, longest * size.y / far_);
    const float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))); // hides the steps between the taps
    vec4 sum = vec4(own.rgb * own.rgb, own.a) * 0.01;
    float weights = 0.01;
    for (int k = 0; k < taps; ++k) {
        const vec2 at = gl_FragCoord.xy + way * ((float(k) + grain) / float(taps) - 0.5);
        const float weight = 1.0 - kept(clamp(ivec2(at), ivec2(0), last)); // the sharp skater does not run into the world behind him
        const vec4 s = textureLod(scene, at / size, 0.0);
        sum += vec4(s.rgb * s.rgb, s.a) * weight;
        weights += weight;
    }
    sum /= weights;
    result = mix(vec4(sqrt(sum.rgb), sum.a), own, keep);
}
