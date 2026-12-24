// SPDX-License-Identifier: GPL-3.0-only
// ==== face / hand tattoos ==== (HOST) cas_surface_tattoo.hpp
#include "skate3/assets/cas_surface_tattoo.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <stdexcept>

namespace skate3::assets {
namespace {

using Vec = std::array<float, 3>;
Vec add(const Vec& a, const Vec& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec sub(const Vec& a, const Vec& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec mul(const Vec& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
float dot(const Vec& a, const Vec& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec cross(const Vec& a, const Vec& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
float len(const Vec& a) { return std::sqrt(dot(a, a)); }
Vec unit(const Vec& a) { const float l = len(a); return l > 1e-12f ? mul(a, 1 / l) : Vec{}; }
Vec mix3(const Vec& a, const Vec& b, const Vec& c, const Vec& w) { return add(add(mul(a, w[0]), mul(b, w[1])), mul(c, w[2])); }
std::uint8_t byte(float f) { return std::uint8_t(std::clamp(f, 0.f, 1.f) * 255 + .5f); }

constexpr float kMinCos = .2588f, kFullCos = .4226f; // the skin against the anchor: none past 75 degrees, fading out from 65
constexpr float kPlaceWalk = .4f, kPlaceInk = .2f, kPlaceFull = .35f; // the same against the place's own way out
// Metres from the lids' visible edge: no ink to 3 mm, all of it from 6: the lashes and the lid's own dark line are painted 3 to 4 mm out from
// it (measured on the heads' maps).
constexpr float kLash = .003f, kLashFull = .006f;
constexpr Vec kEye{.031f, 1.6496f, .0775f}; // the left eyeball's middle (every body's within 1 cm)
constexpr float kTexelsPerMetre = 2500;
constexpr std::uint32_t kSheet = 512; // the largest tattoo is 20 cm: 500 texels of the chart
constexpr int kLargest = 2048, kGutter = 4, kMargin = 12; // texels; the margin past the ink holds the gutter and 8 clear ones

// The weights of the triangle's point nearest p (Ericson, Real-Time Collision Detection 5.1.5).
Vec nearest_weights(const Vec& p, const Vec& a, const Vec& b, const Vec& c) {
    const Vec ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return {1, 0, 0};
    const Vec bp = sub(p, b);
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return {0, 1, 0};
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) { const float v = d1 / (d1 - d3); return {1 - v, v, 0}; }
    const Vec cp = sub(p, c);
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return {0, 0, 1};
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) { const float w = d2 / (d2 - d6); return {1 - w, 0, w}; }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6)); return {0, 1 - w, w}; }
    const float sum = va + vb + vc;
    if (!(std::abs(sum) > 0)) return {1, 0, 0};
    return {va / sum, vb / sum, vc / sum};
}

struct Near { Vec weights; float distance; };
Near nearest_on(const CasSurface& s, std::uint32_t t, const Vec& p) {
    const auto* i = &s.indices[std::size_t(t) * 3];
    const Vec &a = s.position[i[0]], &b = s.position[i[1]], &c = s.position[i[2]];
    const Vec w = nearest_weights(p, a, b, c);
    return {w, len(sub(mix3(a, b, c, w), p))};
}
bool facing(const CasSurface& s, const std::vector<Vec>& normals, std::uint32_t t, const Vec& way, float min_cos) {
    const auto* i = &s.indices[std::size_t(t) * 3];
    return dot(normals[i[0]], way) > min_cos || dot(normals[i[1]], way) > min_cos || dot(normals[i[2]], way) > min_cos;
}
// (`normals`: s.normal for what may be inked, s.outward for where an anchor may stand)
std::optional<std::pair<std::uint32_t, Near>> nearest_triangle(const CasSurface& s, const std::vector<Vec>& normals, const Vec& p, const Vec& normal, float min_cos) {
    std::optional<std::pair<std::uint32_t, Near>> best;
    for (std::uint32_t t = 0; t < s.indices.size() / 3; ++t) {
        if (best) { // (too far for any point of it to be nearer)
            const Vec d = sub(s.position[s.indices[std::size_t(t) * 3]], p);
            if (const float far_off = best->second.distance + s.longest; dot(d, d) > far_off * far_off) continue;
        }
        if (!facing(s, normals, t, normal, min_cos)) continue;
        const Near n = nearest_on(s, t, p);
        if (!best || n.distance < best->second.distance) best.emplace(t, n);
    }
    return best;
}
CasSurfaceAnchor anchor_at(const CasSurface& s, std::uint32_t t, const Vec& w, const Vec& up) {
    const auto* i = &s.indices[std::size_t(t) * 3];
    CasSurfaceAnchor a;
    a.point = mix3(s.position[i[0]], s.position[i[1]], s.position[i[2]], w);
    a.normal = unit(mix3(s.outward[i[0]], s.outward[i[1]], s.outward[i[2]], w));
    Vec u = sub(up, mul(a.normal, dot(up, a.normal)));
    if (len(u) < 1e-4f) // up along the normal: any direction across it
        u = cross(a.normal, std::abs(a.normal[0]) < .9f ? Vec{1, 0, 0} : Vec{0, 0, 1});
    a.up = unit(u);
    return a;
}

// Where the line p + h dir meets triangle t: its weights and h.
std::optional<std::pair<Vec, float>> line_hit(const CasSurface& s, std::uint32_t t, const Vec& p, const Vec& dir) {
    const auto* i = &s.indices[std::size_t(t) * 3];
    const Vec a = sub(s.position[i[0]], p), e1 = sub(s.position[i[1]], s.position[i[0]]), e2 = sub(s.position[i[2]], s.position[i[0]]), n = cross(e1, e2), c = cross(a, dir);
    const float det = dot(n, dir); // Cramer: a + v e1 + w e2 = h dir
    if (!(std::abs(det) > 1e-14f)) return std::nullopt;
    const float v = dot(e2, c) / det, w = -dot(e1, c) / det;
    if (v < -1e-4f || w < -1e-4f || v + w > 1 + 1e-4f) return std::nullopt;
    return std::pair{Vec{1 - v - w, v, w}, dot(a, n) / det};
}
// A face's skin that the line through p along `normal` meets, the outermost within 15 mm of p; none over a gap.
std::optional<std::pair<std::uint32_t, Vec>> skin_under(const CasSurface& s, const Vec& p, const Vec& normal) {
    std::optional<std::pair<std::uint32_t, Vec>> best;
    constexpr float reach = .015f;
    float outermost = -reach;
    for (std::uint32_t t = 0; t < s.indices.size() / 3; ++t) {
        const auto* i = &s.indices[std::size_t(t) * 3];
        const Vec a = sub(s.position[i[0]], p);
        if (const float far_off = reach + s.longest; dot(a, a) > far_off * far_off || !facing(s, s.outward, t, normal, .5f)) continue;
        const auto hit = line_hit(s, t, p, normal);
        if (!hit || hit->second < outermost || hit->second > reach) continue;
        if (dot(unit(mix3(s.outward[i[0]], s.outward[i[1]], s.outward[i[2]], hit->first)), normal) < .5f) continue;
        outermost = hit->second;
        best.emplace(t, hit->first);
    }
    return best;
}

// The distance at C from those at A and B, unfolding a virtual source into the triangle's plane (fast marching); exact on flat skin.
float unfold(const Vec& a, const Vec& b, const Vec& c, float da, float db) {
    const Vec ab = sub(b, a), ac = sub(c, a);
    float best = std::min(da + len(ac), db + len(sub(c, b)));
    const float l = len(ab);
    if (l < 1e-9f) return best;
    const float cx = dot(ac, ab) / l, cy = std::sqrt(std::max(0.f, dot(ac, ac) - cx * cx));
    const float sx = (da * da - db * db + l * l) / (2 * l), sy = -std::sqrt(std::max(0.f, da * da - sx * sx));
    if (cy - sy < 1e-9f) return best;
    const float at = sx + (cx - sx) * (-sy / (cy - sy)); // where the straight line from the source to C crosses AB
    if (at >= 0 && at <= l) best = std::min(best, std::hypot(cx - sx, cy - sy));
    return best;
}

// The triangles joined to `seed` through triangles that face `normal` and come within `reach` of `from`, and the distance along
// them from `from` to each of their positions.
struct Reached {
    std::vector<std::uint32_t> triangles;
    std::vector<float> along; // per position id; infinite where not reached
};
Reached reach_surface(const CasSurface& s, std::uint32_t seed, const Vec& from, const Vec& normal, float min_cos, float reach) {
    const std::size_t positions = s.vertex.size();
    Reached out;
    out.along.assign(positions, std::numeric_limits<float>::infinity());
    std::vector<std::uint8_t> state(s.indices.size() / 3, 0), done(positions, 0); // state: 0 untried, 1 taken, 2 not
    using Item = std::pair<float, std::uint32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> queue;
    const auto at = [&](std::uint32_t id) -> const Vec& { return s.position[s.vertex[id]]; };
    const auto offer = [&](std::uint32_t id, float d) {
        if (d < out.along[id]) { out.along[id] = d; queue.emplace(d, id); }
    };
    state[seed] = 1;
    out.triangles.push_back(seed);
    for (std::size_t k = 0; k < 3; ++k) {
        const std::uint32_t id = s.weld[s.indices[std::size_t(seed) * 3 + k]];
        offer(id, len(sub(at(id), from)));
    }
    while (!queue.empty()) {
        const auto [d, u] = queue.top();
        queue.pop();
        if (d > out.along[u]) continue;
        done[u] = 1;
        for (std::uint32_t f = s.first[u]; f < s.first[u + 1]; ++f) {
            const std::uint32_t t = s.faces[f];
            if (!state[t]) {
                state[t] = facing(s, s.normal, t, normal, min_cos) && nearest_on(s, t, from).distance <= reach ? 1 : 2;
                if (state[t] == 1) out.triangles.push_back(t);
            }
            if (state[t] != 1) continue;
            std::uint32_t c[3];
            for (std::size_t k = 0; k < 3; ++k) c[k] = s.weld[s.indices[std::size_t(t) * 3 + k]];
            for (int k = 0; k < 3; ++k) {
                const std::uint32_t w = c[k], other = c[(k + 1) % 3] == u ? c[(k + 2) % 3] : c[(k + 1) % 3];
                if (w == u) continue;
                float next = d + len(sub(at(w), at(u)));
                if (other != u && other != w && done[other]) next = std::min(next, unfold(at(u), at(other), at(w), d, out.along[other]));
                offer(w, next);
            }
        }
    }
    return out;
}

// The chart's pixels over a window of UV0.
struct Grid {
    std::array<float, 4> window{}; // CasInkChart::window
    int width = 0, height = 0;
    std::size_t texels() const { return std::size_t(width) * std::size_t(height); }
    float x(float u) const { return (u - window[0]) * window[2] * float(width) - .5f; } // texel centres on whole numbers
    float y(float v) const { return (v - window[1]) * window[3] * float(height) - .5f; }
};
// f(texel, weights) for each texel whose centre the triangle covers.
template <class F> void raster(const CasSurface& s, const Grid& g, std::uint32_t t, F f) {
    const auto* i = &s.indices[std::size_t(t) * 3];
    float x[3], y[3];
    for (int k = 0; k < 3; ++k) { x[k] = g.x(s.uv[i[k]][0]); y[k] = g.y(s.uv[i[k]][1]); }
    const float det = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (!(std::abs(det) > 1e-6f)) return;
    const auto from = [](float a, float b, float c) { return int(std::ceil(std::max(0.f, std::min({a, b, c}) - 1e-3f))); };
    const auto to = [](float a, float b, float c, int size) { return int(std::floor(std::min(float(size - 1), std::max({a, b, c}) + 1e-3f))); };
    const int x0 = from(x[0], x[1], x[2]), x1 = to(x[0], x[1], x[2], g.width), y0 = from(y[0], y[1], y[2]), y1 = to(y[0], y[1], y[2], g.height);
    for (int py = y0; py <= y1; ++py)
        for (int px = x0; px <= x1; ++px) {
            const float u = ((float(px) - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (float(py) - y[0])) / det;
            const float v = ((x[1] - x[0]) * (float(py) - y[0]) - (float(px) - x[0]) * (y[1] - y[0])) / det;
            if (u < -1e-4f || v < -1e-4f || u + v > 1 + 1e-4f) continue;
            f(std::size_t(py) * std::size_t(g.width) + std::size_t(px), Vec{1 - u - v, u, v});
        }
}

int down(float f) { const int i = int(f); return i - (f < float(i)); } // (std::floor is a call without SSE 4.1, and half the painting's time)
bool usable(const SkateTexture& t) { return t.width && t.height && t.rgba.size() == std::size_t(t.width) * t.height * 4; }

// The picture's colour (premultiplied) over one chart texel, which spans step_x x step_y of its own: the mean of up to 8 x 8 of them (a
// player's picture has 2048 a side, line work would shimmer away), bilinear where they are about as large. The edge texels repeat.
std::array<float, 4> picture_at(const SkateTexture& t, float su, float sv, float step_x, float step_y) {
    const int w = int(t.width), h = int(t.height);
    const auto texel = [&](int x, int y) { return &t.rgba[(std::size_t(std::clamp(y, 0, h - 1)) * t.width + std::size_t(std::clamp(x, 0, w - 1))) * 4]; };
    const float fx = su * float(w), fy = sv * float(h);
    std::array<float, 4> out{};
    if (step_x <= 1.5f && step_y <= 1.5f) {
        const int ix = down(fx - .5f), iy = down(fy - .5f);
        const float ax = fx - .5f - float(ix), ay = fy - .5f - float(iy);
        for (int j = 0; j < 2; ++j)
            for (int i = 0; i < 2; ++i) {
                const auto* p = texel(ix + i, iy + j);
                const float a = (i ? ax : 1 - ax) * (j ? ay : 1 - ay) * float(p[3]) / (255.f * 255.f);
                for (std::size_t k = 0; k < 3; ++k) out[k] += a * float(p[k]);
                out[3] += a * 255;
            }
        return out;
    }
    const int nx = std::clamp(int(step_x / 1.5f) + 1, 1, 8), ny = std::clamp(int(step_y / 1.5f) + 1, 1, 8); // (one each 1.5 texels or closer)
    std::uint32_t sum[4] = {};
    for (int j = 0; j < ny; ++j) {
        const int y = down(fy + ((float(j) + .5f) / float(ny) - .5f) * step_y);
        for (int i = 0; i < nx; ++i) {
            const auto* p = texel(down(fx + ((float(i) + .5f) / float(nx) - .5f) * step_x), y);
            for (int k = 0; k < 3; ++k) sum[k] += std::uint32_t(p[k]) * p[3];
            sum[3] += p[3];
        }
    }
    const float scale = 1.f / (255.f * 255.f * float(nx * ny));
    for (std::size_t k = 0; k < 3; ++k) out[k] = float(sum[k]) * scale;
    out[3] = float(sum[3]) * 255 * scale;
    return out;
}
float alpha_at(const SkateTexture& t, float u, float v) { // a map of the part's at UV0
    const float fx = std::clamp(u, 0.f, 1.f) * float(t.width) - .5f, fy = std::clamp(v, 0.f, 1.f) * float(t.height) - .5f;
    const int ix = down(fx), iy = down(fy);
    float out = 0;
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            const auto x = std::size_t(std::clamp(ix + i, 0, int(t.width) - 1)), y = std::size_t(std::clamp(iy + j, 0, int(t.height) - 1));
            out += std::abs(1 - float(i) - (fx - float(ix))) * std::abs(1 - float(j) - (fy - float(iy))) * float(t.rgba[(y * t.width + x) * 4 + 3]);
        }
    return out / 255;
}

// angle / sin(angle) - 1 from the angle's cosine, to 75 degrees within 0.0005 (its power series in (1 - cos) / 2)
float arc_over_sine(float cosine) {
    const float x = (1 - cosine) / 2;
    float sum = 0;
    for (int n = 8; n > 0; --n) sum = (sum + 1) * x * (2.f * float(n) / float(2 * n + 1));
    return sum;
}
const SkateTexture& picture_of(const CasSurfaceTattoo& t) { return t.sheet ? *t.sheet : t.stamp->decal; }

// One tattoo on the triangles it reaches.
struct Placed {
    const CasSurfaceTattoo* tattoo = nullptr;
    Vec at{}, normal{}, right{}, up{};
    float turn_cos = 1, turn_sin = 0, reach = 0;
    std::vector<std::uint32_t> triangles;
    std::vector<Vec> detour;                                   // per triangle, its corners': how much farther along the skin than allowed
    std::array<float, 4> box{1e9f, 1e9f, -1e9f, -1e9f};        // the UV0 it inks
    std::optional<Vec> place;                                  // CasSurfaceTattoo::place

    struct Hit { float u, v, fade; }; // on the picture, 0..1
    std::optional<Hit> hit(const CasSurface& s, std::size_t k, const Vec& w) const {
        const auto* i = &s.indices[std::size_t(triangles[k]) * 3];
        if (!(dot(detour[k], w) <= 0)) return std::nullopt;
        const Vec n = unit(mix3(s.normal[i[0]], s.normal[i[1]], s.normal[i[2]], w));
        const float cosine = dot(n, normal);
        if (!(cosine > kMinCos)) return std::nullopt;
        const Vec q = sub(mix3(s.position[i[0]], s.position[i[1]], s.position[i[2]], w), at);
        if (dot(q, q) > reach * reach) return std::nullopt;
        float x = dot(q, right), y = dot(q, up);
        const float tx = dot(n, right), ty = dot(n, up), tilt2 = tx * tx + ty * ty;
        if (tilt2 > 1e-8f) {
            // The arc from the anchor along the way the skin has bent: the bend by the normal, and no more than how far the skin has really
            // gone from the tangent plane says (both the same on a round thing; a nose or a brow ridge turns the normal only)
            const float dotted = x * tx + y * ty, out2 = dotted * dotted / tilt2, below = std::max(0.f, dotted > 0 ? -dot(q, normal) : dot(q, normal)), below2 = below * below;
            const float bend_cos = out2 + below2 > 0 ? std::max(cosine, (out2 - below2) / (out2 + below2)) : 1.f; // (of twice the angle below / along)
            const float longer = arc_over_sine(bend_cos) * dotted / tilt2;
            x += longer * tx;
            y += longer * ty;
        }
        const float u = (turn_cos * x + turn_sin * y) / tattoo->width + .5f, v = .5f - (turn_cos * y - turn_sin * x) / tattoo->height;
        if (!(u >= 0 && u <= 1 && v >= 0 && v <= 1)) return std::nullopt; // (also a NaN)
        float fade = std::clamp((cosine - kMinCos) / (kFullCos - kMinCos), 0.f, 1.f);
        if (place) {
            const float turned = dot(n, *place);
            if (turned <= kPlaceInk) return std::nullopt;
            fade = std::min(fade, std::clamp((turned - kPlaceInk) / (kPlaceFull - kPlaceInk), 0.f, 1.f));
        }
        if (!s.rim.empty()) fade *= std::clamp((w[0] * s.rim[s.weld[i[0]]] + w[1] * s.rim[s.weld[i[1]]] + w[2] * s.rim[s.weld[i[2]]] - kLash) / (kLashFull - kLash), 0.f, 1.f);
        return Hit{u, v, fade};
    }
};

constexpr CasInkSpot spot(const Vec& point, const Vec& normal, const Vec& up, float width, const std::array<float, 4>& limit) {
    return {point, normal, up, .10f / width, limit, std::max({limit[0], limit[1], limit[2], limit[3]})};
}
// The limits (left, right, up, down) are where a tattoo pushed that way comes to something on the first of the bodies: the walk was run on the
// five heads and every sleeve cut of both genders.
std::span<const CasInkSpot> face_spots() {
    // Measured on the five heads (rays from the eyes' height: 4.5 cm above it, 2.2 cm below an eye, 4.8 cm below and 40 degrees round);
    // the same skin on all of them within 6 mm. Limits: temple and hairline and the bridge of the nose; nose, ear, the eye's corner and the
    // jaw; bridge, temple, lashes and the middle of the cheek.
    static constexpr CasInkSpot spots[] = {
        spot({0, 1.693f, .0987f}, {0, .38f, .925f}, {0, 1, 0}, .05f, {.065f, .065f, .045f, .04f}),            // Forehead
        spot({.0472f, 1.6017f, .0762f}, {.73f, -.19f, .66f}, {0, 1, 0}, .035f, {.045f, .05f, .045f, .05f}),   // Left Cheek
        spot({-.0472f, 1.6017f, .0762f}, {-.73f, -.19f, .66f}, {0, 1, 0}, .035f, {.05f, .045f, .045f, .05f}),
        spot({.0325f, 1.6277f, .0890f}, {.30f, .13f, .945f}, {0, 1, 0}, .02f, {.03f, .045f, .007f, .045f}),    // Under Left Eye
        spot({-.0325f, 1.6277f, .0890f}, {-.30f, .13f, .945f}, {0, 1, 0}, .02f, {.045f, .03f, .007f, .045f}),
    };
    return spots;
}
std::span<const CasInkSpot> hand_spots() {
    // Up is towards the wrist: upright for whoever looks at a hand that hangs at the side (Edit Skater's pose) or a fist held out, and
    // the way the game's own arm tattoos stand (their top is towards the shoulder). Limits: the thumb's side, the little finger's side, the
    // sleeve's edge and the fingers' backs; a knuckle's down is short: under the row is the gap between two fingers.
    static constexpr CasInkSpot spots[] = {
        spot({.5625f, 1.033f, .108f}, {.53f, .83f, -.17f}, {-.82f, .45f, -.36f}, .05f, {.055f, .036f, .048f, .065f}), // Left Hand
        spot({-.5625f, 1.033f, .108f}, {-.53f, .83f, -.17f}, {.82f, .45f, -.36f}, .05f, {.036f, .055f, .048f, .065f}),
        spot({.5907f, 1.0164f, .1158f}, {.73f, .665f, -.147f}, {-.65f, .625f, -.42f}, .06f, {.042f, .042f, .042f, .026f}), // Left Knuckles
        spot({-.5907f, 1.0164f, .1158f}, {-.73f, .665f, -.147f}, {.65f, .625f, -.42f}, .06f, {.042f, .042f, .042f, .026f}),
    };
    return spots;
}
const CasInkSpot* ink_spot(int zone, int location) {
    const auto spots = cas_ink_spots(zone);
    return location >= 0 && std::size_t(location) < spots.size() ? &spots[std::size_t(location)] : nullptr;
}

} // namespace

std::span<const CasInkSpot> cas_ink_spots(int zone) {
    return zone == ink_zone_face ? face_spots() : zone == ink_zone_hand ? hand_spots() : std::span<const CasInkSpot>{};
}

std::array<float, 4> checked_ink_placement(int zone, int location, std::array<float, 4> p) {
    const auto* spot = ink_spot(zone, location);
    if (!spot) return {0, 1, 0, 0};
    if (!std::isfinite(p[0])) p[0] = 0;
    if (std::abs(p[0]) > 6.2832f) p[0] = std::remainder(p[0], 6.28318531f);
    p[1] = std::isfinite(p[1]) ? std::clamp(p[1], .5f, 25.f) : spot->scale;
    if (!std::isfinite(p[2]) || !std::isfinite(p[3])) p[2] = p[3] = 0;
    if (const double away = std::hypot(p[2] / double(spot->limit[p[2] < 0 ? 0 : 1]), p[3] / double(spot->limit[p[3] > 0 ? 2 : 3])); away > 1) {
        const double k = 1 / away * (1 - 1e-5); // (a little inside, so checking it again changes nothing)
        p[2] = float(p[2] * k);
        p[3] = float(p[3] * k);
    }
    for (const std::size_t k : {std::size_t{2}, std::size_t{3}}) if (std::abs(p[k]) < 1e-6f) p[k] = 0; // (else a stick held at the limit shrinks the other way for ever)
    return p;
}

CasSurface cas_surface(std::span<const SkateVertex> vertices, std::span<const std::uint32_t> indices, bool native_frames, bool face) {
    if (indices.size() % 3 != 0 || std::any_of(indices.begin(), indices.end(), [&](auto i) { return i >= vertices.size(); }))
        throw std::invalid_argument("cas_surface: bad triangle list");
    CasSurface s;
    s.face = face;
    const std::size_t count = vertices.size();
    std::vector<std::uint8_t> sound(count, 1);
    for (const auto& v : vertices) {
        s.position.push_back({v.position[0], v.position[1], v.position[2]});
        s.uv.push_back({v.uv[0], v.uv[1]});
        Vec n{v.normal[0], v.normal[1], v.normal[2]};
        if (native_frames) { // map.vert: N = cross(T, B), B = (decal_uv, tangent_frame as a float)
            float bz;
            std::memcpy(&bz, v.tangent_frame, sizeof bz);
            n = cross(n, {v.decal_uv[0], v.decal_uv[1], bz});
        }
        s.normal.push_back(unit(n));
        const auto fine = [](float f, float most) { return std::abs(f) < most; }; // (false for a NaN)
        const auto &p = s.position.back(), &m = s.normal.back();
        sound[s.uv.size() - 1] = fine(p[0], 100) && fine(p[1], 100) && fine(p[2], 100) && fine(s.uv.back()[0], 16) && fine(s.uv.back()[1], 16) && dot(m, m) > .5f;
    }
    for (std::size_t t = 0; t + 2 < indices.size(); t += 3)
        if (sound[indices[t]] && sound[indices[t + 1]] && sound[indices[t + 2]]) s.indices.insert(s.indices.end(), &indices[t], &indices[t] + 3);

    // Positions within 0.05 mm are one.
    std::vector<std::uint32_t> order;
    for (std::uint32_t v = 0; v < count; ++v) if (sound[v]) order.push_back(v);
    std::sort(order.begin(), order.end(), [&](auto a, auto b) { return s.position[a][0] < s.position[b][0]; });
    s.weld.assign(count, 0);
    std::vector<std::uint32_t> island(count); // the vertices of one UV0 island hang together (union-find)
    std::iota(island.begin(), island.end(), 0u);
    const auto root = [&](std::uint32_t v) { while (island[v] != v) v = island[v] = island[island[v]]; return v; };
    for (std::size_t i = 0; i < order.size(); ++i) {
        const auto v = order[i];
        const Vec& p = s.position[v];
        auto id = std::uint32_t(s.vertex.size());
        for (std::size_t j = i; j-- > 0 && p[0] - s.position[order[j]][0] <= 5e-5f;) {
            const auto o = order[j];
            if (len(sub(p, s.position[o])) > 5e-5f) continue;
            id = s.weld[o];
            if (std::abs(s.uv[v][0] - s.uv[o][0]) < 1e-5f && std::abs(s.uv[v][1] - s.uv[o][1]) < 1e-5f) island[root(v)] = root(o);
        }
        s.weld[v] = id;
        if (id == s.vertex.size()) s.vertex.push_back(v);
    }
    std::vector<std::array<std::uint32_t, 2>> lids; // the open edges round the eyes
    if (face) {
        std::vector<double> area(count, 0);
        for (std::size_t t = 0; t < s.indices.size(); t += 3) { island[root(s.indices[t + 1])] = root(s.indices[t]); island[root(s.indices[t + 2])] = root(s.indices[t]); }
        for (std::size_t t = 0; t < s.indices.size(); t += 3) {
            const auto &a = s.uv[s.indices[t]], &b = s.uv[s.indices[t + 1]], &c = s.uv[s.indices[t + 2]];
            area[root(s.indices[t])] += std::abs((double(b[0]) - a[0]) * (double(c[1]) - a[1]) - (double(c[0]) - a[0]) * (double(b[1]) - a[1]));
        }
        const auto largest = std::uint32_t(std::max_element(area.begin(), area.end()) - area.begin());
        std::vector<std::uint32_t> kept;
        for (std::size_t t = 0; t < s.indices.size(); t += 3)
            if (root(s.indices[t]) == largest) kept.insert(kept.end(), &s.indices[t], &s.indices[t] + 3);
        s.indices = std::move(kept);

        const auto side = [](const Vec& p) { return Vec{std::abs(p[0]), p[1], p[2]}; };
        const auto opening = [&] {
            std::vector<std::array<std::uint32_t, 2>> edges, open;
            for (std::size_t i = 0; i < s.indices.size(); ++i) {
                const auto a = s.weld[s.indices[i]], b = s.weld[s.indices[i % 3 == 2 ? i - 2 : i + 1]];
                edges.push_back({std::min(a, b), std::max(a, b)});
            }
            std::sort(edges.begin(), edges.end());
            for (std::size_t i = 0, j = 0; i < edges.size(); i = j) {
                while (j < edges.size() && edges[j] == edges[i]) ++j;
                if (j == i + 1 && len(sub(side(s.position[s.vertex[edges[i][0]]]), kEye)) < .025f) open.push_back(edges[i]);
            }
            return open;
        };
        lids = opening();
        if (lids.empty()) { // Skate 1's lids go on behind the eyeball and close on one point there: that fan is no skin, its edge is the opening
            for (const float left : {1.f, -1.f}) {
                std::pair<float, std::uint32_t> middle{.01f, ~0u};
                for (const auto v : s.indices) middle = std::min(middle, {len(sub(s.position[v], {left * kEye[0], kEye[1], kEye[2]})), s.weld[v]});
                std::vector<std::uint32_t> skin;
                for (std::size_t t = 0; t < s.indices.size(); t += 3)
                    if (std::none_of(&s.indices[t], &s.indices[t] + 3, [&](auto v) { return s.weld[v] == middle.second; })) skin.insert(skin.end(), &s.indices[t], &s.indices[t] + 3);
                s.indices = std::move(skin);
            }
            lids = opening();
        }
    }
    s.first.assign(s.vertex.size() + 1, 0);
    for (const auto i : s.indices) ++s.first[s.weld[i] + 1];
    std::partial_sum(s.first.begin(), s.first.end(), s.first.begin());
    s.faces.resize(s.indices.size());
    auto fill = s.first;
    for (std::size_t i = 0; i < s.indices.size(); ++i) s.faces[fill[s.weld[s.indices[i]]]++] = std::uint32_t(i / 3);

    std::vector<double> skin(s.vertex.size(), 0); // the area of the triangles at a position
    for (std::size_t t = 0; t < s.indices.size(); t += 3) {
        const Vec &a = s.position[s.indices[t]], &b = s.position[s.indices[t + 1]], &c = s.position[s.indices[t + 2]];
        s.longest = std::max({s.longest, len(sub(b, a)), len(sub(c, b)), len(sub(a, c))});
        for (std::size_t k = 0; k < 3; ++k) skin[s.weld[s.indices[t + k]]] += len(cross(sub(b, a), sub(c, a)));
    }
    s.outward = s.normal;
    if (face) {
        // From the opening on over the lids' inner side (it does not look forward), which goes in deeper on some heads: the lids' visible edge
        std::vector<std::uint8_t> inside(s.vertex.size(), 0);
        std::vector<std::uint32_t> front;
        const auto mark = [&](std::uint32_t id) { if (!inside[id]) { inside[id] = 1; front.push_back(id); } };
        for (const auto& [a, b] : lids) { mark(a); mark(b); }
        while (!front.empty()) {
            const auto id = front.back();
            front.pop_back();
            for (auto f = s.first[id]; f < s.first[id + 1]; ++f)
                for (std::size_t k = 0; k < 3; ++k) {
                    const auto a = s.weld[s.indices[std::size_t(s.faces[f]) * 3 + k]], b = s.weld[s.indices[std::size_t(s.faces[f]) * 3 + (k + 1) % 3]];
                    const Vec &p = s.position[s.vertex[a]], &n = s.normal[s.vertex[a]];
                    if (n[2] < .5f && len(sub({std::abs(p[0]), p[1], p[2]}, kEye)) < .025f) mark(a);
                    if (inside[a] && inside[b]) lids.push_back({a, b});
                }
        }
        s.rim.assign(s.vertex.size(), 1);
        for (std::size_t i = 0; i < s.vertex.size(); ++i)
            for (const auto& [a, b] : lids) {
                const Vec &p = s.position[s.vertex[i]], &from = s.position[s.vertex[a]], along = sub(s.position[s.vertex[b]], from);
                const float t = std::clamp(dot(sub(p, from), along) / std::max(dot(along, along), 1e-12f), 0.f, 1.f);
                s.rim[i] = std::min(s.rim[i], len(sub(sub(p, from), mul(along, t))));
            }
        // Skin that looks at other skin within 3 cm (the inside of the lips, a nostril) has no way out: no anchor stands there
        for (std::size_t i = 0; i < s.vertex.size(); ++i) {
            const Vec& n = s.normal[s.vertex[i]];
            const Vec from = add(s.position[s.vertex[i]], mul(n, 5e-4f));
            for (std::uint32_t t = 0; skin[i] > 0 && t < s.indices.size() / 3; ++t) {
                const Vec d = sub(s.position[s.indices[std::size_t(t) * 3]], from);
                if (const float far_off = .03f + s.longest; dot(d, d) > far_off * far_off) continue;
                if (const auto hit = line_hit(s, t, from, n); hit && hit->second > 0 && hit->second < .03f) skin[i] = 0;
            }
        }
        constexpr float radius = .020f;
        std::vector<Vec> smooth(s.vertex.size());
        for (std::size_t i = 0; i < s.vertex.size(); ++i) // (s.vertex is in order of x)
            for (int way : {-1, 1})
                for (std::size_t j = way > 0 ? i : i - 1; j < s.vertex.size(); j += std::size_t(way)) {
                    const Vec d = sub(s.position[s.vertex[j]], s.position[s.vertex[i]]);
                    if (std::abs(d[0]) > radius) break;
                    const float near = 1 - dot(d, d) / (radius * radius);
                    if (near > 0) smooth[i] = add(smooth[i], mul(s.normal[s.vertex[j]], near * near * float(skin[j])));
                }
        for (const auto v : order) s.outward[v] = skin[s.weld[v]] > 0 ? unit(smooth[s.weld[v]]) : Vec{};
    }
    return s;
}

std::shared_ptr<const CasSurface> cas_ink_surface(const CasPartGeometry& g) {
    try {
        auto s = std::make_shared<CasSurface>(cas_surface(g.model.vertices, g.model.indices, g.model.native_frames, g.slot == "Rostral"));
        if (!s->indices.empty()) return s;
    } catch (const std::invalid_argument&) {}
    return nullptr;
}

std::optional<CasSurfaceAnchor> cas_surface_snap(const CasSurface& s, const std::array<float, 3>& point, const std::array<float, 3>& normal,
                                                 const std::array<float, 3>& up) {
    const auto hit = nearest_triangle(s, s.outward, point, unit(normal), kMinCos);
    if (!hit) return std::nullopt;
    return anchor_at(s, hit->first, hit->second.weights, up);
}

CasSurfaceAnchor cas_surface_move(const CasSurface& s, const CasSurfaceAnchor& anchor, float dx, float dy, const std::array<float, 3>& place) {
    const Vec home = unit(place);
    const auto strays = [&](const CasSurfaceAnchor& a) { return dot(home, home) > .5f && dot(a.normal, home) < kPlaceWalk; };
    const auto hit = nearest_triangle(s, s.outward, anchor.point, unit(anchor.normal), .5f);
    const float length = std::hypot(dx, dy);
    if (!hit || !(length > 0 && length < 10)) return anchor;
    CasSurfaceAnchor at = anchor;
    std::uint32_t triangle = hit->first;
    for (float left = length, step; left > 0; left -= step) { // (whole steps, then the rest: farther the same way goes on along the same path)
        step = std::min(left, .003f);
        const Vec right = unit(cross(at.up, at.normal)), up = cross(at.normal, right);
        const Vec target = add(at.point, add(mul(right, step * dx / length), mul(up, step * dy / length)));
        if (s.face) {
            CasSurfaceAnchor next = at;
            if (const auto skin = skin_under(s, target, at.normal)) next = anchor_at(s, skin->first, skin->second, at.up);
            else next.point = target; // over a gap: on in the air
            if (strays(next)) break;
            at = next;
            continue;
        }
        // only skin joined to where it is now and as near as the step: never a neighbouring finger or the far side
        std::uint32_t best = triangle;
        Near near = nearest_on(s, triangle, target);
        for (const auto t : reach_surface(s, triangle, target, at.normal, .5f, 2 * step + .001f).triangles)
            if (const Near n = nearest_on(s, t, target); n.distance < near.distance) { best = t; near = n; }
        const auto next = anchor_at(s, best, near.weights, at.up);
        if (strays(next)) break;
        at = next;
        triangle = best;
    }
    if (s.face) // not off the neck's edge: an eye's gap is under 1 cm to its rim
        if (const auto skin = nearest_triangle(s, s.outward, at.point, at.normal, .5f); skin && skin->second.distance > .01f)
            at = anchor_at(s, skin->first, skin->second.weights, at.up);
    return at;
}

std::optional<CasSurfaceAnchor> cas_ink_anchor(const CasSurface& s, int zone, int location, const std::array<float, 4>& placement) {
    const auto* spot = ink_spot(zone, location);
    if (!spot) return std::nullopt;
    const auto at = cas_surface_snap(s, spot->point, spot->normal, spot->up);
    if (!at || len(sub(at->point, spot->point)) > .02f) return std::nullopt;
    const auto p = checked_ink_placement(zone, location, placement);
    return cas_surface_move(s, *at, p[2], p[3], zone == ink_zone_hand ? spot->normal : Vec{});
}

SkateTexture cas_ink_sheet(const SkateTexture& picture) {
    if (!usable(picture)) return {};
    const std::uint32_t block = std::max(1u, (std::max(picture.width, picture.height) + kSheet - 1) / kSheet);
    SkateTexture out;
    out.name = picture.name;
    out.width = std::max(1u, picture.width / block);
    out.height = std::max(1u, picture.height / block);
    if (block == 1) { out.rgba = picture.rgba; return out; }
    out.rgba.resize(std::size_t(out.width) * out.height * 4);
    for (std::uint32_t y = 0; y < out.height; ++y)
        for (std::uint32_t x = 0; x < out.width; ++x) {
            std::uint64_t sum[4] = {}, count = 0;
            for (std::uint32_t j = y * block; j < std::min(picture.height, (y + 1) * block); ++j) {
                const auto* p = &picture.rgba[(std::size_t(j) * picture.width + std::size_t(x) * block) * 4];
                for (std::uint32_t i = x * block; i < std::min(picture.width, (x + 1) * block); ++i, p += 4, ++count) {
                    for (int k = 0; k < 3; ++k) sum[k] += std::uint32_t(p[k]) * p[3]; // (a clear texel's colour does not count)
                    sum[3] += p[3];
                }
            }
            auto* o = &out.rgba[(std::size_t(y) * out.width + x) * 4];
            for (int k = 0; k < 3; ++k) o[k] = std::uint8_t(sum[3] ? (sum[k] + sum[3] / 2) / sum[3] : 0);
            o[3] = std::uint8_t((sum[3] + count / 2) / count);
        }
    return out;
}

CasInkChart cas_paint_surface(const CasSurface& s, std::span<const CasSurfaceTattoo> tattoos, const SkateTexture* painted_hair, const SkateTexture* overlay) {
    CasInkChart out;
    std::vector<Placed> placed;
    bool pictures = false;
    double inked = 0, metres_u = 0, metres_v = 0; // the inked skin, and its metres per u / v squared times it
    std::array<float, 4> box{1e9f, 1e9f, -1e9f, -1e9f};
    for (const auto& t : tattoos) {
        if (!t.stamp || !usable(picture_of(t)) || !(t.width > 1e-4f && t.width < 2) || !(t.height > 1e-4f && t.height < 2) || !std::isfinite(t.rotation)) continue;
        Placed p;
        p.tattoo = &t;
        p.at = t.anchor.point;
        p.normal = unit(t.anchor.normal);
        p.right = unit(cross(t.anchor.up, p.normal));
        p.up = cross(p.normal, p.right);
        p.turn_cos = std::cos(t.rotation);
        p.turn_sin = std::sin(t.rotation);
        p.reach = std::hypot(t.width, t.height) / 2 + .004f;
        if (const Vec place = unit(t.place); dot(place, place) > .5f) p.place = place;
        const auto seed = nearest_triangle(s, s.normal, p.at, p.normal, kMinCos);
        if (!seed || !(seed->second.distance <= .02f) || len(p.right) == 0) continue;
        Reached reached;
        if (!s.face) reached = reach_surface(s, seed->first, p.at, p.normal, kMinCos, p.reach);
        else
            for (std::uint32_t f = 0; f < s.indices.size() / 3; ++f)
                if (facing(s, s.normal, f, p.normal, kMinCos) && nearest_on(s, f, p.at).distance <= p.reach) reached.triangles.push_back(f);
        for (const auto triangle : reached.triangles) {
            const auto* v = &s.indices[std::size_t(triangle) * 3];
            Vec d{};
            if (!s.face) for (std::size_t k = 0; k < 3; ++k) d[k] = reached.along[s.weld[v[k]]] - (t.max_detour * len(sub(s.position[v[k]], p.at)) + .004f);
            p.triangles.push_back(triangle);
            p.detour.push_back(d);
            // Where on UV0 the ink falls, by a point each millimetre
            const Vec e1 = sub(s.position[v[1]], s.position[v[0]]), e2 = sub(s.position[v[2]], s.position[v[0]]);
            const auto &a = s.uv[v[0]], &b = s.uv[v[1]], &c = s.uv[v[2]];
            const float u1 = b[0] - a[0], v1 = b[1] - a[1], u2 = c[0] - a[0], v2 = c[1] - a[1], det = u1 * v2 - u2 * v1;
            if (!(std::abs(det) > 1e-12f)) continue; // no UVs here
            const int n = int(std::clamp(std::ceil(std::max({len(e1), len(e2), len(sub(e1, e2))}) / .001f), 1.f, 256.f));
            const float pad_u = std::max({std::abs(u1), std::abs(u2), std::abs(u1 - u2)}) / float(n), pad_v = std::max({std::abs(v1), std::abs(v2), std::abs(v1 - v2)}) / float(n);
            int hits = 0;
            for (int j = 0; j <= n; ++j)
                for (int i = 0; i + j <= n; ++i) {
                    const Vec w{float(n - i - j) / float(n), float(i) / float(n), float(j) / float(n)};
                    if (!p.hit(s, p.triangles.size() - 1, w)) continue;
                    const float u = a[0] + w[1] * u1 + w[2] * u2, q = a[1] + w[1] * v1 + w[2] * v2;
                    p.box = {std::min(p.box[0], u - pad_u), std::min(p.box[1], q - pad_v), std::max(p.box[2], u + pad_u), std::max(p.box[3], q + pad_v)};
                    ++hits;
                }
            const double area = double(len(cross(e1, e2))) * hits / ((n + 1) * (n + 2));
            const Vec du = mul(sub(mul(e1, v2), mul(e2, v1)), 1 / det), dv = mul(sub(mul(e2, u1), mul(e1, u2)), 1 / det);
            inked += area;
            metres_u += area * len(du); // (the mean, not its square: a few stretched triangles between the fingers would make the chart huge)
            metres_v += area * len(dv);
        }
        if (p.box[0] > p.box[2]) continue;
        box = {std::min(box[0], p.box[0]), std::min(box[1], p.box[1]), std::max(box[2], p.box[2]), std::max(box[3], p.box[3])};
        pictures |= t.stamp->local_png;
        placed.push_back(std::move(p));
    }
    if (placed.empty() || !(inked > 0)) return out;

    Grid grid;
    const auto axis = [&](int k, double metres) { // the window along u (0) or v (1): its size in texels; `metres` a UV unit
        const float from = box[std::size_t(k)], span = std::max(box[std::size_t(k) + 2] - from, 1e-5f);
        const int inner = int(std::clamp(std::ceil(double(span) * metres * kTexelsPerMetre), 4., double(kLargest - 2 * kMargin)));
        const int size = (inner + 2 * kMargin + 3) & ~3;
        const float texel = span / float(size - 2 * kMargin);
        grid.window[std::size_t(k)] = from - float(kMargin) * texel;
        grid.window[std::size_t(k) + 2] = 1 / (texel * float(size));
        return size;
    };
    const double per_u = metres_u / inked, per_v = metres_v / inked;
    grid.width = axis(0, per_u);
    grid.height = axis(1, per_v);
    const float texel_metres = float(std::max(per_u / (double(grid.window[2]) * grid.width), per_v / (double(grid.window[3]) * grid.height)));
    const auto blank = [&](SkateTexture& t, const char* name, std::uint8_t fill) {
        t.name = name;
        t.width = std::uint32_t(grid.width);
        t.height = std::uint32_t(grid.height);
        t.rgba.assign(grid.texels() * 4, fill);
    };
    out.window = grid.window;
    blank(out.ink, "skin_ink", 255);
    if (pictures) blank(out.colour, "skin_ink_colour", 0);

    std::vector<std::uint16_t> painted(grid.texels(), 0); // the tattoo that last inked a texel: once each, though triangles share edges
    std::vector<std::uint32_t> touched;
    std::uint16_t number = 0;
    for (const auto& p : placed) {
        ++number;
        const auto& picture = picture_of(*p.tattoo);
        const float step_x = texel_metres * float(picture.width) / p.tattoo->width, step_y = texel_metres * float(picture.height) / p.tattoo->height;
        for (std::size_t k = 0; k < p.triangles.size(); ++k)
            raster(s, grid, p.triangles[k], [&](std::size_t at, const Vec& w) {
                if (painted[at] == number) return;
                const auto hit = p.hit(s, k, w);
                if (!hit) return;
                if (!painted[at]) touched.push_back(std::uint32_t(at));
                painted[at] = number;
                auto c = picture_at(picture, hit->u, hit->v, step_x, step_y);
                for (auto& f : c) f *= hit->fade;
                if (c[3] <= 0) return;
                auto* ink = &out.ink.rgba[at * 4];
                for (std::size_t i = 0; i < 3; ++i) ink[i] = byte(ink[i] / 255.f * (1 - (c[3] - c[i]))); // x lerp(1, rgb, a)
                if (!pictures) return;
                auto* o = &out.colour.rgba[at * 4];
                if (p.tattoo->stamp->local_png) { // over, straight alpha
                    const float under = o[3] / 255.f * (1 - c[3]), alpha = c[3] + under;
                    for (std::size_t i = 0; i < 3; ++i) o[i] = byte((c[i] + o[i] / 255.f * under) / alpha);
                    o[3] = byte(alpha);
                }
            });
    }
    // Hair over the ink: what the diffuse has painted into it is multiplied by the ink, the live overlay is drawn over it by the program,
    // and both would be coloured by the picture's colours, which come after it.
    const auto* hair = painted_hair && usable(*painted_hair) ? painted_hair : nullptr;
    const auto* over = pictures && overlay && usable(*overlay) ? overlay : nullptr;
    if (hair || over)
        for (const auto at : touched) {
            const float u = grid.window[0] + (float(at % std::uint32_t(grid.width)) + .5f) / (grid.window[2] * float(grid.width));
            const float v = grid.window[1] + (float(at / std::uint32_t(grid.width)) + .5f) / (grid.window[3] * float(grid.height));
            const float bare = hair ? 1 - alpha_at(*hair, u, v) : 1.f;
            auto* ink = &out.ink.rgba[std::size_t(at) * 4];
            for (int i = 0; i < 3; ++i) ink[i] = byte(1 - (1 - ink[i] / 255.f) * bare);
            if (pictures) {
                auto& alpha = out.colour.rgba[std::size_t(at) * 4 + 3];
                alpha = byte(alpha / 255.f * bare * (over ? 1 - alpha_at(*over, u, v) : 1.f));
            }
        }

    // The gutter: texels past an island's edge copy the inked one beside them (mips and filtering).
    std::vector<std::uint8_t> covered(grid.texels(), 0);
    const float pad_u = float(kMargin) / (grid.window[2] * float(grid.width)), pad_v = float(kMargin) / (grid.window[3] * float(grid.height));
    for (std::uint32_t t = 0; t < s.indices.size() / 3; ++t) {
        const auto* i = &s.indices[std::size_t(t) * 3];
        const auto [u0, u1] = std::minmax({s.uv[i[0]][0], s.uv[i[1]][0], s.uv[i[2]][0]});
        const auto [v0, v1] = std::minmax({s.uv[i[0]][1], s.uv[i[1]][1], s.uv[i[2]][1]});
        if (std::any_of(placed.begin(), placed.end(), [&](const Placed& p) { return u1 > p.box[0] - pad_u && v1 > p.box[1] - pad_v && u0 < p.box[2] + pad_u && v0 < p.box[3] + pad_v; }))
            raster(s, grid, t, [&](std::size_t at, const Vec&) { covered[at] = 1; });
    }
    constexpr int step[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}}; // straight ones first
    std::vector<std::uint32_t> front = std::move(touched), next;
    for (int pass = 0; pass < kGutter; ++pass, front.swap(next)) {
        next.clear();
        for (const auto& [dx, dy] : step)
            for (const auto at : front) {
                const int x = int(at % std::uint32_t(grid.width)) + dx, y = int(at / std::uint32_t(grid.width)) + dy;
                if (x < 0 || y < 0 || x >= grid.width || y >= grid.height) continue;
                const std::size_t to = std::size_t(y) * std::size_t(grid.width) + std::size_t(x);
                if (covered[to]) continue;
                covered[to] = 1;
                std::memcpy(&out.ink.rgba[to * 4], &out.ink.rgba[std::size_t(at) * 4], 4);
                if (pictures) std::memcpy(&out.colour.rgba[to * 4], &out.colour.rgba[std::size_t(at) * 4], 4);
                next.push_back(std::uint32_t(to));
            }
    }
    return out;
}

CasInkChart cas_ink_chart(const CasSurface& s, std::span<const CasSkinInk> inks, const SkateTexture* painted_hair, const SkateTexture* overlay) {
    std::vector<CasSurfaceTattoo> tattoos;
    for (const auto& ink : inks.first(std::min(inks.size(), cas_ink_most))) {
        const auto p = checked_ink_placement(ink.stamp.zone, ink.location, ink.stamp.placement);
        const auto anchor = cas_ink_anchor(s, ink.stamp.zone, ink.location, p);
        const auto& sheet = ink.sheet ? *ink.sheet : ink.stamp.decal;
        if (!anchor || !usable(sheet)) continue;
        CasSurfaceTattoo t;
        t.stamp = &ink.stamp;
        t.sheet = ink.sheet.get();
        t.anchor = *anchor;
        t.width = .10f / p[1];
        t.height = t.width * float(sheet.height) / float(sheet.width);
        t.rotation = p[0];
        if (ink.stamp.zone == ink_zone_hand) t.place = ink_spot(ink.stamp.zone, ink.location)->normal;
        tattoos.push_back(t);
    }
    return cas_paint_surface(s, tattoos, painted_hair, overlay);
}

std::vector<std::pair<std::uint32_t, std::uint32_t>> cas_ink_window_words(const std::array<float, 4>& window) {
    std::vector<std::pair<std::uint32_t, std::uint32_t>> out;
    for (std::uint32_t k = 0; k < 4; ++k) {
        std::uint32_t word;
        std::memcpy(&word, &window[k], sizeof word);
        out.emplace_back(native_bank_ink_window_word + k, word);
    }
    return out;
}

} // namespace skate3::assets
