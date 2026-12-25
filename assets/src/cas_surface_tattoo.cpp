// SPDX-License-Identifier: GPL-3.0-only
// ==== face / hand tattoos ==== (HOST) cas_surface_tattoo.hpp
#include "skate3/assets/cas_surface_tattoo.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <stdexcept>
#include <string>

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
constexpr float kPlaceWalk = .4f, kPlaceInk = .25f, kPlaceFull = .5f; // the same against the place's own way out (on a finger that finger's back)
constexpr float kDetourFade = .003f; // metres of detour (CasSurfaceTattoo::max_detour) over which the ink ends
constexpr float kLidSide = .005f, kLidUp = .0065f, kLidDown = .003f; // metres round an eye's opening, seen from the front: lids and lashes, no ink
constexpr float kLidFade = .002f;                                     // and as many more until it is all there
constexpr Vec kEye{.031f, 1.6496f, .0775f}; // the left eyeball's middle (every body's within 1 cm)
// Texels a metre of skin: what the sharpest picture needs (a quarter more than its own texels: they lie askew to it), within these; fewer
// where a chart would pass kMostTexels.
constexpr float kCoarsest = 3500, kFinest = 10000, kSharper = 1.25f;
constexpr double kMostTexels = 768 * 1024;
constexpr std::uint32_t kSheet = 512;
constexpr int kLargest = 2048, kGutter = 4, kClear = 8; // texels: past an island's edge (twice that at the finest), and clear round everything
constexpr float kPatch = .005f; // metres: the skin is laid out exactly at points this far apart, and by a curve through them between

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
// What painting measures on: the skater's own shape, where there is one
const std::vector<Vec>& skin_of(const CasSurface& s) { return s.shaped.empty() ? s.position : s.shaped; }
const std::vector<Vec>& ways_of(const CasSurface& s) { return s.shaped.empty() ? s.normal : s.shaped_normal; }
Near nearest_on(const CasSurface& s, const std::vector<Vec>& skin, std::uint32_t t, const Vec& p) {
    const auto* i = &s.indices[std::size_t(t) * 3];
    const Vec &a = skin[i[0]], &b = skin[i[1]], &c = skin[i[2]];
    const Vec w = nearest_weights(p, a, b, c);
    return {w, len(sub(mix3(a, b, c, w), p))};
}
bool facing(const CasSurface& s, const std::vector<Vec>& normals, std::uint32_t t, const Vec& way, float min_cos) {
    const auto* i = &s.indices[std::size_t(t) * 3];
    return dot(normals[i[0]], way) > min_cos || dot(normals[i[1]], way) > min_cos || dot(normals[i[2]], way) > min_cos;
}
// (`normals`: s.normal for what may be inked, s.outward for where an anchor may stand)
std::optional<std::pair<std::uint32_t, Near>> nearest_triangle(const CasSurface& s, const std::vector<Vec>& skin, const std::vector<Vec>& normals, const Vec& p, const Vec& normal, float min_cos) {
    std::optional<std::pair<std::uint32_t, Near>> best;
    for (std::uint32_t t = 0; t < s.indices.size() / 3; ++t) {
        if (best) { // (too far for any point of it to be nearer)
            const Vec d = sub(skin[s.indices[std::size_t(t) * 3]], p);
            if (const float far_off = best->second.distance + s.longest; dot(d, d) > far_off * far_off) continue;
        }
        if (!facing(s, normals, t, normal, min_cos)) continue;
        const Near n = nearest_on(s, skin, t, p);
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

// The finger a point of triangle t is on: which one, how much, and its way
struct OnFinger { std::uint8_t finger = 0; float weight = 0; Vec way{}; };
OnFinger on_finger(const CasSurface& s, std::uint32_t t, const Vec& w) {
    OnFinger best;
    if (s.finger.empty()) return best;
    for (std::size_t k = 0; k < 3; ++k) {
        OnFinger here{s.finger[s.weld[s.indices[std::size_t(t) * 3 + k]]]};
        if (!here.finger) continue;
        for (std::size_t j = 0; j < 3; ++j)
            if (const auto id = s.weld[s.indices[std::size_t(t) * 3 + j]]; s.finger[id] == here.finger) {
                here.weight += w[j] * s.on_finger[id];
                here.way = add(here.way, mul(s.finger_way[id], w[j] * s.on_finger[id]));
            }
        if (here.weight > best.weight) best = here;
    }
    best.way = unit(best.way);
    return best;
}
// The way out of the back there: the place's own on the hand, on a finger square to it (a finger bends down, its back is still its back)
Vec back_of(const Vec& place, const Vec& way, float weight) { return unit(sub(place, mul(way, weight * dot(place, way)))); }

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
Reached reach_surface(const CasSurface& s, const std::vector<Vec>& skin, const std::vector<Vec>& normals, std::uint32_t seed, const Vec& from, const Vec& normal, float min_cos, float reach) {
    const std::size_t positions = s.vertex.size();
    Reached out;
    out.along.assign(positions, std::numeric_limits<float>::infinity());
    std::vector<std::uint8_t> state(s.indices.size() / 3, 0), done(positions, 0); // state: 0 untried, 1 taken, 2 not
    using Item = std::pair<float, std::uint32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> queue;
    const auto at = [&](std::uint32_t id) -> const Vec& { return skin[s.vertex[id]]; };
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
                state[t] = facing(s, normals, t, normal, min_cos) && nearest_on(s, skin, t, from).distance <= reach ? 1 : 2;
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
// f(row, first, last, s, t, ds, dt) for each row of texels whose centres the triangle (its corners in texels) covers: the weights of its
// second and third corner at `first`, and how they grow from texel to texel.
template <class F> void rows(const Grid& g, const std::array<float, 3>& x, const std::array<float, 3>& y, F f) {
    const double e1x = double(x[1]) - x[0], e1y = double(y[1]) - y[0], e2x = double(x[2]) - x[0], e2y = double(y[2]) - y[0], det = e1x * e2y - e2x * e1y;
    if (!(std::abs(det) > 1e-6)) return;
    const double dsx = e2y / det, dsy = -e2x / det, dtx = -e1y / det, dty = e1x / det;
    const int y0 = int(std::max(0.f, std::min({y[0], y[1], y[2]}) + .999f)), y1 = int(std::min(float(g.height - 1), std::max({y[0], y[1], y[2]}) + .001f));
    for (int row = y0; row <= y1; ++row) {
        const double s0 = (0 - double(x[0])) * dsx + (row - double(y[0])) * dsy, t0 = (0 - double(x[0])) * dtx + (row - double(y[0])) * dty;
        double from = 0, to = g.width - 1;
        const auto keep = [&](double at0, double slope) { // at0 + slope x >= 0
            at0 += 1e-4;
            if (slope > 1e-12) from = std::max(from, -at0 / slope);
            else if (slope < -1e-12) to = std::min(to, -at0 / slope);
            else if (at0 < 0) to = -1;
        };
        keep(s0, dsx);
        keep(t0, dtx);
        keep(1 - s0 - t0, -dsx - dtx);
        const int first = int(std::ceil(from)), last = to < 0 ? -1 : int(to);
        if (first <= last) f(row, first, last, float(s0 + first * dsx), float(t0 + first * dtx), float(dsx), float(dtx));
    }
}

int down(float f) { const int i = int(f); return i - (f < float(i)); } // (std::floor is a call without SSE 4.1, and half the painting's time)
bool usable(const SkateTexture& t) { return t.width && t.height && t.rgba.size() == std::size_t(t.width) * t.height * 4; }

__m128 colour_of(const std::uint8_t* p) { // 0..255 each
    int four;
    std::memcpy(&four, p, 4);
    const __m128i zero = _mm_setzero_si128();
    return _mm_cvtepi32_ps(_mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(four), zero), zero));
}
void put_colour(std::uint8_t* p, __m128 c) {
    const __m128i whole = _mm_cvtps_epi32(c);
    const int four = _mm_cvtsi128_si32(_mm_packus_epi16(_mm_packs_epi32(whole, whole), whole)); // (kept within 0..255)
    std::memcpy(p, &four, 4);
}
// A picture ready to be laid on: premultiplied bytes (floats are no faster and take four times the memory).
struct Picture {
    int width = 0, height = 0;
    std::vector<std::uint8_t> texels;
    explicit Picture(const SkateTexture& own) {
        const SkateTexture small = std::max(own.width, own.height) > kSheet ? cas_ink_sheet(own) : SkateTexture{};
        const SkateTexture& t = small.width ? small : own;
        width = int(t.width);
        height = int(t.height);
        texels = t.rgba;
        for (std::size_t i = 0; i < texels.size(); i += 4)
            if (const unsigned a = texels[i + 3]; a != 255)
                for (std::size_t k = 0; k < 3; ++k) texels[i + k] = std::uint8_t((texels[i + k] * a + 127) / 255);
    }
    __m128 at(float x, float y) const { // 0..255, bilinear, in texels; the edge texels repeat
        x = std::clamp(x - .5f, 0.f, float(width - 1));
        y = std::clamp(y - .5f, 0.f, float(height - 1));
        const int ix = std::min(int(x), std::max(0, width - 2)), iy = std::min(int(y), std::max(0, height - 2));
        const float ax = x - float(ix), ay = y - float(iy);
        const auto* row = &texels[(std::size_t(iy) * std::size_t(width) + std::size_t(ix)) * 4];
        const auto* below = row + (height > 1 ? width * 4 : 0);
        const std::size_t next = width > 1 ? 4 : 0;
        const __m128 a = colour_of(row), b = colour_of(row + next), c = colour_of(below), d = colour_of(below + next);
        const __m128 wx = _mm_set1_ps(ax), top = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), wx)), bottom = _mm_add_ps(c, _mm_mul_ps(_mm_sub_ps(d, c), wx));
        return _mm_add_ps(top, _mm_mul_ps(_mm_sub_ps(bottom, top), _mm_set1_ps(ay)));
    }
};
// `t`'s alpha along one row of the chart (a map of the part's at UV0, far coarser than the chart)
void alpha_row(const SkateTexture& t, const Grid& g, int y, std::vector<float>& out) {
    const auto column = [&](int x) { return std::size_t(std::clamp(x, 0, int(t.width) - 1)); };
    const float fy = std::clamp(g.window[1] + (float(y) + .5f) / (g.window[3] * float(g.height)), 0.f, 1.f) * float(t.height) - .5f;
    const int iy = down(fy);
    const auto *above = &t.rgba[std::size_t(std::clamp(iy, 0, int(t.height) - 1)) * t.width * 4], *below = &t.rgba[std::size_t(std::clamp(iy + 1, 0, int(t.height) - 1)) * t.width * 4];
    const float ay = fy - float(iy), step = float(t.width) / (g.window[2] * float(g.width)), start = g.window[0] * float(t.width) + step / 2 - .5f;
    const auto lerped = [&](int x) { const auto c = column(x) * 4 + 3; return (float(above[c]) * (1 - ay) + float(below[c]) * ay) / 255; };
    int at = down(start) - 1;
    float from = 0, to = lerped(at + 1);
    for (int x = 0; x < g.width; ++x) {
        const float fx = start + step * float(x);
        for (const int ix = down(fx); at < ix;) { from = to; to = lerped(++at + 1); }
        out[std::size_t(x)] = from + (to - from) * (fx - float(at));
    }
}

// angle / sin(angle) - 1 from the angle's cosine, to 75 degrees within 0.0005 (its power series in (1 - cos) / 2)
float arc_over_sine(float cosine) {
    const float x = (1 - cosine) / 2;
    float sum = 0;
    for (int n = 8; n > 0; --n) sum = (sum + 1) * x * (2.f * float(n) / float(2 * n + 1));
    return sum;
}
const SkateTexture& picture_of(const CasSurfaceTattoo& t) { return t.sheet ? *t.sheet : t.stamp->decal; }

// Metres past the lids and lashes of the nearer eye, seen from the front (negative on them)
float past_lids(const CasSurface& s, const Vec& p) {
    const auto& e = s.eyes[p[0] > 0 ? 0 : 1];
    if (!(e.side > 0)) return 1;
    const float x = p[0] - e.centre[0], y = p[1] - e.centre[1], r = std::hypot(x / e.side, y / (y > 0 ? e.up : e.down));
    return r > 1e-3f ? std::hypot(x, y) * (1 - 1 / r) : -1.f;
}

// A piece of a triangle small enough for the picture's place on it to be one curve: known at its corners and the middles of its sides.
struct Patch {
    std::array<std::array<float, 2>, 3> uv; // UV0
    std::array<float, 6> u, v;              // on the picture, 0..1: corners 0 1 2, middles 01 12 20
    // at the corners: the skin against the anchor's way and the place's, past_lids, the detour, how much of the ink another finger keeps
    std::array<float, 3> facing, placed, lid, detour, lets;
    // the picture's place at the weights (s, t) of the corners 1 and 2
    struct Curve {
        float c, s, t, ss, st, tt;
        explicit Curve(const std::array<float, 6>& f) : c(f[0]), s(4 * f[3] - 3 * f[0] - f[1]), t(4 * f[5] - 3 * f[0] - f[2]), ss(2 * f[0] + 2 * f[1] - 4 * f[3]),
            st(4 * (f[0] - f[3] + f[4] - f[5])), tt(2 * f[0] + 2 * f[2] - 4 * f[5]) {}
        float at(float x, float y) const { return c + x * (s + ss * x + st * y) + y * (t + tt * y); }
    };
    static float line(const std::array<float, 3>& f, float s, float t) { return f[0] + s * (f[1] - f[0]) + t * (f[2] - f[0]); }
    // how much of the ink is on the skin there: 0 none
    float fade(float s, float t) const {
        const float turned = line(facing, s, t), home = line(placed, s, t), over = line(detour, s, t);
        if (!(turned > kMinCos && home > kPlaceInk && over < 0)) return 0;
        return std::clamp((turned - kMinCos) / (kFullCos - kMinCos), 0.f, 1.f) * std::clamp((home - kPlaceInk) / (kPlaceFull - kPlaceInk), 0.f, 1.f) *
               std::clamp(line(lid, s, t) / kLidFade, 0.f, 1.f) * std::clamp(-over / kDetourFade, 0.f, 1.f) * std::clamp(line(lets, s, t), 0.f, 1.f);
    }
};

// One tattoo on the triangles it reaches.
struct Placed {
    const CasSurfaceTattoo* tattoo = nullptr;
    Vec at{}, normal{}, right{}, up{}, place{};
    float turn_cos = 1, turn_sin = 0;
    OnFinger finger; // the anchor's
    std::vector<Patch> patches;
    std::array<float, 4> box{1e9f, 1e9f, -1e9f, -1e9f}; // the UV0 it inks

    void look(const Vec& way, const Vec& top) { normal = way; right = unit(cross(top, way)); up = cross(way, right); }
    std::array<float, 2> on_picture(const Vec& point, const Vec& n) const {
        const Vec q = sub(point, at);
        float x = dot(q, right), y = dot(q, up);
        const float tx = dot(n, right), ty = dot(n, up), tilt2 = tx * tx + ty * ty;
        if (tilt2 > 1e-8f) {
            // The arc from the anchor along the way the skin has bent: the bend by the normal, and no more than how far the skin has really
            // gone from the tangent plane says (both the same on a round thing; a nose or a brow ridge turns the normal only)
            const float dotted = x * tx + y * ty, out2 = dotted * dotted / tilt2, below = std::max(0.f, dotted > 0 ? -dot(q, normal) : dot(q, normal)), below2 = below * below;
            const float bend_cos = out2 + below2 > 0 ? std::max({dot(n, normal), kMinCos, (out2 - below2) / (out2 + below2)}) : 1.f; // (of twice the angle below / along)
            const float longer = arc_over_sine(bend_cos) * dotted / tilt2;
            x += longer * tx;
            y += longer * ty;
        }
        return {(turn_cos * x + turn_sin * y) / tattoo->width + .5f, .5f - (turn_cos * y - turn_sin * x) / tattoo->height};
    }
    // The triangle cut into patches; those the picture does not come near are left out.
    void lay(const CasSurface& s, std::uint32_t triangle, const Vec& detour) {
        const auto* i = &s.indices[std::size_t(triangle) * 3];
        const auto &skin = skin_of(s), &ways = ways_of(s);
        const Vec &a = skin[i[0]], &b = skin[i[1]], &c = skin[i[2]], &na = ways[i[0]], &nb = ways[i[1]], &nc = ways[i[2]];
        const bool flat = std::min({dot(na, nb), dot(nb, nc), dot(nc, na)}) > .99999f;
        const float longest = std::max({len(sub(b, a)), len(sub(c, b)), len(sub(a, c))});
        const int n = flat && !s.face ? 1 : int(std::clamp(std::ceil(longest / kPatch), 1.f, 32.f)); // (a lid's edge crosses flat skin too)
        std::array<Vec, 3> back{place, place, place};
        Vec lets{1, 1, 1};
        if (!s.finger.empty())
            for (std::size_t k = 0; k < 3; ++k) {
                const auto id = s.weld[i[k]];
                if (!s.finger[id]) continue;
                back[k] = back_of(place, s.finger_way[id], s.on_finger[id]);
                if (s.finger[id] != finger.finger) lets[k] = 1 - finger.weight * std::clamp((s.on_finger[id] - .1f) / .4f, 0.f, 1.f);
            }
        const auto place_at = [&](const Vec& w, float& u, float& v, float& cosine, float& home, float& lid) {
            const Vec p = mix3(a, b, c, w), way = unit(mix3(na, nb, nc, w));
            const auto on = on_picture(p, way);
            u = on[0];
            v = on[1];
            cosine = dot(way, normal);
            home = dot(place, place) > .5f ? dot(way, unit(mix3(back[0], back[1], back[2], w))) : 1.f;
            lid = past_lids(s, p);
        };
        const auto cell = [&](const std::array<Vec, 3>& w) {
            Patch out;
            float unused[3];
            for (std::size_t k = 0; k < 3; ++k) {
                place_at(w[k], out.u[k], out.v[k], out.facing[k], out.placed[k], out.lid[k]);
                out.detour[k] = dot(detour, w[k]);
                out.lets[k] = dot(lets, w[k]);
                place_at(mul(add(w[k], w[(k + 1) % 3]), .5f), out.u[k + 3], out.v[k + 3], unused[0], unused[1], unused[2]);
                for (std::size_t x = 0; x < 2; ++x) out.uv[k][x] = w[k][0] * s.uv[i[0]][x] + w[k][1] * s.uv[i[1]][x] + w[k][2] * s.uv[i[2]][x];
            }
            const auto misses = [](const std::array<float, 6>& f) {
                const auto [low, high] = std::minmax_element(f.begin(), f.end());
                return !(*high > -.02f && *low < 1.02f); // (also a NaN)
            };
            if (!misses(out.u) && !misses(out.v)) patches.push_back(out);
        };
        const auto corner = [&](int x, int y) { return Vec{float(n - x - y) / float(n), float(x) / float(n), float(y) / float(n)}; };
        for (int y = 0; y < n; ++y)
            for (int x = 0; x + y < n; ++x) {
                cell({corner(x, y), corner(x + 1, y), corner(x, y + 1)});
                if (x + y + 1 < n) cell({corner(x + 1, y), corner(x + 1, y + 1), corner(x, y + 1)});
            }
    }
};
// `up` on skin that looks along `from`, on skin that looks along `to`: on a face as far from upright as before (cheeks that turn out with the
// shape, or a mean way other than the point's, would turn a picture that stands straight); a hand's just laid onto it (Placed::look).
Vec up_on(const CasSurface& s, const Vec& up, const Vec& from, const Vec& to) {
    if (!s.face || std::abs(from[1]) > .95f || std::abs(to[1]) > .95f) return up;
    const auto upright = [](const Vec& way) { return unit(sub({0, 1, 0}, mul(way, way[1]))); };
    const Vec was = upright(from), is = upright(to);
    return add(mul(is, dot(up, was)), mul(cross(is, to), dot(up, cross(was, from))));
}
// The same place on the skater's own shape: an anchor (found on the unshaped skin) taken along with the skin under it.
CasSurfaceAnchor on_shape(const CasSurface& s, const CasSurfaceAnchor& a) {
    if (s.shaped.empty()) return a;
    const auto hit = nearest_triangle(s, s.position, s.outward, a.point, unit(a.normal), .5f);
    if (!hit) return a;
    const auto* i = &s.indices[std::size_t(hit->first) * 3];
    const Vec& w = hit->second.weights;
    const auto mixed = [&](const std::vector<Vec>& f) { return mix3(f[i[0]], f[i[1]], f[i[2]], w); };
    const Vec way = unit(add(a.normal, sub(mixed(s.shaped_normal), mixed(s.normal))));
    return {add(a.point, sub(mixed(s.shaped), mixed(s.position))), way, up_on(s, a.up, unit(a.normal), way)};
}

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
        spot({0, 1.690f, .1f}, {0, .34f, .94f}, {0, 1, 0}, .045f, {.065f, .065f, .045f, .04f}),              // Forehead
        spot({.0472f, 1.6017f, .0762f}, {.73f, -.19f, .66f}, {0, 1, 0}, .035f, {.045f, .05f, .045f, .05f}),   // Left Cheek
        spot({-.0472f, 1.6017f, .0762f}, {-.73f, -.19f, .66f}, {0, 1, 0}, .035f, {.05f, .045f, .045f, .05f}),
        spot({.0325f, 1.6262f, .0890f}, {.30f, .13f, .945f}, {0, 1, 0}, .02f, {.03f, .045f, .005f, .045f}),    // Under Left Eye
        spot({-.0325f, 1.6262f, .0890f}, {-.30f, .13f, .945f}, {0, 1, 0}, .02f, {.045f, .03f, .005f, .045f}),
    };
    return spots;
}
std::span<const CasInkSpot> hand_spots() {
    // Up is towards the wrist: upright for whoever looks at a hand that hangs at the side (Edit Skater's pose) or a fist held out, and
    // the way the game's own arm tattoos stand (their top is towards the shoulder). Limits: the thumb's side, the little finger's side, the
    // sleeve's edge and the middle of a finger's back.
    static constexpr CasInkSpot spots[] = {
        spot({.5625f, 1.033f, .108f}, {.53f, .83f, -.17f}, {-.82f, .45f, -.36f}, .05f, {.055f, .036f, .048f, .075f}), // Left Hand
        spot({-.5625f, 1.033f, .108f}, {-.53f, .83f, -.17f}, {.82f, .45f, -.36f}, .05f, {.036f, .055f, .048f, .075f}),
        spot({.5901f, 1.0172f, .1181f}, {.73f, .665f, -.147f}, {-.65f, .625f, -.42f}, .05f, {.042f, .042f, .042f, .045f}), // Left Knuckles
        spot({-.5901f, 1.0172f, .1181f}, {-.73f, .665f, -.147f}, {.65f, .625f, -.42f}, .05f, {.042f, .042f, .042f, .045f}),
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

static void find_eyes(CasSurface& s) { // each eye's opening as seen from the front, and the lids and lashes round it
    const auto& skin = skin_of(s);
    for (std::size_t k = 0; k < 2; ++k) {
        s.eyes[k] = {};
        if (s.openings[k].empty()) continue;
        std::array<float, 4> box{1e9f, 1e9f, -1e9f, -1e9f};
        for (const auto id : s.openings[k]) {
            const Vec& p = skin[s.vertex[id]];
            box = {std::min(box[0], p[0]), std::min(box[1], p[1]), std::max(box[2], p[0]), std::max(box[3], p[1])};
        }
        const float half = (box[3] - box[1]) / 2;
        s.eyes[k] = {{(box[0] + box[2]) / 2, (box[1] + box[3]) / 2}, (box[2] - box[0]) / 2 + kLidSide, half + kLidUp, half + kLidDown};
    }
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
        for (const auto& e : lids) for (const auto id : e) s.openings[s.position[s.vertex[id]][0] > 0 ? 0 : 1].push_back(id);
        find_eyes(s);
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

// The fingers by the part's skeleton: the joints Left / RightHand <finger> 1 .. 3 (all three games' names), each pointing at the next
static void find_fingers(CasSurface& s, const SkaterModel& model) {
    if (!model.skin || model.skin->joints.size() != s.position.size() || model.skin->weights.size() != s.position.size() ||
        model.skin->inverse_bind.size() != model.skin->joint_names.size()) return;
    const auto& skin = *model.skin;
    struct Bone { std::uint8_t finger = 0; Vec at{}, way{}; };
    std::vector<Bone> bones(skin.joint_names.size());
    std::array<std::array<int, 3>, 10> chain;
    for (auto& c : chain) c.fill(-1);
    for (std::size_t j = 0; j < bones.size(); ++j) {
        std::string name = skin.joint_names[j];
        for (auto& c : name) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        static constexpr std::array<const char*, 5> fingers{"handthumb", "handindex", "handmiddle", "handring", "handpinky"};
        for (std::size_t f = 0; f < fingers.size(); ++f)
            for (const std::size_t right : {0u, 1u})
                for (char part = '1'; part <= '3'; ++part)
                    if (name == std::string(right ? "right" : "left") + fingers[f] + part) {
                        const auto& m = skin.inverse_bind[j];
                        bones[j].finger = std::uint8_t(right * 5 + f + 1);
                        for (std::size_t k = 0; k < 3; ++k) bones[j].at[k] = -(m[4 * k] * m[12] + m[4 * k + 1] * m[13] + m[4 * k + 2] * m[14]);
                        chain[right * 5 + f][std::size_t(part - '1')] = int(j);
                    }
    }
    bool any = false;
    for (std::size_t f = 0; f < chain.size(); ++f)
        if (const auto& c = chain[f]; c[0] >= 0 && c[1] >= 0)
            s.knuckles[f] = {bones[std::size_t(c[0])].at, unit(sub(bones[std::size_t(c[1])].at, bones[std::size_t(c[0])].at))};
    for (const auto& c : chain)
        for (std::size_t k = 0; k < 2; ++k)
            if (c[k] >= 0 && c[k + 1] >= 0) {
                auto &here = bones[std::size_t(c[k])], &next = bones[std::size_t(c[k + 1])];
                here.way = next.way = unit(sub(next.at, here.at));
                any |= dot(here.way, here.way) > .5f;
            }
    if (!any) return;
    s.finger.assign(s.vertex.size(), 0);
    s.on_finger.assign(s.vertex.size(), 0);
    s.finger_way.assign(s.vertex.size(), {});
    for (std::size_t id = 0; id < s.vertex.size(); ++id) {
        const auto v = s.vertex[id];
        std::array<float, 11> weight{};
        for (std::size_t k = 0; k < 4; ++k) if (skin.joints[v][k] < bones.size()) weight[bones[skin.joints[v][k]].finger] += skin.weights[v][k];
        const auto most = std::size_t(std::max_element(weight.begin() + 1, weight.end()) - weight.begin());
        if (!(weight[most] > 0)) continue;
        Vec way{};
        for (std::size_t k = 0; k < 4; ++k)
            if (skin.joints[v][k] < bones.size() && bones[skin.joints[v][k]].finger == most) way = add(way, mul(bones[skin.joints[v][k]].way, skin.weights[v][k]));
        if (way = unit(way); !(dot(way, way) > .5f)) continue;
        s.finger[id] = std::uint8_t(most);
        s.on_finger[id] = std::min(weight[most], 1.f);
        s.finger_way[id] = way;
    }
}

std::shared_ptr<const CasSurface> cas_ink_surface(const CasPartGeometry& g) {
    try {
        auto s = std::make_shared<CasSurface>(cas_surface(g.model.vertices, g.model.indices, g.model.native_frames, g.slot == "Rostral"));
        if (!s->face) find_fingers(*s, g.model);
        if (!s->indices.empty()) return s;
    } catch (const std::invalid_argument&) {}
    return nullptr;
}

std::shared_ptr<const CasSurface> cas_ink_surface(const std::shared_ptr<const CasSurface>& unshaped, const CasPartGeometry& g, const CasMorphValues& shape) {
    if (!unshaped || unshaped->position.size() != g.model.vertices.size()) return unshaped;
    std::vector<Vec> moved; // as compose_cas_skater moves them
    for (const auto& m : g.morphs)
        if (const float w = cas_morph_weight(m.name, shape); w != 0 && std::isfinite(w) && m.position.size() == unshaped->position.size()) {
            if (moved.empty()) moved = unshaped->position;
            for (std::size_t v = 0; v < moved.size(); ++v) moved[v] = add(moved[v], mul(m.position[v], w));
        }
    if (moved.empty()) return unshaped;
    auto s = std::make_shared<CasSurface>(*unshaped);
    // The authored normals turned as the triangles round each position have turned
    const auto facets = [&](const std::vector<Vec>& skin) {
        std::vector<Vec> sum(s->vertex.size());
        for (std::size_t t = 0; t < s->indices.size(); t += 3) {
            const auto* i = &s->indices[t];
            const Vec n = cross(sub(skin[i[1]], skin[i[0]]), sub(skin[i[2]], skin[i[0]]));
            for (std::size_t k = 0; k < 3; ++k) sum[s->weld[i[k]]] = add(sum[s->weld[i[k]]], n);
        }
        return sum;
    };
    const auto before = facets(s->position), after = facets(moved);
    s->shaped_normal = s->normal;
    for (std::size_t v = 0; v < moved.size(); ++v) {
        const Vec from = unit(before[s->weld[v]]), to = unit(after[s->weld[v]]), axis = cross(from, to), &n = s->normal[v];
        const float c = dot(from, to);
        if (c > -.9f && dot(from, from) > .5f && dot(to, to) > .5f) s->shaped_normal[v] = unit(add(add(mul(n, c), cross(axis, n)), mul(axis, dot(axis, n) / (1 + c))));
    }
    for (std::size_t t = 0; t < s->indices.size(); t += 3)
        for (std::size_t k = 0; k < 3; ++k) s->longest = std::max(s->longest, len(sub(moved[s->indices[t + k]], moved[s->indices[t + (k + 1) % 3]])));
    s->shaped = std::move(moved);
    find_eyes(*s);
    return s;
}

std::optional<CasSurfaceAnchor> cas_surface_snap(const CasSurface& s, const std::array<float, 3>& point, const std::array<float, 3>& normal,
                                                 const std::array<float, 3>& up) {
    const auto hit = nearest_triangle(s, s.position, s.outward, point, unit(normal), kMinCos);
    if (!hit) return std::nullopt;
    return anchor_at(s, hit->first, hit->second.weights, up);
}

CasSurfaceAnchor cas_surface_move(const CasSurface& s, const CasSurfaceAnchor& anchor, float dx, float dy, const std::array<float, 3>& place) {
    const Vec home = unit(place);
    const auto strays = [&](const CasSurfaceAnchor& a) { return dot(home, home) > .5f && dot(a.normal, home) < kPlaceWalk; };
    const auto hit = nearest_triangle(s, s.position, s.outward, anchor.point, unit(anchor.normal), .5f);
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
        // Past the knuckles it goes over to the nearest finger's line, and on the finger to the middle of its back, turning along it: straight on
        // the way down the hand's middle runs into the gap between two
        OnFinger on;
        Vec goal = target, turned = at.up;
        if (!s.finger.empty() && dot(home, home) > .5f) {
            on = on_finger(s, triangle, nearest_on(s, s.position, triangle, at.point).weights);
            const float share = std::clamp((on.weight - .5f) / .4f, 0.f, 1.f), pull = .35f * step / .003f;
            if (share < 1) {
                float nearest = .015f, aside = 0, past = 0;
                Vec side{};
                for (std::size_t f = 0; f < 10; ++f) {
                    const auto& [joint, way] = s.knuckles[f];
                    if (f % 5 == 0 || dot(way, way) < .5f) continue; // (not the thumb)
                    const Vec q = sub(at.point, joint), across = unit(cross(way, back_of(home, way, 1)));
                    if (const float off = dot(q, across); std::abs(off) < nearest && len(q) < .04f) {
                        nearest = std::abs(off);
                        aside = off;
                        side = across;
                        past = dot(q, way);
                    }
                }
                goal = add(goal, mul(side, -pull * (1 - share) * std::clamp((past + .004f) / .01f, 0.f, 1.f) * aside));
            }
            if (share > 0) {
                const Vec back = back_of(home, on.way, 1);
                const float round = std::atan2(dot(cross(back, at.normal), on.way), dot(back, at.normal)); // from the back's middle, about the finger
                goal = add(goal, mul(unit(cross(on.way, at.normal)), -pull * share * round * .008f)); // (a finger is about 8 mm thick to its middle)
                turned = unit(add(at.up, mul(sub(mul(on.way, dot(at.up, on.way) < 0 ? -1.f : 1.f), at.up), std::min(1.f, pull * share))));
            }
        }
        // only skin joined to where it is now and as near as the step: never a neighbouring finger or the far side
        std::uint32_t best = triangle;
        Near near = nearest_on(s, s.position, triangle, goal);
        for (const auto t : reach_surface(s, s.position, s.normal, triangle, goal, at.normal, .5f, step + len(sub(goal, at.point)) + .001f).triangles)
            if (const Near n = nearest_on(s, s.position, t, goal); n.distance < near.distance) { best = t; near = n; }
        const auto next = anchor_at(s, best, near.weights, turned);
        if (on.weight > 0 ? dot(next.normal, back_of(home, on.way, on.weight)) < kPlaceWalk : strays(next)) break;
        at = next;
        triangle = best;
    }
    if (s.face) // not off the neck's edge: an eye's gap is under 1 cm to its rim
        if (const auto skin = nearest_triangle(s, s.position, s.outward, at.point, at.normal, .5f); skin && skin->second.distance > .01f)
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
    double fine_u = 0, fine_v = 0, sharpest = kCoarsest; // texels a UV unit needs, the tattoo's that needs most
    std::array<float, 4> box{1e9f, 1e9f, -1e9f, -1e9f};
    const auto &skin = skin_of(s), &ways = ways_of(s);
    for (const auto& t : tattoos) {
        if (!t.stamp || !usable(picture_of(t)) || !(t.width > 1e-4f && t.width < 2) || !(t.height > 1e-4f && t.height < 2) || !std::isfinite(t.rotation)) continue;
        const auto anchor = on_shape(s, t.anchor);
        Placed p;
        if (!s.finger.empty()) // (a finger past half its weight is the tattoo's; a knuckle, where the hand's back begins to be one, is not)
            if (const auto on = nearest_triangle(s, s.position, s.outward, t.anchor.point, unit(t.anchor.normal), .5f)) {
                p.finger = on_finger(s, on->first, on->second.weights);
                p.finger.weight = std::clamp((p.finger.weight - .6f) / .1f, 0.f, 1.f); // (a short way, or the others stand there half faded)
            }
        p.tattoo = &t;
        p.at = anchor.point;
        p.turn_cos = std::cos(t.rotation);
        p.turn_sin = std::sin(t.rotation);
        p.place = unit(t.place);
        p.look(unit(anchor.normal), anchor.up);
        const float reach = std::hypot(t.width, t.height) / 2 + .004f;
        const auto seed = nearest_triangle(s, skin, ways, p.at, p.normal, kMinCos);
        if (!seed || !(seed->second.distance <= .02f) || len(p.right) == 0) continue;
        const auto reached = [&](float far_off) {
            if (!s.face) return reach_surface(s, skin, ways, seed->first, p.at, p.normal, kMinCos, far_off);
            Reached all;
            for (std::uint32_t f = 0; f < s.indices.size() / 3; ++f)
                if (facing(s, ways, f, p.normal, kMinCos) && nearest_on(s, skin, f, p.at).distance <= far_off) all.triangles.push_back(f);
            return all;
        };
        // The way the picture looks is the mean of the skin's under it, not the one point's: a brow or a knuckle would lean it
        const float round = std::max(t.width, t.height) / 2;
        Vec mean{};
        for (const auto triangle : reached(round).triangles) {
            const auto* i = &s.indices[std::size_t(triangle) * 3];
            const Vec &a = skin[i[0]], &b = skin[i[1]], &c = skin[i[2]];
            const int n = int(std::clamp(std::ceil(std::max({len(sub(b, a)), len(sub(c, b)), len(sub(a, c))}) / (round / 6)), 1.f, 32.f));
            float area = len(cross(sub(b, a), sub(c, a))) / float(n * n);
            if (p.finger.weight > 0) // (another finger's skin has no say)
                for (std::size_t k = 0; k < 3; ++k) if (const auto id = s.weld[i[k]]; s.finger[id] && s.finger[id] != p.finger.finger) area *= 1 - p.finger.weight * s.on_finger[id];
            for (int y = 0; y < n; ++y)
                for (int x = 0; x + y < n; ++x) {
                    const Vec w{1 - (float(x + y) + .667f) / float(n), (float(x) + .333f) / float(n), (float(y) + .333f) / float(n)}, d = sub(mix3(a, b, c, w), p.at);
                    if (const float near = 1 - dot(d, d) / (round * round); near > 0) mean = add(mean, mul(mix3(ways[i[0]], ways[i[1]], ways[i[2]], w), near * area));
                }
        }
        if (const Vec way = unit(mean); dot(way, p.normal) > .5f) p.look(way, up_on(s, anchor.up, p.normal, way));

        const Reached all = reached(reach);
        double inked = 0, metres_u = 0, metres_v = 0; // the inked skin, and its metres a UV unit times it
        for (const auto triangle : all.triangles) {
            const auto* v = &s.indices[std::size_t(triangle) * 3];
            Vec detour{-1, -1, -1};
            if (!s.face) for (std::size_t k = 0; k < 3; ++k) detour[k] = all.along[s.weld[v[k]]] - (t.max_detour * len(sub(skin[v[k]], p.at)) + .004f);
            const Vec e1 = sub(skin[v[1]], skin[v[0]]), e2 = sub(skin[v[2]], skin[v[0]]);
            const auto &a = s.uv[v[0]], &b = s.uv[v[1]], &c = s.uv[v[2]];
            const float u1 = b[0] - a[0], v1 = b[1] - a[1], u2 = c[0] - a[0], v2 = c[1] - a[1], det = u1 * v2 - u2 * v1;
            if (!(std::abs(det) > 1e-12f)) continue; // no UVs here
            const std::size_t from = p.patches.size();
            p.lay(s, triangle, detour);
            // Where on UV0 the ink falls, by a point each millimetre
            const float side = std::max({len(e1), len(e2), len(sub(e1, e2))});
            for (std::size_t k = from; k < p.patches.size(); ++k) {
                const auto& patch = p.patches[k];
                const Patch::Curve on_u(patch.u), on_v(patch.v);
                const auto &pa = patch.uv[0], &pb = patch.uv[1], &pc = patch.uv[2];
                const float size = std::abs((pb[0] - pa[0]) * (pc[1] - pa[1]) - (pc[0] - pa[0]) * (pb[1] - pa[1])) / std::abs(det); // of the triangle's
                const int n = int(std::clamp(std::ceil(side * std::sqrt(size) / .001f), 1.f, 256.f));
                const float pad_u = std::max({std::abs(pb[0] - pa[0]), std::abs(pc[0] - pa[0]), std::abs(pb[0] - pc[0])}) / float(n);
                const float pad_v = std::max({std::abs(pb[1] - pa[1]), std::abs(pc[1] - pa[1]), std::abs(pb[1] - pc[1])}) / float(n);
                int hits = 0;
                for (int y = 0; y <= n; ++y)
                    for (int x = 0; x + y <= n; ++x) {
                        const float q = float(x) / float(n), r = float(y) / float(n), pu = on_u.at(q, r), pv = on_v.at(q, r);
                        if (!(pu >= 0 && pu <= 1 && pv >= 0 && pv <= 1) || !(patch.fade(q, r) > 0)) continue;
                        const float at_u = pa[0] + q * (pb[0] - pa[0]) + r * (pc[0] - pa[0]), at_v = pa[1] + q * (pb[1] - pa[1]) + r * (pc[1] - pa[1]);
                        p.box = {std::min(p.box[0], at_u - pad_u), std::min(p.box[1], at_v - pad_v), std::max(p.box[2], at_u + pad_u), std::max(p.box[3], at_v + pad_v)};
                        ++hits;
                    }
                const double area = double(len(cross(e1, e2))) * size * hits / ((n + 1) * (n + 2));
                inked += area;
                metres_u += area * len(mul(sub(mul(e1, v2), mul(e2, v1)), 1 / det)); // (the mean, not its square: a few stretched triangles between the fingers would make the chart huge)
                metres_v += area * len(mul(sub(mul(e2, u1), mul(e1, u2)), 1 / det));
            }
        }
        if (p.box[0] > p.box[2] || !(inked > 0)) continue;
        const auto& picture = picture_of(t);
        const float shrunk = float(std::max(1u, (std::max(picture.width, picture.height) + kSheet - 1) / kSheet)); // (cas_ink_sheet's)
        const double needs = std::clamp(kSharper * std::max(float(picture.width) / t.width, float(picture.height) / t.height) / shrunk, kCoarsest, kFinest);
        sharpest = std::max(sharpest, needs);
        fine_u = std::max(fine_u, needs * metres_u / inked);
        fine_v = std::max(fine_v, needs * metres_v / inked);
        box = {std::min(box[0], p.box[0]), std::min(box[1], p.box[1]), std::max(box[2], p.box[2]), std::max(box[3], p.box[3])};
        pictures |= t.stamp->local_png;
        placed.push_back(std::move(p));
    }
    if (placed.empty()) return out;

    Grid grid;
    const int gutter = kGutter + int(kGutter * (sharpest - kCoarsest) / (kFinest - kCoarsest)), margin = gutter + kClear;
    const double wide = std::max(double(box[2]) - box[0], 1e-5) * fine_u + 2 * margin, high = std::max(double(box[3]) - box[1], 1e-5) * fine_v + 2 * margin;
    const double fits = std::min({1., std::sqrt(kMostTexels / (wide * high)), kLargest / wide, kLargest / high});
    const auto axis = [&](int k, double texels) { // the window along u (0) or v (1): its size in texels
        const float from = box[std::size_t(k)], span = std::max(box[std::size_t(k) + 2] - from, 1e-5f);
        const int size = std::clamp(int(texels * fits) & ~3, 2 * margin + 4, kLargest);
        const float texel = span / float(size - 2 * margin);
        grid.window[std::size_t(k)] = from - float(margin) * texel;
        grid.window[std::size_t(k) + 2] = 1 / (texel * float(size));
        return size;
    };
    grid.width = axis(0, wide + 3);
    grid.height = axis(1, high + 3);
    const auto blank = [&](SkateTexture& t, const char* name, std::uint8_t fill) {
        t.name = name;
        t.width = std::uint32_t(grid.width);
        t.height = std::uint32_t(grid.height);
        t.rgba.assign(grid.texels() * 4, fill);
    };
    out.window = grid.window;
    blank(out.ink, "skin_ink", 255);
    if (pictures) blank(out.colour, "skin_ink_colour", 0);

    std::vector<std::uint8_t> painted(grid.texels(), 0); // the tattoo that last inked a texel: once each, though triangles share edges
    std::vector<std::pair<const SkateTexture*, Picture>> ready;
    std::uint8_t number = 0;
    for (const auto& p : placed) {
        number = std::uint8_t(number % 255 + 1);
        const auto& sheet = picture_of(*p.tattoo);
        auto found = std::find_if(ready.begin(), ready.end(), [&](const auto& r) { return r.first == &sheet; });
        if (found == ready.end()) found = ready.insert(ready.end(), {&sheet, Picture(sheet)});
        const Picture& picture = found->second;
        const float w = float(picture.width), h = float(picture.height);
        const bool own = p.tattoo->stamp->local_png;
        for (const auto& patch : p.patches) {
            const Patch::Curve on_u(patch.u), on_v(patch.v);
            const std::array<float, 3> x{grid.x(patch.uv[0][0]), grid.x(patch.uv[1][0]), grid.x(patch.uv[2][0])}, y{grid.y(patch.uv[0][1]), grid.y(patch.uv[1][1]), grid.y(patch.uv[2][1])};
            const bool whole = patch.fade(0, 0) == 1 && patch.fade(1, 0) == 1 && patch.fade(0, 1) == 1;
            // One chart texel on the picture is a leaning piece of it (in its texels): taps spread over that piece, a texel apart or closer
            const float det = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
            if (!(std::abs(det) > 1e-6f)) continue;
            const auto slope = [&](const std::array<float, 6>& f, float scale) {
                const float a = (f[1] - f[0]) * scale, b = (f[2] - f[0]) * scale;
                return std::array<float, 2>{(a * (y[2] - y[0]) - b * (y[1] - y[0])) / det, (b * (x[1] - x[0]) - a * (x[2] - x[0])) / det};
            };
            const auto du = slope(patch.u, w), dv = slope(patch.v, h);
            const auto taps = [](float a, float b) { return std::clamp(int(std::hypot(a, b) + .75f), 1, 8); };
            const int nx = taps(du[0], dv[0]), ny = taps(du[1], dv[1]);
            std::array<std::array<float, 2>, 64> tap;
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i) {
                    const float a = (float(i) + .5f) / float(nx) - .5f, b = (float(j) + .5f) / float(ny) - .5f;
                    tap[std::size_t(j * nx + i)] = {a * du[0] + b * du[1], a * dv[0] + b * dv[1]};
                }
            const float share = 1.f / (255.f * float(nx * ny));
            const __m128 one = _mm_set1_ps(1), full = _mm_set1_ps(255), opaque = _mm_castsi128_ps(_mm_set_epi32(-1, 0, 0, 0)); // (the lane alpha is in)
            rows(grid, x, y, [&](int row, int first, int last, float q, float r, float dq, float dr) {
                std::size_t at = std::size_t(row) * std::size_t(grid.width) + std::size_t(first);
                for (int px = first; px <= last; ++px, ++at, q += dq, r += dr) {
                    if (painted[at] == number) continue;
                    const float pu = on_u.at(q, r), pv = on_v.at(q, r);
                    if (!(pu >= 0 && pu <= 1 && pv >= 0 && pv <= 1)) continue;
                    const float fade = whole ? 1.f : patch.fade(q, r);
                    if (fade <= 0) continue;
                    painted[at] = number;
                    __m128 c = _mm_setzero_ps(); // the picture here, premultiplied
                    for (int k = 0; k < nx * ny; ++k) c = _mm_add_ps(c, picture.at(pu * w + tap[std::size_t(k)][0], pv * h + tap[std::size_t(k)][1]));
                    c = _mm_mul_ps(c, _mm_set1_ps(share * fade));
                    const __m128 solid = _mm_shuffle_ps(c, c, _MM_SHUFFLE(3, 3, 3, 3)), clear = _mm_sub_ps(one, solid);
                    if (!(_mm_cvtss_f32(solid) > 0)) continue;
                    auto* ink = &out.ink.rgba[at * 4];
                    const __m128 lets = _mm_or_ps(_mm_andnot_ps(opaque, _mm_add_ps(clear, c)), _mm_and_ps(opaque, one));
                    put_colour(ink, _mm_mul_ps(colour_of(ink), lets)); // x lerp(1, rgb, a)
                    if (!own) continue;
                    auto* o = &out.colour.rgba[at * 4]; // over, straight alpha
                    const __m128 was = _mm_div_ps(colour_of(o), full), under = _mm_mul_ps(_mm_shuffle_ps(was, was, _MM_SHUFFLE(3, 3, 3, 3)), clear), alpha = _mm_add_ps(solid, under);
                    const __m128 mixed = _mm_div_ps(_mm_add_ps(c, _mm_mul_ps(was, under)), alpha);
                    put_colour(o, _mm_mul_ps(_mm_or_ps(_mm_andnot_ps(opaque, mixed), _mm_and_ps(opaque, alpha)), full));
                }
            });
        }
    }
    // Hair over the ink: what the diffuse has painted into it is multiplied by the ink, the live overlay is drawn over it by the program,
    // and both would be coloured by the picture's colours, which come after it.
    const auto* hair = painted_hair && usable(*painted_hair) ? painted_hair : nullptr;
    const auto* over = pictures && overlay && usable(*overlay) ? overlay : nullptr;
    if (hair || over) {
        std::vector<float> hairs(std::size_t(grid.width), 0.f), overs(std::size_t(grid.width), 0.f);
        for (int y = 0; y < grid.height; ++y) {
            const auto* row = &painted[std::size_t(y) * std::size_t(grid.width)];
            if (std::none_of(row, row + grid.width, [](auto n) { return n != 0; })) continue;
            if (hair) alpha_row(*hair, grid, y, hairs);
            if (over) alpha_row(*over, grid, y, overs);
            for (std::size_t x = 0; x < std::size_t(grid.width); ++x) {
                if (!row[x] || (hairs[x] <= 0 && overs[x] <= 0)) continue;
                const std::size_t at = (std::size_t(y) * std::size_t(grid.width) + x) * 4;
                const float bare = 1 - hairs[x];
                for (std::size_t i = 0; i < 3; ++i) out.ink.rgba[at + i] = byte(1 - (1 - float(out.ink.rgba[at + i]) / 255) * bare);
                if (pictures) out.colour.rgba[at + 3] = byte(float(out.colour.rgba[at + 3]) / 255 * bare * (1 - overs[x]));
            }
        }
    }

    // The gutter: texels past an island's edge copy the inked one beside them (mips and filtering).
    std::vector<std::uint8_t> covered(grid.texels(), 0);
    const float pad_u = float(margin) / (grid.window[2] * float(grid.width)), pad_v = float(margin) / (grid.window[3] * float(grid.height));
    for (std::uint32_t t = 0; t < s.indices.size() / 3; ++t) {
        const auto* i = &s.indices[std::size_t(t) * 3];
        const auto &a = s.uv[i[0]], &b = s.uv[i[1]], &c = s.uv[i[2]];
        const auto [u0, u1] = std::minmax({a[0], b[0], c[0]});
        const auto [v0, v1] = std::minmax({a[1], b[1], c[1]});
        if (std::any_of(placed.begin(), placed.end(), [&](const Placed& p) { return u1 > p.box[0] - pad_u && v1 > p.box[1] - pad_v && u0 < p.box[2] + pad_u && v0 < p.box[3] + pad_v; }))
            rows(grid, {grid.x(a[0]), grid.x(b[0]), grid.x(c[0])}, {grid.y(a[1]), grid.y(b[1]), grid.y(c[1])}, [&](int row, int first, int last, float, float, float, float) {
                std::memset(&covered[std::size_t(row) * std::size_t(grid.width) + std::size_t(first)], 1, std::size_t(last - first + 1));
            });
    }
    const auto across = std::size_t(grid.width);
    std::vector<std::size_t> front, next;
    for (int y = 1; y + 1 < grid.height; ++y) // (the outermost texels are clear)
        for (std::size_t at = std::size_t(y) * across + 1, end = at + across - 2; at < end; ++at)
            if (painted[at] && !(covered[at - 1] & covered[at + 1] & covered[at - across] & covered[at + across])) front.push_back(at);
    constexpr int step[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}}; // straight ones first
    for (int pass = 0; pass < gutter; ++pass, front.swap(next)) {
        next.clear();
        for (const auto& [dx, dy] : step)
            for (const auto at : front) {
                const int x = int(at % across) + dx, y = int(at / across) + dy;
                if (x < 0 || y < 0 || x >= grid.width || y >= grid.height) continue;
                const std::size_t to = std::size_t(y) * across + std::size_t(x);
                if (covered[to]) continue;
                covered[to] = 1;
                std::memcpy(&out.ink.rgba[to * 4], &out.ink.rgba[at * 4], 4);
                if (pictures) std::memcpy(&out.colour.rgba[to * 4], &out.colour.rgba[at * 4], 4);
                next.push_back(to);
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
