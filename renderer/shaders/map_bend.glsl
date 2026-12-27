// SPDX-License-Identifier: GPL-3.0-only
// ==== map bend ==== (HOST; research/MAP_BEND.md) render/map_bend.hpp bend_point, the same maths: where a world
// point is drawn while the map is bent. b0: xyz the centre, w 1 / the radius (signed, 0 = off); b1: xy the way across (x, z), z how far it
// stays flat, w the most it turns (radians); b2: x one side alone (the fold), y closed (nothing past the turn: the tube's seam).
// `turned`: the cosine and sine of the world's turn there (across -> cos across + sin up, up -> cos up - sin across).
vec3 s3_map_bend(vec3 p, vec4 b0, vec4 b1, vec4 b2, out vec2 turned) {
    turned = vec2(1.0, 0.0);
    const float u = dot(p.xz - b0.xz, b1.xy);
    if (b2.x != 0.0 && u <= 0.0) return p;
    const float side = u < 0.0 ? -1.0 : 1.0, over = side * u - b1.z;
    if (over <= 0.0) return p;
    float h = p.y - b0.y, a = over * b0.w, rest = 0.0;
    if (abs(a) > b1.w) {
        if (b2.y != 0.0) h = 0.0; // past the seam: all of it on the seam's ground line, no area left to draw
        else rest = over - b1.w / abs(b0.w);
        a = b0.w < 0.0 ? -b1.w : b1.w;
    }
    const float half_sine = sin(0.5 * a), s = 2.0 * half_sine * cos(0.5 * a), c = 1.0 - 2.0 * half_sine * half_sine;
    const float v = b1.z + s / b0.w - h * s + rest * c;
    const float y = 2.0 * half_sine * half_sine / b0.w + h * c + rest * s;
    turned = vec2(c, side * s);
    const float moved = side * v - u;
    return vec3(p.x + moved * b1.x, b0.y + y, p.z + moved * b1.y);
}
