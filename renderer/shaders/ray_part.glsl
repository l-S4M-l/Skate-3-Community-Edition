// SPDX-License-Identifier: GPL-3.0-only
// HOST ==== ray quality ==== (research/RAY_TRACING.md 6) which pixel of the picture one of a smaller picture stands for: ray_bounce, ray_glow, ray_history and ray_smooth .frag,
// after their scene_depth and pc (size.xy the picture in pixels, size.z how many of them, across and down, each of these stands for).
int each() { return int(pc.size.z); }
// where in a block of 4 x 4, as bits row by row, one of four depths side by side (textureGather's order) is `wanted`; `at`: the first one's place
uint who_has(vec4 depths, float wanted, int at) {
    const uvec4 m = mix(uvec4(0u), uvec4(16u, 32u, 2u, 1u), equal(depths, vec4(wanted)));
    return (m.x | m.y | m.z | m.w) << at;
}
vec4 no_sky(vec4 depths) { return mix(depths, vec4(2.0), lessThanEqual(depths, vec4(1e-6))); }
ivec2 whole_of(ivec2 px) {
    const ivec2 last = ivec2(pc.size.xy) - 1;
    if (each() == 2) return min(px * 2, last);
    // The middle pixel of the 3 x 3 or 4 x 4 where they are one plane (the depth is straight across the picture there: the middle one's lies half way between the nearest and the farthest). Else, beside a rail
    // or a post, by turns as on a chessboard the nearest to the camera and the farthest; the middle one if it is already on the side whose turn it is.
    // (read four at a time: beside the last row and column the sampler gives those again, as min(.., last) does)
    const ivec2 start = px * each(), middle = min(start + 1, last);
    const int on = each() - 2;
    const vec2 full = 1.0 / vec2(textureSize(scene_depth, 0));
    const vec4 a = textureGather(scene_depth, vec2(start + 1) * full), b = textureGather(scene_depth, vec2(start + ivec2(on + 1, 1)) * full),
               c = textureGather(scene_depth, vec2(start + ivec2(1, on + 1)) * full), d = textureGather(scene_depth, vec2(start + on + 1) * full);
    const vec4 high = max(max(a, b), max(c, d)), low = min(min(no_sky(a), no_sky(b)), min(no_sky(c), no_sky(d)));
    const float nearest = max(max(high.x, high.y), max(high.z, high.w)), farthest = min(min(low.x, low.y), min(low.z, low.w)); // (reverse-Z)
    if (nearest <= 1e-6) return middle;
    const float own = a.y, off = 2.0 * own - nearest - farthest; // off under 0: the middle one stands with the farthest
    const bool far = ((px.x ^ px.y) & 1) != 0;
    if (own > 1e-6 && (abs(off) <= 0.5 * (nearest - farthest) + 0.001 * nearest || far == (off < 0.0))) return middle;
    const float wanted = far ? farthest : nearest;
    const int k = findLSB(who_has(a, wanted, 0) | who_has(b, wanted, on) | who_has(c, wanted, 4 * on) | who_has(d, wanted, 5 * on));
    return min(start + ivec2(k & 3, k >> 2), last);
}
