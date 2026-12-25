// SPDX-License-Identifier: GPL-3.0-only
// ==== face / hand tattoos ==== (cas_surface_tattoo.hpp) skate3_cas_surface_tattoo_tests [game data]:
//  1. synthetic meshes: the picture is a gradient (red = its column, green = its row), so every painted texel says which picture point
//     landed on it; that is compared with the point the exact surface under the texel should get. The window, the places' limits on a
//     hand-like tube, the skin round an eye, hair over the ink, damaged input, the bank words.
//  2. with the game data: every place on the game's own heads and arms (the snap, the limits, never the palm), and a real part's maps with
//     and without ink.
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cas_surface_tattoo.hpp"
#include "skate3/assets/skater_model.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <limits>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace skate3::assets;
using Vec = std::array<float, 3>;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += ok ? 0 : 1;
}
std::string num(float f) { char b[32]; std::snprintf(b, sizeof b, "%.2f", f); return b; }
constexpr float pi = 3.14159265f;
float dot(const Vec& a, const Vec& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec cross(const Vec& a, const Vec& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
Vec along(const Vec& a, float s, const Vec& d) { return {a[0] + s * d[0], a[1] + s * d[1], a[2] + s * d[2]}; }
Vec unit(const Vec& a) { const float l = std::sqrt(dot(a, a)); return {a[0] / l, a[1] / l, a[2] / l}; }
float apart(const Vec& a, const Vec& b) { const Vec d = along(a, -1, b); return std::sqrt(dot(d, d)); }

struct Point { Vec p, n; };
// a grid over s, t in 0..1 of a surface, its diffuse UV (u, v) = (m0 + m1 s + m2 t, m3 + m4 s + m5 t)
struct Patch {
    std::function<Point(float, float)> surface;
    std::array<float, 6> uv;
    int nu = 32, nv = 32;
};
struct Mesh {
    std::vector<SkateVertex> v;
    std::vector<std::uint32_t> i;
    void add(const Patch& p, const std::function<bool(float, float)>& hole = {}) { // hole(s, t): no cell here
        const auto base = std::uint32_t(v.size());
        for (int y = 0; y <= p.nv; ++y)
            for (int x = 0; x <= p.nu; ++x) {
                const float s = float(x) / float(p.nu), t = float(y) / float(p.nv);
                const Point q = p.surface(s, t);
                SkateVertex out{};
                for (std::size_t k = 0; k < 3; ++k) { out.position[k] = q.p[k]; out.normal[k] = q.n[k]; }
                out.uv[0] = p.uv[0] + p.uv[1] * s + p.uv[2] * t;
                out.uv[1] = p.uv[3] + p.uv[4] * s + p.uv[5] * t;
                v.push_back(out);
            }
        for (int y = 0; y < p.nv; ++y)
            for (int x = 0; x < p.nu; ++x) {
                if (hole && hole((float(x) + .5f) / float(p.nu), (float(y) + .5f) / float(p.nv))) continue;
                const auto a = base + std::uint32_t(y * (p.nu + 1) + x), b = a + 1, c = a + std::uint32_t(p.nu) + 1, d = c + 1;
                i.insert(i.end(), {a, b, d, a, d, c});
            }
    }
    CasSurface surface(bool face = false) const { return cas_surface(v, i, false, face); }
};

SkateTexture picture(std::uint32_t w, std::uint32_t h, const std::function<std::array<std::uint8_t, 4>(std::uint32_t, std::uint32_t)>& f) {
    SkateTexture t;
    t.width = w;
    t.height = h;
    for (std::uint32_t y = 0; y < h; ++y)
        for (std::uint32_t x = 0; x < w; ++x) { const auto c = f(x, y); t.rgba.insert(t.rgba.end(), c.begin(), c.end()); }
    return t;
}
const CasStamp& gradient() {
    static const CasStamp stamp{picture(256, 256, [](auto x, auto y) { return std::array<std::uint8_t, 4>{std::uint8_t(x), std::uint8_t(y), 0, 255}; }), {}, 0, true};
    return stamp;
}
const CasStamp& black() { // a sheet of the game's: ink only
    static const CasStamp stamp{picture(256, 128, [](auto, auto) { return std::array<std::uint8_t, 4>{0, 0, 0, 255}; }), {}, 0, false};
    return stamp;
}
CasSurfaceTattoo tattoo(Vec point, Vec normal, float w, float h, float rotation = 0) { return {&gradient(), {point, normal, {0, 1, 0}}, w, h, rotation}; }
CasSkinInk ink(const CasStamp& stamp, int zone, int location, std::array<float, 4> placement) {
    CasSkinInk k{stamp, location, {}};
    k.stamp.zone = zone;
    k.stamp.placement = placement;
    return k;
}

// f(u, v, ink texel, colour texel or null) over a chart's texels
void each(const CasInkChart& c, const std::function<void(float, float, const std::uint8_t*, const std::uint8_t*)>& f) {
    for (std::uint32_t y = 0; y < c.ink.height; ++y)
        for (std::uint32_t x = 0; x < c.ink.width; ++x) {
            const std::size_t at = (std::size_t(y) * c.ink.width + x) * 4;
            f(c.window[0] + (float(x) + .5f) / float(c.ink.width) / c.window[2], c.window[1] + (float(y) + .5f) / float(c.ink.height) / c.window[3], &c.ink.rgba[at],
              c.colour.width ? &c.colour.rgba[at] : nullptr);
        }
}
struct Stats { int painted = 0, missed = 0; float max_mm = 0; };
// Over one patch's texels: how many are painted, how far (mm) the picture point on them is from `truth`, and how many well inside the
// picture (and facing within 60 degrees) are bare, or would be: those outside the window
Stats measure(const CasInkChart& chart, const Patch& patch, const CasSurfaceTattoo& t, const std::function<std::array<float, 2>(const Point&)>& truth) {
    Stats out;
    const auto& m = patch.uv;
    const float det = m[1] * m[5] - m[2] * m[4], rc = std::cos(t.rotation), rs = std::sin(t.rotation);
    const auto expected = [&](const Point& p) {
        const auto e = truth(p);
        return std::array<float, 2>{(rc * e[0] + rs * e[1]) / t.width + .5f, .5f - (rc * e[1] - rs * e[0]) / t.height};
    };
    const auto inside = [&](const Point& p, const std::array<float, 2>& e) {
        return e[0] > .03f && e[0] < .97f && e[1] > .03f && e[1] < .97f && dot(p.n, unit(t.anchor.normal)) > .5f;
    };
    each(chart, [&](float u, float v, const std::uint8_t*, const std::uint8_t* c) {
        const float s = (m[5] * (u - m[0]) - m[2] * (v - m[3])) / det, q = (m[1] * (v - m[3]) - m[4] * (u - m[0])) / det;
        if (s < .002f || s > .998f || q < .002f || q > .998f) return;
        const Point p = patch.surface(s, q);
        const auto e = expected(p);
        if (c[3] != 255) { out.missed += inside(p, e); return; }
        ++out.painted;
        if (!inside(p, e)) return;
        out.max_mm = std::max(out.max_mm, 1000 * std::hypot(((float(c[0]) + .5f) / 256 - e[0]) * t.width, ((float(c[1]) + .5f) / 256 - e[1]) * t.height));
    });
    for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x) {
            const float s = (float(x) + .5f) / 200, q = (float(y) + .5f) / 200;
            const float cu = (m[0] + m[1] * s + m[2] * q - chart.window[0]) * chart.window[2], cv = (m[3] + m[4] * s + m[5] * q - chart.window[1]) * chart.window[3];
            const Point p = patch.surface(s, q);
            if (cu <= 0 || cu >= 1 || cv <= 0 || cv >= 1) out.missed += inside(p, expected(p));
        }
    return out;
}
std::string say(const Stats& s) { return "painted " + std::to_string(s.painted) + ", bare " + std::to_string(s.missed) + ", error " + num(s.max_mm) + " mm"; }
CasInkChart paint(const CasSurface& s, const CasSurfaceTattoo& t) { return cas_paint_surface(s, {&t, 1}); }

std::function<Point(float, float)> plane(float x0, float x1, float y0, float y1, float z = 0, float nz = 1) {
    return [=](float s, float t) { return Point{{x0 + (x1 - x0) * s, y0 + (y1 - y0) * t, z}, {0, 0, nz}}; };
}
std::function<Point(float, float)> sphere(float r, float lon0, float lon1, float lat0, float lat1) {
    return [=](float s, float t) {
        const float lon = (lon0 + (lon1 - lon0) * s) * pi / 180, lat = (lat0 + (lat1 - lat0) * t) * pi / 180;
        const Vec n{std::cos(lat) * std::sin(lon), std::sin(lat), std::cos(lat) * std::cos(lon)};
        return Point{{r * n[0], r * n[1], r * n[2]}, n};
    };
}
constexpr float finger_r = .009f, finger_gap_centre = .019f; // 1 mm between two fingers
std::function<Point(float, float)> finger(float x, float y0, float y1) {
    return [=](float s, float t) {
        const float a = (s - .5f) * 2 * pi;
        return Point{{x + finger_r * std::sin(a), y0 + (y1 - y0) * t, finger_r * std::cos(a)}, {std::sin(a), 0, std::cos(a)}};
    };
}
// A flat tube with a place of the hand's on its back: 8 cm across, 3 cm thick, running up and down the place; s = .5 is the back
std::function<Point(float, float)> hand(const CasInkSpot& spot) {
    const Vec n = unit(spot.normal), right = unit(cross(spot.up, n)), up = cross(n, right), middle = along(spot.point, -.015f, n);
    return [=](float s, float t) {
        const float a = (s - .5f) * 2 * pi;
        return Point{along(along(along(middle, .04f * std::sin(a), right), .015f * std::cos(a), n), .2f * (t - .5f), up),
                     unit(along(along({}, .015f * std::sin(a), right), .04f * std::cos(a), n))};
    };
}

void shapes() {
    for (const int cells : {20, 1}) { // two UV islands, the right one turned a quarter
        const Patch left{plane(-.1f, 0, -.05f, .05f), {.05f, .4f, 0, .05f, 0, .4f}, cells, cells}, right{plane(0, .1f, -.05f, .05f), {.55f, 0, .4f, .9f, -.4f, 0}, cells, cells};
        Mesh mesh;
        mesh.add(left);
        mesh.add(right);
        const auto surface = mesh.surface();
        for (const float turn : {0.f, .5f}) {
            const auto t = tattoo({.004f, .003f, 0}, {0, 0, 1}, .08f, .08f, turn);
            const auto truth = [&](const Point& q) { return std::array<float, 2>{q.p[0] - .004f, q.p[1] - .003f}; };
            const auto chart = paint(surface, t);
            const auto a = measure(chart, left, t, truth), b = measure(chart, right, t, truth);
            check(a.painted > 5000 && b.painted > 5000 && !a.missed && !b.missed && a.max_mm < .7f && b.max_mm < .7f,
                  "over a UV seam, " + std::to_string(cells) + " cells, turned " + num(turn) + ": left " + say(a) + "; right " + say(b));
        }
    }
    {
        const Patch ball{sphere(.09f, -120, 120, -60, 60), {.02f, .96f, 0, .02f, 0, .96f}, 64, 32};
        Mesh mesh;
        mesh.add(ball);
        const auto t = tattoo({0, 0, .09f}, {0, 0, 1}, .08f, .08f);
        const auto s = measure(paint(mesh.surface(), t), ball, t, [](const Point& q) {
            const float across = std::hypot(q.n[0], q.n[1]), arc = .09f * std::atan2(across, q.n[2]);
            return across > 0 ? std::array<float, 2>{arc * q.n[0] / across, arc * q.n[1] / across} : std::array<float, 2>{};
        });
        check(s.painted > 1000 && !s.missed && s.max_mm < .8f, "8 cm on a ball of 9 cm: " + say(s));
    }
    {
        const Patch tube{finger(0, -.03f, .03f), {.02f, .96f, 0, .02f, 0, .96f}, 32, 24};
        Mesh mesh;
        mesh.add(tube);
        const auto surface = mesh.surface();
        const auto unrolled = [](const Point& q) { return std::array<float, 2>{finger_r * std::atan2(q.n[0], q.n[2]), q.p[1]}; };
        for (const float turn : {0.f, pi / 4}) {
            const auto t = tattoo({0, 0, finger_r}, {0, 0, 1}, .022f, .014f, turn);
            const auto s = measure(paint(surface, t), tube, t, unrolled);
            check(s.painted > 1000 && !s.missed && s.max_mm < .5f, "round a finger, turned " + num(turn) + ": " + say(s));
        }
    }
    {   // two fingers 1 mm apart joined by a web at y = 0
        const Patch a{finger(0, 0, .06f), {.01f, .48f, 0, .01f, 0, .48f}, 32, 20}, b{finger(finger_gap_centre, 0, .06f), {.51f, .48f, 0, .01f, 0, .48f}, 32, 20};
        const Patch web{[](float s, float t) { // ring vertices 18 .. 30 of 32 of the first to the second's
                            const float angle = (22.5f + 135 * t) * pi / 180, x0 = finger_r * std::sin(angle), z = finger_r * std::cos(angle);
                            return Point{{x0 + (finger_gap_centre - 2 * x0) * s, 0, z}, {0, 0, z >= 0 ? 1.f : -1.f}};
                        },
                        {.01f, .48f, 0, .51f, 0, .2f}, 8, 12};
        Mesh joined;
        joined.add(a);
        joined.add(b);
        joined.add(web);
        const auto surface = joined.surface();
        const auto t = tattoo({0, .03f, finger_r}, {0, 0, 1}, .04f, .03f);
        const auto chart = paint(surface, t);
        int second = 0;
        each(chart, [&](float u, float v, const std::uint8_t*, const std::uint8_t* c) { second += c[3] && u > .5f && v < .5f; });
        check(measure(chart, a, t, [&](const Point& q) { return std::array<float, 2>{finger_r * std::atan2(q.n[0], q.n[2]), q.p[1] - .03f}; }).painted > 1000 && !second,
              "a picture wider than the finger: nothing on the next one (" + std::to_string(second) + ")");
        CasSurfaceAnchor at{{0, .03f, finger_r}, {0, 0, 1}, {0, 1, 0}};
        const auto round = cas_surface_move(surface, at, .06f, 0);
        check(std::abs(std::hypot(round.point[0], round.point[2]) - finger_r) < .0003f && std::abs(round.point[1] - .03f) < .001f, "pushed 6 cm right: round its own finger");
        const auto side = cas_surface_move(surface, at, .5f * pi * finger_r, 0);
        check(std::abs(side.point[0] - finger_r) < .0006f && side.normal[0] > .99f, "a quarter of the way round lands on the side");
    }
    for (const float thick : {0.f, .001f}) { // a double-sided shell
        const Patch front{plane(-.05f, .05f, -.05f, .05f, thick, 1), {.01f, .48f, 0, .01f, 0, .48f}}, back{plane(-.05f, .05f, -.05f, .05f, 0, -1), {.51f, .48f, 0, .01f, 0, .48f}};
        Mesh mesh;
        mesh.add(front);
        mesh.add(back);
        int behind = 0, before = 0;
        each(paint(mesh.surface(), tattoo({0, 0, thick}, {0, 0, 1}, .14f, .14f)), [&](float u, float, const std::uint8_t*, const std::uint8_t* c) { (u > .5f ? behind : before) += c[3] != 0; });
        check(before > 10000 && behind == 0, num(thick * 1000) + " mm thick: the front's " + std::to_string(before) + ", the back's " + std::to_string(behind));
    }
    {   // the game's vertex frames: normal = T, (decal_uv, tangent_frame) = B, N = T x B
        Mesh plain;
        plain.add({sphere(.09f, -90, 90, -60, 60), {.02f, .96f, 0, .02f, 0, .96f}, 48, 32});
        auto native = plain;
        for (auto& v : native.v) {
            const Vec n{v.normal[0], v.normal[1], v.normal[2]}, tangent = unit({n[2], 0, -n[0]}), binormal = cross(n, tangent);
            for (std::size_t k = 0; k < 3; ++k) v.normal[k] = tangent[k];
            v.decal_uv[0] = binormal[0];
            v.decal_uv[1] = binormal[1];
            std::memcpy(v.tangent_frame, &binormal[2], 4);
        }
        const auto t = tattoo({0, 0, .09f}, {0, 0, 1}, .05f, .05f);
        const auto a = paint(plain.surface(), t), b = paint(cas_surface(native.v, native.i, true, false), t);
        int differ = a.colour.rgba.size() != b.colour.rgba.size();
        for (std::size_t i = 0; !differ && i < a.colour.rgba.size(); ++i) differ += std::abs(a.colour.rgba[i] - b.colour.rgba[i]) > 2;
        check(!differ && a.colour.width, "native frames give the same chart");
    }
}

void window() {
    const Patch sheet{plane(-.2f, .2f, -.2f, .2f), {.1f, .8f, 0, .1f, 0, .8f}};
    Mesh mesh;
    mesh.add(sheet);
    const auto surface = mesh.surface();
    const auto chart = paint(surface, tattoo({.05f, -.02f, 0}, {0, 0, 1}, .06f, .03f));
    std::uint32_t x0 = ~0u, y0 = ~0u, x1 = 0, y1 = 0;
    for (std::uint32_t y = 0; y < chart.ink.height; ++y)
        for (std::uint32_t x = 0; x < chart.ink.width; ++x) {
            const std::size_t at = (std::size_t(y) * chart.ink.width + x) * 4;
            if (chart.colour.rgba[at + 3] == 0 && chart.ink.rgba[at] == 255 && chart.ink.rgba[at + 1] == 255 && chart.ink.rgba[at + 2] == 255) continue;
            x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
        }
    check(x0 >= 8 && y0 >= 8 && x1 + 8 < chart.ink.width && y1 + 8 < chart.ink.height && x0 < 24 && y0 < 24,
          "the window: 8 clear texels and more round the ink, and not much more (" + std::to_string(x0) + ", " + std::to_string(y0) + ")");
    check(chart.ink.width % 4 == 0 && chart.ink.height % 4 == 0 && chart.colour.width == chart.ink.width && chart.colour.height == chart.ink.height, "sizes a multiple of 4, both alike");
    // As fine as the picture needs: a quarter more texels than its own, 35 to 100 a cm
    const auto across = [&](std::uint32_t texels, float metres) {
        const CasStamp plain{picture(texels, texels, [](auto, auto) { return std::array<std::uint8_t, 4>{0, 0, 0, 255}; }), {}, 0, false};
        auto t = tattoo({0, 0, 0}, {0, 0, 1}, metres, metres);
        t.stamp = &plain;
        const auto c = paint(surface, t);
        int most = 0;
        for (std::uint32_t y = 0; y < c.ink.height; ++y) {
            int n = 0;
            for (std::uint32_t x = 0; x < c.ink.width; ++x) n += c.ink.rgba[(std::size_t(y) * c.ink.width + x) * 4] < 128;
            most = std::max(most, n);
        }
        return most;
    };
    const int fine = across(256, .02f), middle = across(256, .05f), coarse = across(64, .1f);
    check(std::abs(fine - 200) < 5 && std::abs(middle - 320) < 7 && std::abs(coarse - 350) < 8,
          "as fine as the picture needs: " + std::to_string(fine) + " texels over 2 cm, " + std::to_string(middle) + " over 5, " + std::to_string(coarse) + " for a coarse one over 10");
    const float mid_u = .1f + .8f * (.25f / .4f), mid_v = .1f + .8f * (.18f / .4f);
    check(std::abs((mid_u - chart.window[0]) * chart.window[2] - .5f) < .03f && std::abs((mid_v - chart.window[1]) * chart.window[3] - .5f) < .03f, "the window lies round the tattoo");
    const std::vector<CasSurfaceTattoo> far_apart{tattoo({-.18f, -.18f, 0}, {0, 0, 1}, .03f, .03f), tattoo({.18f, .18f, 0}, {0, 0, 1}, .03f, .03f)};
    const auto two = cas_paint_surface(surface, far_apart);
    check(two.ink.width > 700 && std::size_t(two.ink.width) * two.ink.height <= 768u * 1024, "two far apart share one window: " + std::to_string(two.ink.width) + " x " + std::to_string(two.ink.height));
    Mesh large;
    large.add({plane(-1.5f, 1.5f, -1.5f, 1.5f), {0, 1, 0, 0, 0, 1}, 60, 60});
    const auto large_plane = large.surface();
    const auto capped = paint(large_plane, tattoo({0, 0, 0}, {0, 0, 1}, 1.9f, 1.9f));
    check(capped.ink.width > 850 && std::size_t(capped.ink.width) * capped.ink.height <= 768u * 1024, "never more than 768 K texels: " + std::to_string(capped.ink.width) + " x " + std::to_string(capped.ink.height));
    const std::vector<CasSurfaceTattoo> strip{tattoo({-1.4f, 0, 0}, {0, 0, 1}, .02f, .02f), tattoo({1.4f, 0, 0}, {0, 0, 1}, .02f, .02f)};
    const auto long_one = cas_paint_surface(large_plane, strip);
    check(long_one.ink.width == 2048 && long_one.ink.height < 384, "nor 2048 a side: " + std::to_string(long_one.ink.width) + " x " + std::to_string(long_one.ink.height));
    CasSurfaceTattoo sheet_only = tattoo({0, 0, 0}, {0, 0, 1}, .05f, .025f);
    sheet_only.stamp = &black();
    const auto retail = paint(surface, sheet_only);
    check(retail.ink.width && !retail.colour.width, "no colour chart for a sheet of the game's");
    const auto words = cas_ink_window_words(chart.window);
    float back = 0;
    std::memcpy(&back, &words.at(2).second, 4);
    check(words.size() == 4 && words[0].first == 28 && words[3].first == 31 && back == chart.window[2], "the window's bank words: 28 .. 31, as floats");
}

void places() {
    std::set<std::string> seen;
    for (const int zone : {ink_zone_face, ink_zone_hand})
        for (const auto& s : cas_ink_spots(zone)) {
            const bool sound = std::abs(std::sqrt(dot(s.normal, s.normal)) - 1) < .02f && std::abs(dot(unit(s.normal), unit(s.up))) < .95f && s.scale >= .5f && s.scale <= 25 &&
                               s.reach == *std::max_element(s.limit.begin(), s.limit.end()) && *std::min_element(s.limit.begin(), s.limit.end()) > 0;
            if (!sound) seen.insert("place at y " + num(s.point[1]));
        }
    check(seen.empty() && cas_ink_spots(ink_zone_face).size() == 5 && cas_ink_spots(ink_zone_hand).size() == 4 && cas_ink_spots(1).empty(), "five places on a face, four on the hands");
    check(cas_ink_spots(ink_zone_face)[1].point[0] > 0 && cas_ink_spots(ink_zone_hand)[0].point[0] > 0, "left is the skater's left (+x)");

    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    bool inside = true, again = true;
    for (const int zone : {ink_zone_face, ink_zone_hand})
        for (int l = 0; l < int(cas_ink_spots(zone).size()); ++l) {
            const auto& s = cas_ink_spots(zone)[std::size_t(l)];
            for (const auto& p : {std::array<float, 4>{nan, nan, nan, nan}, {inf, -inf, inf, 0}, {1e30f, 1e30f, 1e30f, -1e30f}, {-9, 0, -1, 1}, {0, 2, 0, -3}, {.5f, 3, .01f, .005f}}) {
                const auto c = checked_ink_placement(zone, l, p);
                for (const float f : c) inside &= std::isfinite(f);
                inside &= c[1] >= .5f && c[1] <= 25 && std::abs(c[0]) <= 6.3f;
                inside &= std::hypot(c[2] / s.limit[c[2] < 0 ? 0 : 1], c[3] / s.limit[c[3] > 0 ? 2 : 3]) <= 1.0001f && std::hypot(c[2], c[3]) <= s.reach * 1.0001f;
                again &= checked_ink_placement(zone, l, c) == c;
            }
        }
    check(inside, "a damaged placement comes out within the limits");
    check(again, "checking a placement twice changes nothing");
    const std::array<float, 4> kept{.5f, 3, .004f, .003f}, none{0, 1, 0, 0};
    check(checked_ink_placement(ink_zone_face, 0, kept) == kept, "a placement within the limits stays as it is");
    check(checked_ink_placement(ink_zone_face, 5, kept) == none && checked_ink_placement(ink_zone_hand, -1, kept) == none && checked_ink_placement(2, 0, kept) == none, "an unknown place: none");
}

void hands() {
    // Every place of the hands pushed to its limit in 8 directions, on a tube with that place on its back
    const auto spots = cas_ink_spots(ink_zone_hand);
    float lowest = 1, lowest_ink = 1;
    int bare = 0, palm = 0;
    for (int l = 0; l < int(spots.size()); ++l) {
        const auto& spot = spots[std::size_t(l)];
        const Patch tube{hand(spot), {.02f, .96f, 0, .02f, 0, .96f}, 64, 40};
        Mesh mesh;
        mesh.add(tube);
        const auto surface = mesh.surface();
        for (int d = 0; d < 8; ++d) {
            const std::array<float, 4> far_off{0, 2, std::cos(float(d) * pi / 4), std::sin(float(d) * pi / 4)};
            const auto at = cas_ink_anchor(surface, ink_zone_hand, l, far_off);
            const auto k = ink(black(), ink_zone_hand, l, far_off);
            const auto chart = cas_ink_chart(surface, {&k, 1}, nullptr, nullptr);
            if (!at || chart.empty()) { ++bare; continue; }
            lowest = std::min(lowest, dot(at->normal, unit(spot.normal)));
            int inked = 0;
            each(chart, [&](float u, float v, const std::uint8_t* c, const std::uint8_t*) {
                const float s = (u - .02f) / .96f, t = (v - .02f) / .96f;
                if (c[0] > 250 || s < 0 || s > 1 || t < 0 || t > 1) return;
                const float turned = dot(tube.surface(s, t).n, unit(spot.normal));
                lowest_ink = std::min(lowest_ink, turned);
                palm += turned < 0;
                ++inked;
            });
            bare += inked < 500;
        }
    }
    check(bare == 0 && lowest > .39f, "pushed to the limit all round, no tattoo turns with the hand (lowest cosine " + num(lowest) + ")");
    check(palm == 0 && lowest_ink > .18f, "and none reaches the palm (lowest cosine under ink " + num(lowest_ink) + ")");

    // Both hands in one mesh, the left's UVs in the left half
    const Patch left{hand(spots[0]), {.02f, .44f, 0, .02f, 0, .96f}, 64, 40}, right{hand(spots[1]), {.54f, .44f, 0, .02f, 0, .96f}, 64, 40};
    Mesh both;
    both.add(left);
    both.add(right);
    const auto surface = both.surface();
    for (const int l : {0, 1}) {
        const auto k = ink(gradient(), ink_zone_hand, l, {.3f, .6f, .01f, 0});
        int here = 0, there = 0;
        const auto chart = cas_ink_chart(surface, {&k, 1}, nullptr, nullptr);
        each(chart, [&](float u, float, const std::uint8_t* c, const std::uint8_t* o) { if (o[3] || c[0] < 255 || c[2] < 255) ++((u < .5f) == (l == 0) ? here : there); });
        check(here > 1000 && there == 0, std::string(l ? "right" : "left") + " hand's ink never on the other's UVs");
    }
    const auto miss = ink(black(), ink_zone_face, 0, {0, 2, 0, 0});
    check(cas_ink_chart(surface, {&miss, 1}, nullptr, nullptr).empty(), "a face's tattoo is not on a hand's mesh");
}

// A finger with the anchor is the tattoo's: two fingers joined by a web, with the skeleton the game's arms have
void fingers() {
    const Patch a{finger(0, 0, .06f), {.01f, .48f, 0, .01f, 0, .48f}, 32, 20}, b{finger(finger_gap_centre, 0, .06f), {.51f, .48f, 0, .01f, 0, .48f}, 32, 20};
    const Patch web{[](float s, float t) {
                        const float angle = (22.5f + 135 * t) * pi / 180, x0 = finger_r * std::sin(angle), z = finger_r * std::cos(angle);
                        return Point{{x0 + (finger_gap_centre - 2 * x0) * s, 0, z}, {0, 0, z >= 0 ? 1.f : -1.f}};
                    },
                    {.01f, .48f, 0, .51f, 0, .2f}, 8, 12};
    Mesh joined;
    joined.add(a);
    joined.add(b);
    joined.add(web);
    CasPartGeometry part;
    part.slot = "Arm";
    part.model.vertices = joined.v;
    part.model.indices = joined.i;
    auto& skin = part.model.skin.emplace();
    for (const auto& [name, x] : {std::pair{"LeftHandMiddle", 0.f}, std::pair{"LeftHandRing", finger_gap_centre}})
        for (int k = 0; k < 3; ++k) { // joints up the finger, their binds the place alone
            skin.joint_names.push_back(name + std::to_string(k + 1));
            skin.joint_parents.push_back(-1);
            skin.inverse_bind.push_back({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -x, -.02f * float(k), 0, 1});
        }
    for (const auto& v : joined.v) {
        const auto of = std::uint8_t(v.position[0] > finger_gap_centre / 2 ? 3 : 0), up = std::uint8_t(std::clamp(int(v.position[1] / .02f), 0, 2));
        skin.joints.push_back({std::uint8_t(of + up), 0, 0, 0});
        skin.weights.push_back({1, 0, 0, 0});
    }
    const auto surface = cas_ink_surface(part);
    check(surface && surface->finger.size() == surface->vertex.size() && surface->knuckles[2][1][1] > .99f && surface->knuckles[3][0][0] > .018f && surface->knuckles[0][1][1] == 0,
          "the fingers come from the part's skeleton");
    // From the side in the gap: up the finger it comes to the middle of the back and stands along it
    const float side = 55 * pi / 180;
    const CasSurfaceAnchor in_gap{{finger_r * std::sin(side), .008f, finger_r * std::cos(side)}, {std::sin(side), 0, std::cos(side)}, unit({.05f, 1, 0})}; // (leaning on into the gap)
    const auto end = cas_surface_move(*surface, in_gap, 0, .036f, {0, 0, 1}), plain = cas_surface_move(*surface, in_gap, 0, .036f);
    check(std::abs(end.point[0]) < .001f && end.normal[2] > .99f && end.up[1] > .995f && end.point[1] > .035f, "from the gap it climbs to the middle of the finger's back, upright along it (" + num(end.point[0] * 1000) + " mm off)");
    check(plain.normal[2] < .6f, "(without a place it stays on the side)");
    CasSurfaceTattoo t{&black(), end, .04f, .04f, 0};
    t.place = {0, 0, 1};
    int own = 0, other = 0, bare = 0;
    each(cas_paint_surface(*surface, {&t, 1}), [&](float u, float v, const std::uint8_t* c, const std::uint8_t*) {
        const float s = (u - (u < .5f ? .01f : .51f)) / .48f, q = (v - .01f) / .48f;
        if (s < 0 || s > 1 || q < 0 || q > 1) return;
        const bool back = std::abs((s - .5f) * 360) < 45 && std::abs(q * .06f - end.point[1]) < .018f;
        if (u > .5f) other += c[0] < 250;
        else if (back) ++(c[0] < 5 ? own : bare);
    });
    check(own > 2000 && bare == 0 && other == 0, "a picture wider than it covers that finger's back whole and no other finger (" + std::to_string(bare) + " bare, " + std::to_string(other) + " on the next)");
}

void faces() {
    // A flat face at the eyes with two openings of 30 x 10 mm (the cells put their middle at x 30 mm)
    const Patch flat{plane(-.08f, .08f, 1.5796f, 1.7196f, .0885f), {0, 1, 0, 0, 0, 1}, 64, 56};
    const auto x_of = [](float s) { return -.08f + .16f * s; };
    const auto y_of = [](float t) { return 1.5796f + .14f * t; };
    Mesh mesh, ear;
    mesh.add(flat, [&](float s, float t) { return std::abs(std::abs(x_of(s)) - .030f) < .015f && std::abs(y_of(t) - 1.6496f) < .005f; });
    ear.add({plane(-.01f, .01f, 1.62f, 1.64f, .0895f), {1.1f, .1f, 0, .1f, 0, .1f}, 4, 4}); // (a small island in front of it: teeth, an ear)
    const auto base = std::uint32_t(mesh.v.size());
    mesh.v.insert(mesh.v.end(), ear.v.begin(), ear.v.end());
    for (const auto i : ear.i) mesh.i.push_back(base + i);
    const auto surface = mesh.surface(true);
    check(surface.face && std::none_of(surface.indices.begin(), surface.indices.end(), [&](auto i) { return i >= base; }), "a head: only its largest UV island is skin");
    CasSurfaceTattoo t = tattoo({.031f, 1.6496f, .0885f}, {0, 0, 1}, .06f, .06f);
    t.stamp = &black();
    int lash = 0, faded = 0, whole = 0, less = 0;
    each(paint(surface, t), [&](float u, float v, const std::uint8_t* c, const std::uint8_t*) {
        // seen from the front an ellipse: 5 mm past the opening at its sides, 6.5 above and 3 below
        const float x = x_of(u) - .030f, y = y_of(v) - 1.6496f, r = std::hypot(x / .020f, y / (y > 0 ? .0115f : .008f));
        if (std::abs(x_of(u) - .031f) > .028f || std::abs(y) > .028f || (std::abs(x) < .015f && std::abs(y) < .005f)) return;
        const float past = std::hypot(x, y) * (1 - 1 / r);
        if (past < -.0003f) lash += c[0] < 250;
        else if (past < .0024f) faded += c[0] < 250;
        else ++(c[0] < 5 ? whole : less);
    });
    check(surface.eyes[0].side > .019f && surface.eyes[1].side > .019f && surface.eyes[1].centre[0] < 0 && lash == 0 && faded > 100 && whole > 20000 && less == 0,
          "no ink on the lids and lashes, all of it 2 mm on (" + std::to_string(lash) + ", " + std::to_string(less) + ")");
    const auto under = cas_surface_snap(surface, {.031f, 1.63f, .0885f}, {0, 0, 1}, {0, 1, 0});
    const auto over = cas_surface_move(surface, *under, 0, .04f);
    check(std::abs(over.point[1] - 1.67f) < .001f && std::abs(over.point[0] - .031f) < .001f, "moved up over the eye: on beyond it, not held at the lid");

    // Hair over the ink
    const auto hair = picture(64, 64, [](auto x, auto) { return std::array<std::uint8_t, 4>{0, 0, 0, std::uint8_t(x < 32 ? 255 : 0)}; }); // the left half of UV0
    const auto k = ink(gradient(), ink_zone_face, 0, {0, 2, 0, 0});
    const auto count = [](const CasInkChart& c) {
        std::array<int, 4> n{}; // ink left / right, colour left / right
        each(c, [&](float u, float, const std::uint8_t* i, const std::uint8_t* o) {
            if (std::abs(u - .5f) < .02f) return; // (the maps' own filtering)
            const std::size_t side = u < .5f ? 0 : 1;
            n[side] += i[2] < 250; // (the gradient has no blue)
            n[side + 2] += o[3] > 5;
        });
        return n;
    };
    const auto open = count(cas_ink_chart(surface, {&k, 1}, nullptr, nullptr)), painted = count(cas_ink_chart(surface, {&k, 1}, &hair, nullptr)),
               overlaid = count(cas_ink_chart(surface, {&k, 1}, nullptr, &hair));
    check(open[0] > 1000 && open[2] > 1000, "a face's tattoo on both sides of the middle");
    check(painted[0] == 0 && painted[2] == 0 && painted[1] == open[1] && painted[3] == open[3], "hair painted into the skin: no ink and no colours on it, elsewhere all");
    check(overlaid[0] == open[0] && overlaid[2] == 0 && overlaid[3] == open[3], "the live facial hair is drawn over the ink by the program: only the colours keep off it");

    const std::vector<CasSkinInk> pair{ink(black(), ink_zone_face, 0, {0, 2, 0, 0}), ink(gradient(), ink_zone_face, 0, {0, 2, 0, 0})};
    const auto mixed = cas_ink_chart(surface, pair, nullptr, nullptr);
    int bright = 0;
    each(mixed, [&](float, float v, const std::uint8_t* i, const std::uint8_t*) { bright += std::abs(v - (1.693f - 1.5796f) / .14f) < .05f && i[0] > 5 && i[0] < 250; });
    check(bright < 200 && mixed.colour.width, "inks multiply where they meet");

    // One picture held once for many places (CasSkinInk::sheet) paints what a copy in the stamp does
    CasSkinInk shared = ink(gradient(), ink_zone_face, 0, {.4f, 2, .01f, 0});
    const auto copy = cas_ink_chart(surface, {&shared, 1}, nullptr, nullptr);
    shared.sheet = std::make_shared<const SkateTexture>(std::move(shared.stamp.decal));
    shared.stamp.decal = {};
    const auto from_sheet = cas_ink_chart(surface, {&shared, 1}, nullptr, nullptr);
    check(copy.ink.width && copy.ink.rgba == from_sheet.ink.rgba && copy.colour.rgba == from_sheet.colour.rgba && copy.window == from_sheet.window, "the same chart from a shared sheet as from the stamp's own");
}

// The skater's own shape (cas_ink_surface with a CasMorphValues): the place on the skin stays, the size is the shaped skin's
void shaped() {
    const Patch sheet{plane(-.1f, .1f, -.1f, .1f), {.1f, .8f, 0, .1f, 0, .8f}};
    Mesh mesh;
    mesh.add(sheet);
    CasPartGeometry part;
    part.slot = "Arm";
    part.model.vertices = mesh.v;
    part.model.indices = mesh.i;
    part.morphs = {{"fat_arm", {}}, {"thin_arm", {}}};
    for (const auto& v : mesh.v) {
        part.morphs[0].position.push_back({v.position[0], 0, 0});                   // twice as wide
        part.morphs[1].position.push_back({0, 0, v.position[0] * .5f});             // leaning
    }
    const auto bare = cas_ink_surface(part);
    CasMorphValues wide, leaning;
    wide.fat = .5f;
    leaning.thin = 1;
    const auto on_wide = cas_ink_surface(bare, part, wide), on_leaning = cas_ink_surface(bare, part, leaning);
    check(bare && cas_ink_surface(bare, part, {}) == bare && on_wide != bare && on_wide->shaped.size() == mesh.v.size() && !cas_ink_surface(nullptr, part, wide), "a shape that moves nothing is the same surface");
    const Vec expected = unit({-.5f, 0, 1});
    check(std::all_of(on_leaning->shaped_normal.begin(), on_leaning->shaped_normal.end(), [&](const Vec& n) { return dot(n, expected) > .9999f; }), "the normals turn with the skin");
    const auto t = tattoo({.02f, .01f, 0}, {0, 0, 1}, .04f, .04f);
    const auto extent = [&](const CasInkChart& c) { // the ink's middle and size on UV0, in metres of the unshaped skin
        std::array<float, 4> box{9, 9, -9, -9};
        each(c, [&](float u, float v, const std::uint8_t*, const std::uint8_t* o) { if (o[3] > 128) box = {std::min(box[0], u), std::min(box[1], v), std::max(box[2], u), std::max(box[3], v)}; });
        return std::array<float, 4>{((box[0] + box[2]) / 2 - .1f) / .8f * .2f - .1f, ((box[1] + box[3]) / 2 - .1f) / .8f * .2f - .1f, (box[2] - box[0]) / .8f * .2f, (box[3] - box[1]) / .8f * .2f};
    };
    const auto plain = extent(paint(*bare, t)), stretched = extent(paint(*on_wide, t));
    check(std::abs(plain[2] - .04f) < .0004f && std::abs(stretched[2] - .04f / 1.5f) < .0004f && std::abs(stretched[3] - .04f) < .0004f, "on skin stretched to 1.5 a picture keeps its width: " + num(stretched[2] * 1500) + " mm of 40");
    check(std::abs(stretched[0] - .02f) < .0004f && std::abs(stretched[1] - .01f) < .0004f, "and stays on the same skin");

    // A bump under the middle leans the one point's normal; the picture lies along the mean of the skin under it
    const auto bump = [](float s, float q) {
        const float x = -.1f + .2f * s, y = -.1f + .2f * q, h = .002f * std::exp(-(x * x + y * y) / (2 * .004f * .004f));
        return Point{{x, y, h}, unit({x * h / (.004f * .004f), y * h / (.004f * .004f), 1})};
    };
    const Patch bumped{bump, {.1f, .8f, 0, .1f, 0, .8f}, 100, 100};
    Mesh knoll;
    knoll.add(bumped);
    const auto surface = knoll.surface();
    const auto side = cas_surface_snap(surface, {.004f, 0, .002f}, {0, 0, 1}, {0, 1, 0});
    auto on_knoll = tattoo(side->point, side->normal, .04f, .04f);
    const auto off = measure(paint(surface, on_knoll), bumped, on_knoll, [&](const Point& p) { return std::array<float, 2>{p.p[0] - side->point[0], p.p[1] - side->point[1]}; });
    check(side->normal[0] > .2f && off.max_mm < 1.f, "a bump under its middle does not lean a picture: " + num(off.max_mm) + " mm (the point's own normal leans " + num(57.3f * std::asin(side->normal[0])) + " degrees)");

    // A thin slanting line of a 2 cm picture on skin whose UVs are askew: whole all the way
    const Patch askew{plane(-.1f, .1f, -.1f, .1f), {.02f, .6f, .35f, .05f, .1f, .8f}};
    Mesh leaned;
    leaned.add(askew);
    const CasStamp line{picture(256, 256, [](auto x, auto y) { return std::array<std::uint8_t, 4>{0, 0, 0, std::uint8_t(std::abs(float(y) - (60 + .5f * float(x))) < 1 ? 255 : 0)}; }), {}, 0, false};
    auto thin = tattoo({0, 0, 0}, {0, 0, 1}, .02f, .02f);
    thin.stamp = &line;
    const auto drawn = paint(leaned.surface(), thin);
    float faintest = 1, darkest = 0;
    for (int i = 40; i < 960; ++i) {
        const float px = float(i) / 1000, py = (60.5f + .5f * (px * 256 - .5f)) / 256, x = (px - .5f) * .02f, y = (.5f - py) * .02f, q = (x + .1f) / .2f, r = (y + .1f) / .2f;
        const float cx = (.02f + .6f * q + .35f * r - drawn.window[0]) * drawn.window[2] * float(drawn.ink.width) - .5f, cy = (.05f + .1f * q + .8f * r - drawn.window[1]) * drawn.window[3] * float(drawn.ink.height) - .5f;
        const int ix = int(cx), iy = int(cy);
        float ink = 0;
        for (int b = 0; b < 2; ++b) for (int a = 0; a < 2; ++a)
            ink += (a ? cx - float(ix) : 1 - cx + float(ix)) * (b ? cy - float(iy) : 1 - cy + float(iy)) * (1 - drawn.ink.rgba[(std::size_t(iy + b) * drawn.ink.width + std::size_t(ix + a)) * 4] / 255.f);
        faintest = std::min(faintest, ink);
        darkest = std::max(darkest, ink);
    }
    check(faintest > .35f && faintest > .45f * darkest, "a two texel line slanting over askew UVs does not break (" + num(faintest) + " to " + num(darkest) + ")");
}

void damaged() {
    Mesh mesh;
    mesh.add({plane(-.08f, .08f, 1.5796f, 1.7196f, .0885f), {0, 1, 0, 0, 0, 1}});
    const auto surface = mesh.surface(true);
    check(cas_ink_chart(surface, {}, nullptr, nullptr).empty() && cas_paint_surface(surface, {}).empty(), "no tattoos: no charts");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    auto k = ink(black(), ink_zone_face, 0, {nan, nan, nan, 1e38f});
    const auto chart = cas_ink_chart(surface, {&k, 1}, nullptr, nullptr);
    check(!chart.empty() && chart.ink.width <= 2048 && std::isfinite(chart.window[2]), "a damaged placement still paints, within bounds");
    k.stamp.decal.rgba.resize(17);
    check(cas_ink_chart(surface, {&k, 1}, nullptr, nullptr).empty(), "a picture that is not whole is left out");
    std::vector<CasSurfaceTattoo> odd{tattoo({0, 1.65f, .0885f}, {0, 0, 1}, nan, .05f), tattoo({0, 1.65f, .0885f}, {0, 0, 1}, 1e9f, 1e9f), tattoo({nan, 1.65f, 0}, {0, 0, 1}, .05f, .05f),
                                      tattoo({0, 1.65f, .0885f}, {0, 0, 0}, .05f, .05f), tattoo({0, 1.65f, .0885f}, {0, 0, 1}, .05f, .05f, nan), tattoo({0, 9, 0}, {0, 0, 1}, .05f, .05f)};
    odd.push_back({});
    check(cas_paint_surface(surface, odd).empty(), "tattoos with no size, no place or no picture are left out");
    // Seventeen: the last is one too many
    std::vector<CasSkinInk> many(cas_ink_most, ink(black(), ink_zone_face, 0, {0, 10, 0, 0}));
    many.push_back(ink(black(), ink_zone_face, 1, {0, 10, 0, 0}));
    const auto all = cas_ink_chart(surface, many, nullptr, nullptr);
    check(!all.empty() && 1 / all.window[2] < .2f, "sixteen on one skater, no more");
    auto broken = mesh;
    broken.v[5].position[0] = nan;
    broken.v[9].uv[1] = 1e30f;
    const auto rest = cas_surface(broken.v, broken.i, false, true);
    check(!rest.indices.empty() && rest.indices.size() < mesh.i.size(), "a mesh with a broken vertex: painted without it");
    bool refused = false;
    broken.i.push_back(1u << 30);
    try { (void)cas_surface(broken.v, broken.i, false, false); } catch (const std::invalid_argument&) { refused = true; }
    CasPartGeometry part;
    part.slot = "Arm";
    part.model.vertices = broken.v;
    part.model.indices = broken.i;
    check(refused && !cas_ink_surface(part) && !cas_ink_surface(CasPartGeometry{}), "a triangle list that does not fit, or no mesh: no surface");
}

// attach_material_maps: the charts' texture ids in words 26 / 27 (after the body tattoos' 15 / 19), 0 without them, the window left alone
void bank() {
    const auto texture = [](std::uint32_t w) { SkateTexture t; t.width = w; t.height = 1; t.rgba.assign(std::size_t(w) * 4, 0); return t; };
    const auto attached = [&](const std::vector<std::uint32_t>& kinds) {
        auto profile = texture(1064);
        (void)patch_material_map_words(profile, {{7, 5u}, {8, 0x53334e31u}, {9, 15u}});
        (void)patch_material_map_words(profile, cas_ink_window_words({.1f, .2f, 3.f, 4.f}));
        std::vector<MaterialMap> maps{{"Retail_Arm", 4, profile}};
        for (const auto k : kinds) maps.push_back({"Retail_Arm", k, texture(1)});
        SkaterModel m;
        m.native_frames = true;
        m.materials.push_back({"Retail_Arm"});
        attach_material_maps(m, maps);
        std::array<std::uint32_t, 32> words{};
        std::memcpy(words.data(), m.textures.at(0).rgba.data(), sizeof words);
        return words;
    };
    const auto none = attached({}), body = attached({16, 17}), all = attached({16, 17, 18, 19}), ink_only = attached({18});
    check(none[15] == 0 && none[19] == 0 && none[26] == 0 && none[27] == 0, "bank: nothing without charts");
    check(body[15] == 2 && body[19] == 3 && body[26] == 0 && body[27] == 0, "bank: the body's tattoos where they were");
    check(all[15] == 2 && all[19] == 3 && all[26] == 4 && all[27] == 5 && ink_only[15] == 0 && ink_only[19] == 0 && ink_only[26] == 2 && ink_only[27] == 0, "bank: face and hand ink in words 26 / 27 only");
    float window[4];
    std::memcpy(window, &all[28], sizeof window);
    check(window[0] == .1f && window[3] == 4.f && material_map_kind_max == 19, "bank: the window stays in 28 .. 31");
}

void with_data(const fs::path& game) {
    const BigArchive big(game / "content" / "createacharacter.big");
    const auto read = [&](const std::string& path) -> std::optional<std::vector<std::uint8_t>> { const auto e = big.find(path); return e ? std::optional(big.read(*e)) : std::nullopt; };
    std::string recipe;
    for (const auto& e : big.entries()) if (e.path.find("cas_db") != std::string::npos && e.path.ends_with(".xml")) recipe = e.path;
    const auto bytes = read(recipe);
    if (!bytes) { std::printf("INFO no part database in the game data: left out\n"); return; }
    const auto db = parse_cas_db({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
    float worst_snap = 0, lowest = 1, smallest = 9, biggest = 0;
    int meshes = 0, bare = 0, uneven = 0, arms = 0, off_finger = 0;
    float off_back = 0, leaning = 0;
    for (const auto id : db.model_order) {
        const auto& m = db.models.at(id);
        const bool head = m.slot == "Rostral", hand_part = m.slot == "Arm" || m.name.find("wholetorso") != std::string::npos;
        if (!head && !hand_part) continue;
        const auto rx2 = read(cas_model_path(m));
        const auto surface = rx2 ? cas_ink_surface(read_cas_part_geometry(*rx2, m.slot, false)) : nullptr;
        if (!surface) continue;
        ++meshes;
        for (const float slider : {0.f, .25f, .5f}) { // every face slider at its ends and where it starts: a tattoo covers as much skin as it says
            if (!head) break;
            const auto g = read_cas_part_geometry(*rx2, m.slot, false);
            CasMorphValues shape;
            for (const auto& t : g.morphs) if (t.name.starts_with("local_")) shape.targets[t.name] = slider;
            const auto own = cas_ink_surface(surface, g, shape);
            const auto& skin = own->shaped.empty() ? own->position : own->shaped;
            for (const int l : {0, 1, 2}) {
                const auto k = ink(black(), ink_zone_face, l, {0, cas_ink_spots(ink_zone_face)[std::size_t(l)].scale, 0, 0});
                const auto c = cas_ink_chart(*own, {&k, 1}, nullptr, nullptr);
                Vec inked{}; // the inked skin seen straight on, along its own mean way out (a hollow cheek has more skin under a picture)
                for (std::size_t t = 0; t < own->indices.size(); t += 3) {
                    const auto* i = &own->indices[t];
                    const Vec a = along(skin[i[1]], -1, skin[i[0]]), b = along(skin[i[2]], -1, skin[i[0]]), n = cross(a, b);
                    int hits = 0;
                    for (int y = 0; y < 12; ++y)
                        for (int x = 0; x + y < 12; ++x) {
                            const float p = (float(x) + .33f) / 12, q = (float(y) + .33f) / 12;
                            const auto uv = [&](std::size_t d) { return (1 - p - q) * own->uv[i[0]][d] + p * own->uv[i[1]][d] + q * own->uv[i[2]][d]; };
                            const float u = (uv(0) - c.window[0]) * c.window[2], v = (uv(1) - c.window[1]) * c.window[3];
                            hits += u > 0 && u < 1 && v > 0 && v < 1 && c.ink.rgba[(std::size_t(v * float(c.ink.height)) * c.ink.width + std::size_t(u * float(c.ink.width))) * 4] < 128;
                        }
                    inked = along(inked, float(hits) / 156, n);
                }
                const float width = .1f / k.stamp.placement[1], share = std::sqrt(dot(inked, inked)) / (width * width / 2);
                smallest = std::min(smallest, share);
                biggest = std::max(biggest, share);
            }
        }
        const int zone = head ? ink_zone_face : ink_zone_hand;
        if (!head && !surface->finger.empty()) { // pushed straight down, all four places end on the middle of the middle finger's back, along it
            ++arms;
            for (int l = 0; l < 4; ++l) {
                const auto end = cas_ink_anchor(*surface, zone, l, {0, 8, 0, -1});
                std::size_t near = 0;
                for (std::size_t i = 0; end && i < surface->vertex.size(); ++i)
                    if (apart(surface->position[surface->vertex[i]], end->point) < apart(surface->position[surface->vertex[near]], end->point)) near = i;
                if (!end || surface->finger[near] != (l % 2 ? 8 : 3)) { ++off_finger; continue; }
                const Vec way = surface->finger_way[near], home = unit(cas_ink_spots(zone)[std::size_t(l)].normal), back = unit(along(home, -dot(home, way), way));
                off_back = std::max(off_back, 57.3f * std::abs(std::atan2(dot(cross(back, end->normal), way), dot(back, end->normal))));
                const Vec laid = unit(along(way, -dot(way, end->normal), end->normal));
                leaning = std::max(leaning, 57.3f * std::acos(std::min(1.f, -dot(end->up, laid))));
            }
        }
        for (int l = 0; l < int(cas_ink_spots(zone).size()); ++l) {
            const auto& spot = cas_ink_spots(zone)[std::size_t(l)];
            const auto home = cas_surface_snap(*surface, spot.point, spot.normal, spot.up);
            if (!home) { ++bare; continue; }
            worst_snap = std::max(worst_snap, apart(home->point, spot.point));
            for (int d = 0; d < 8; ++d) {
                const float x = std::cos(float(d) * pi / 4), y = std::sin(float(d) * pi / 4);
                const auto k = ink(black(), zone, l, {0, 4, x, y});
                const auto end = cas_ink_anchor(*surface, zone, l, k.stamp.placement);
                int inked = 0;
                each(cas_ink_chart(*surface, {&k, 1}, nullptr, nullptr), [&](float, float, const std::uint8_t* c, const std::uint8_t*) { inked += c[0] < 128; });
                bare += !end || inked < 100;
                if (end && !head) lowest = std::min(lowest, dot(end->normal, unit(spot.normal)));
                const auto p = checked_ink_placement(zone, l, k.stamp.placement); // the last tenth of the way still moves it
                const auto before = cas_ink_anchor(*surface, zone, l, {0, 4, p[2] * .8f, p[3] * .8f});
                uneven += end && before && apart(end->point, before->point) < .03f * std::hypot(p[2], p[3]);
            }
        }
    }
    check(meshes >= 10 && worst_snap < .012f, std::to_string(meshes) + " heads and arms: every place is on the skin (at most " + num(worst_snap * 1000) + " mm off the table)");
    check(bare == 0 && lowest > .39f, "every place pushed to its limit in 8 directions still shows, the hands' never on the palm (lowest cosine " + num(lowest) + ")");
    check(smallest > .94f && biggest < 1.05f, "on every face shape a tattoo is as large as it should be: " + num(smallest) + " to " + num(biggest) + " of it");
    check(arms >= 10 && off_finger == 0 && off_back < 8 && leaning < 4,
          "all four hand places pushed straight down end on the middle of a finger's back, along it (" + num(off_back) + " degrees off at most, " + num(leaning) + " leaning, " + std::to_string(arms) + " arms)");
    check(uneven == 0, "and moves to the end of the way (" + std::to_string(uneven) + " do not)");

    const auto ctx = load_cas_bank_context(game, {});
    const auto arm = std::find_if(db.model_order.begin(), db.model_order.end(), [&](auto id) { return db.models.at(id).name == "male_arms_wristdown"; });
    if (arm == db.model_order.end()) return;
    const auto& m = db.models.at(*arm);
    const auto g = read_cas_part_geometry(*read(cas_model_path(m)), m.slot, false);
    CasPartMaterialInput in;
    in.slot = m.slot;
    in.shader_variant = g.shader_variant;
    for (const auto& [channel, texture] : db.materials.at(m.material_loops.at(0).at(0)).textures)
        if (const auto t = read(cas_texture_path(texture))) in.textures.emplace_back(channel, decode_cas_texture(*t, "Retail"));
    const auto kinds = [](const CasPartMaterial& p) { std::set<std::uint32_t> k; for (const auto& x : p.maps) k.insert(x.kind); return k; };
    const auto word = [](const CasPartMaterial& p, std::size_t w) { std::uint32_t v; std::memcpy(&v, &p.maps.front().texture.rgba[w * 4], 4); return v; };
    const auto plain = build_cas_part_material(in, *ctx);
    in.surface = cas_ink_surface(g);
    const auto surfaced = build_cas_part_material(in, *ctx);
    bool same = plain.maps.size() == surfaced.maps.size(), words_clear = true;
    for (std::size_t i = 0; same && i < plain.maps.size(); ++i) same = plain.maps[i].kind == surfaced.maps[i].kind && plain.maps[i].texture.rgba == surfaced.maps[i].texture.rgba;
    for (std::size_t w = 26; w < 32; ++w) words_clear &= word(plain, w) == 0;
    check(same && words_clear && !kinds(plain).contains(18) && !kinds(plain).contains(19), "a part without ink: no chart, no bank word");
    in.skin_ink = {ink(black(), ink_zone_hand, 0, {0, 2, 0, 0})};
    const auto inked = build_cas_part_material(in, *ctx);
    in.skin_ink.push_back(ink(gradient(), ink_zone_hand, 1, {0, 2, 0, 0}));
    const auto coloured = build_cas_part_material(in, *ctx);
    check(kinds(inked).contains(18) && !kinds(inked).contains(19) && kinds(coloured).contains(19) && word(inked, 26) == 0 && word(inked, 30) != 0,
          "a hand's tattoo: the ink chart and its window; the colour chart only with a player's picture");
    bool others = true;
    for (std::size_t w = 0; w < 1064; ++w) others &= (w >= 28 && w < 32) || word(plain, w) == word(inked, w);
    check(others, "and no other word of the bank");
}

void sheets() {
    const auto big = picture(2048, 1024, [](auto x, auto y) { return x < 1024 ? std::array<std::uint8_t, 4>{200, 40, std::uint8_t(y / 4), 255} : std::array<std::uint8_t, 4>{255, 255, 255, 0}; });
    const auto small = cas_ink_sheet(big);
    const auto at = [&](std::uint32_t x, std::uint32_t y) { const auto* p = &small.rgba[(std::size_t(y) * small.width + x) * 4]; return std::array<int, 4>{p[0], p[1], p[2], p[3]}; };
    check(small.width == 512 && small.height == 256 && at(255, 128)[0] == 200 && at(255, 128)[1] == 40 && at(255, 128)[3] == 255 && at(256, 128)[3] == 0, "a player's picture made as small as the painter needs it: same shape, clean edges");
    check(cas_ink_sheet(black().decal).rgba == black().decal.rgba && !cas_ink_sheet(SkateTexture{}).width, "a sheet of the game's stays as it is");
}

void speed() { // (told, not judged: the machine may be busy)
    Mesh mesh;
    mesh.add({sphere(.1f, -150, 150, -70, 70), {.01f, .98f, 0, .01f, 0, .98f}, 64, 24});
    const auto surface = mesh.surface();
    CasStamp big{picture(2048, 2048, [](auto x, auto y) { return std::array<std::uint8_t, 4>{std::uint8_t(x), std::uint8_t(y), 90, 200}; }), {}, 0, true};
    CasSurfaceTattoo t = tattoo({0, 0, .1f}, {0, 0, 1}, .05f, .05f);
    t.stamp = &big;
    const auto sheet = cas_ink_sheet(big.decal);
    t.sheet = &sheet;
    float best = 1e9f;
    for (int run = 0; run < 5; ++run) {
        const auto from = std::chrono::steady_clock::now();
        (void)paint(surface, t);
        best = std::min(best, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - from).count());
    }
    std::printf("INFO a 5 cm tattoo of a player's picture on 3072 triangles: %.1f ms\n", best);
}
} // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    shapes();
    window();
    places();
    hands();
    fingers();
    faces();
    shaped();
    damaged();
    bank();
    sheets();
    speed();
    if (argc > 1 && *argv[1]) with_data(argv[1]);
    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
