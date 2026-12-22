#version 460
// HOST ==== squeeze ==== (research/PERFORMANCE.md section 24) how coarsely each tile of the next frame's world can be shaded without it
// showing, from the picture just drawn: a pair or a block of pixels shaded once is off by about half their difference, and a tile
// takes the coarsest rate whose error stays under a just noticeable part of its brightness (L. Yang et al., "Visually Lossless
// Content and Motion Adaptive Shading in Games", 2019).
layout(set = 0, binding = 0) uniform sampler2D picture;
layout(push_constant) uniform Push { uvec2 tile; uint frame; float tolerance; } pc;
layout(location = 0) out uint rate; // log2 width << 2 | log2 height
void main() {
    const uvec2 at = uvec2(gl_FragCoord.xy);
    rate = 0u;
    // each tile at full rate once in 16 frames: drawn coarsely it shows nothing finer than its own pixels
    if (((at.x + at.y * 5u + pc.frame) & 15u) == 0u) return;
    const vec2 texel = 1.0 / vec2(textureSize(picture, 0));
    // sums of squared errors, of pixels shaded 2 wide, 2 tall, 2 x 2 and 4 x 4
    float wide = 0.0, tall = 0.0, block = 0.0, four = 0.0, sum = 0.0, low = 1.0, high = 0.0, n = 0.0;
    for (uint y = 0u; y < pc.tile.y; y += 4u)
        for (uint x = 0u; x < pc.tile.x; x += 4u) { // 4 x 4 pixels as four 2 x 2 blocks
            vec4 means;
            float inside = 0.0;
            const vec2 middle = (vec2(at * pc.tile + uvec2(x, y)) + 2.0) * texel;
            const vec4 red = textureGather(picture, middle, 0) * 0.2126, blue = textureGather(picture, middle, 2) * 0.0722;
            const float rest = dot(red + blue, vec4(0.25)); // (green carries the detail: 1 fetch of it a block of 2 x 2, 1 of the others a 4 x 4)
            vec2 pairs = vec2(0.0);
            for (uint k = 0u; k < 4u; ++k) {
                const vec2 uv = (vec2(at * pc.tile + uvec2(x, y) + 2u * uvec2(k & 1u, k >> 1)) + 1.0) * texel; // the corner its four pixels share
                const vec4 l = textureGather(picture, uv, 1) * 0.7152 + rest;
                const vec2 across = vec2(l.w - l.z, l.x - l.y), down = vec2(l.w - l.x, l.z - l.y);
                pairs += vec2(dot(across, across), dot(down, down)) / 8.0;
                means[k] = dot(l, vec4(0.25));
                inside += dot(l - means[k], l - means[k]) / 4.0;
            }
            // between the blocks too: all that a tile drawn coarsely shows
            const vec2 across = vec2(means.x - means.y, means.z - means.w), down = vec2(means.x - means.z, means.y - means.w);
            const vec2 between = vec2(dot(across, across), dot(down, down)) / 8.0;
            wide += max(pairs.x, between.x);
            tall += max(pairs.y, between.y);
            block += max(inside, between.x + between.y);
            const float mean = dot(means, vec4(0.25));
            four += inside + dot(means - mean, means - mean);
            sum += mean, low = min(low, mean), high = max(high, mean), n += 4.0;
        }
    const float limit = pc.tolerance * (4.0 * sum / n + 0.1), square = limit * limit * n;
    if (block < square) rate = four < 0.25 * square && high - low < 5.0 * limit ? 10u : 5u; // 4 x 4, 2 x 2
    else if (min(wide, tall) < square) rate = wide < tall ? 4u : 1u; // 2 wide, 2 tall
}
