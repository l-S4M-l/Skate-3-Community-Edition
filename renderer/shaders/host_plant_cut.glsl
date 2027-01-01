// ==== grown plants ==== HOST: a leaf card's cut-out, the same for the depth pre-pass (map_depth.frag) and the world pass (map.frag). Returns an alpha
// to hold against the material's cutoff.
//  - far away the picture's small mips are an even grey: one limit would make a twig a solid sheet or nothing. There each texel of the mip in
//    use gets its own limit, so a twig keeps as many holes as it has; the limits hang on the leaf, not on the screen, so they stay on it as it moves.
//  - a card seen edge-on wears away (a sheet's thin side is a spike no twig has).
// size: the picture's (texels); dx, dy: the screen derivatives of the world position.
float host_leaf_alpha(float alpha, float cutoff, float lod, vec2 uv, vec2 size, vec3 dx, vec3 dy, vec3 to_eye) {
    const vec3 face = cross(dx, dy);
    const float area = dot(face, face), facing = area > 1e-20 ? abs(dot(face, to_eye)) * inversesqrt(area) : 1.0;
    const vec2 cell = floor(uv * size * exp2(-max(floor(lod + 0.5), 0.0)));
    const float own = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
    const float limit = mix(cutoff, 0.16 + 0.70 * own, smoothstep(0.9, 2.8, lod));
    return alpha * (1.0 + 0.07 * clamp(lod, 0.0, 4.0)) * smoothstep(0.06, 0.40, facing) - limit + cutoff;
}
