#version 460
// ==== fast compile ==== spirv_trim_tests.cpp's shader: every number here stands for the block it is in
layout(constant_id = 1) const uint off = 0u;
layout(constant_id = 2) const uint only = 0u;
layout(location = 0) flat in uint kind;
layout(location = 0) out vec4 colour;
void main() {
    float v = float(kind);
    if ((off & 1u) == 0u)
        for (uint i = 0u; i < kind; ++i) {
            if (i == 7u) break;
            v += 11.0;
        }
    if ((off & 2u) == 0u && kind != 3u) v += 22.0;
    switch (only != 0u ? only : kind) {
    case 1u: v *= 33.0; break;
    case 2u:
        v *= 44.0;
        if (kind == 9u) break;
        v += 45.0;
        break;
    default: v *= 55.0;
    }
    colour = vec4(v);
}
