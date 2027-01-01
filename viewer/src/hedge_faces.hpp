// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== grown plants ==== HOST: the game's own clipped hedges and ivy walls as what the leafy layer lies on (plants NAME_tuft.. of a map's list; grown_plants.hpp).
// For each patch of it: how the hedge bends away under it, so that shaders/host_plant.glsl can lay it round edges, balls and columns, and the baked light there and
// a little way to each side, so that leaves and hedge are never lit apart. Only the map's triangles and lightmaps are read; nothing of them is changed.
#include <skate3/assets/skate_map.hpp>
#include <skate3/viewer/blend_export.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <execution>
#include <map>
#include <unordered_map>
#include <vector>

namespace skate3::viewer::grown_plants {
class HedgeFaces {
public:
    using P3 = std::array<float, 3>;
    struct Patch {
        std::size_t plant = 0;                                  // whose
        P3 at{}, out{}, along{}, up{};                          // its middle; the way it looks; its own two directions on the hedge
        bool buried = false;                                    // a side of an older city's hedge that stands in another piece of it, baked black: no leaves there
        bool top = false, hang = false;                         // hang: strands that hang free from there: straight down, never round an edge
        std::uint32_t ways = 0, lean = 0, light = 0, beside = 0; // records' words 12..15 (host_plant.glsl); light 0: no hedge here
    };
    // faces: the first indices of the hedges' triangles; tints: by material, the colour of the leaves there against our own
    HedgeFaces(const assets::SkateMap& of, const std::vector<std::size_t>& faces, const std::unordered_map<std::uint32_t, P3>& tints) : map(of), tint(tints) {
        const auto& g = map.geometry;
        for (const auto t : faces) {
            Face q; q.first = t;
            const float *a = g.vertices[g.indices[t]].position, *b = g.vertices[g.indices[t + 1]].position, *c = g.vertices[g.indices[t + 2]].position;
            for (std::size_t r = 0; r < 3; ++r) { q.p[r] = a[r]; q.e[r] = b[r] - a[r]; q.f[r] = c[r] - a[r]; }
            q.n = cross(q.e, q.f);
            const float l = std::sqrt(dot(q.n, q.n));
            if (l < 1e-6f) continue;
            for (auto& x : q.n) x /= l;
            const auto number = static_cast<std::uint32_t>(all.size()); all.push_back(q);
            for (int x = cell(std::min({a[0], b[0], c[0]})); x <= cell(std::max({a[0], b[0], c[0]})); ++x)
                for (int z = cell(std::min({a[2], b[2], c[2]})); z <= cell(std::max({a[2], b[2], c[2]})); ++z) grid[key(x, z)].push_back(number);
        }
    }
    void lay(std::vector<Patch>& patches) const {
        struct Sample { std::uint32_t texture = 0; float u = 0.f, v = 0.f; std::array<float, 4> colour{}; bool read = false; };
        struct Lit { Sample light, chroma; std::uint32_t material = 0; };
        std::vector<std::array<Lit, 5>> lit(patches.size()); // in its middle; -along, +along, -up, +up
        std::for_each(std::execution::par, patches.begin(), patches.end(), [&](Patch& p) {
            auto& own = lit[static_cast<std::size_t>(&p - patches.data())];
            const std::vector<std::uint32_t> near_by = around(p.at);
            const auto look = [&](const P3& at, const P3& out, Lit& to) { // the face there: near, and turned the same way (a wall of ivy has two back to back)
                float best = .35f;
                for (const auto k : near_by) {
                    const Face& q = all[k]; P3 s{}, off{};
                    for (std::size_t r = 0; r < 3; ++r) s[r] = at[r] - q.p[r];
                    const float ee = dot(q.e, q.e), ef = dot(q.e, q.f), ff = dot(q.f, q.f), se = dot(s, q.e), sf = dot(s, q.f), whole = std::max(ee * ff - ef * ef, 1e-12f);
                    float u = std::clamp((ff * se - ef * sf) / whole, 0.f, 1.f), v = std::clamp((ee * sf - ef * se) / whole, 0.f, 1.f);
                    if (const float over = u + v; over > 1.f) { u /= over; v /= over; }
                    for (std::size_t r = 0; r < 3; ++r) off[r] = s[r] - u * q.e[r] - v * q.f[r];
                    const float far_ = std::sqrt(dot(off, off)) + .15f * (1.f - dot(q.n, out));
                    if (far_ >= best) continue;
                    best = far_;
                    const auto& g = map.geometry;
                    const assets::SkateVertex* c[3]{&g.vertices[g.indices[q.first]], &g.vertices[g.indices[q.first + 1]], &g.vertices[g.indices[q.first + 2]]};
                    const auto uv = [&](int i) { return (1.f - u - v) * std::abs(c[0]->lightmap_uv[i]) + u * std::abs(c[1]->lightmap_uv[i]) + v * std::abs(c[2]->lightmap_uv[i]); };
                    to.material = c[0]->material; to.light.texture = map.materials[to.material - 1].textures[1]; to.light.u = to.chroma.u = uv(0); to.light.v = to.chroma.v = uv(1); to.chroma.texture = 0;
                    if (const auto& m = map.materials[to.material - 1]; m.retail) if (const auto* b = m.retail->binding("chromaticity")) to.chroma.texture = b->texture;
                }
            };
            look(p.at, p.out, own[0]);
            if (!own[0].light.texture) return;
            // how far the hedge has fallen away 4, 8 .. 24 cm to each side (9: it has ended)
            float fall[4][7]{};
            for (int side = 0; side < 4; ++side) for (int i = 1; i < 7; ++i) {
                const P3& way = side < 2 ? p.along : p.up; const float s = (side % 2 ? .04f : -.04f) * static_cast<float>(i);
                fall[side][i] = down({p.at[0] + way[0] * s + p.out[0] * lift, p.at[1] + way[1] * s + p.out[1] * lift, p.at[2] + way[2] * s + p.out[2] * lift}, p.out, near_by) - lift;
            }
            std::array<float, 2> lean{}; std::uint32_t ways = 0;
            for (int axis = 0; axis < 2; ++axis) {
                const float l = fall[2 * axis][2], r = fall[2 * axis + 1][2];
                if (l * r < 0.f && std::max(std::abs(l), std::abs(r)) < .2f) lean[static_cast<std::size_t>(axis)] = std::clamp((r < 0.f ? -1.f : 1.f) * std::min(std::abs(l), std::abs(r)) / .08f, -1.2f, 1.2f);
            }
            for (int side = 0; side < 4; ++side) {
                const float slope = lean[static_cast<std::size_t>(side / 2)] * (side % 2 ? 1.f : -1.f);
                int edge = 0;
                for (int i = 6; i > 0; --i) if (fall[side][i] - .04f * static_cast<float>(i) * slope > .10f) edge = i;
                const float begin = edge ? std::max(.04f * static_cast<float>(edge) - .07f, 0.f) : 0.f, sharp = edge ? 15.f * .55f : std::clamp(2.f * (fall[side][6] - .24f * slope) / (.24f * .24f), 0.f, 14.f * .55f);
                const auto from = static_cast<std::uint32_t>(std::lround(begin / .02f)), how = static_cast<std::uint32_t>(std::lround(sharp / .55f));
                ways |= (from | how << 4) << (8 * side);
                // the light a quarter of a metre to that side, round the edge if there is one
                const float b = static_cast<float>(from) * .02f, k = std::max(static_cast<float>(how) * .55f, 1e-3f), past = std::max(.25f - b, 0.f), g = std::min(k * past, 1.7f), on = past - g / k;
                const float to = b + std::sin(g) / k + on * std::cos(g), under = (1.f - std::cos(g)) / k + on * std::sin(g) + .25f * slope, sign = side % 2 ? 1.f : -1.f;
                const P3& way = side < 2 ? p.along : p.up; P3 at{}, out{};
                for (std::size_t r = 0; r < 3; ++r) { at[r] = p.at[r] + way[r] * sign * to - p.out[r] * under; out[r] = p.out[r] * std::cos(g) + way[r] * sign * std::sin(g); }
                look(at, out, own[static_cast<std::size_t>(side) + 1]);
            }
            p.ways = p.hang ? 0u : ways;
            const auto half = [](float x) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(std::clamp(x / 1.25f, -1.f, 1.f) * 32767.f)))); };
            p.lean = p.hang ? 0u : half(lean[0]) | half(lean[1]) << 16;
        });
        std::map<std::uint32_t, std::vector<Sample*>> pages; // each lightmap is unpacked once
        for (auto& five : lit) for (auto& l : five) for (Sample* one : {&l.light, &l.chroma}) if (one->texture && one->texture <= map.textures.size()) pages[one->texture].push_back(one);
        std::for_each(std::execution::par, pages.begin(), pages.end(), [&](const auto& page) {
            std::vector<std::uint8_t> rgba; std::uint32_t w = 0, h = 0;
            try { if (!blend_export::texture_pixels(map.textures[page.first - 1], nullptr, rgba, w, h) || rgba.size() < std::size_t{w} * h * 4) return; } catch (const std::exception&) { return; }
            for (Sample* l : page.second) {
                const float x = std::clamp(l->u, 0.f, 1.f) * static_cast<float>(w) - .5f, y = std::clamp(l->v, 0.f, 1.f) * static_cast<float>(h) - .5f, x0 = std::floor(x), y0 = std::floor(y);
                for (std::size_t k = 0; k < 4; ++k) for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) {
                    const auto column = static_cast<std::size_t>(std::clamp(static_cast<int>(x0) + i, 0, static_cast<int>(w) - 1)), row = static_cast<std::size_t>(std::clamp(static_cast<int>(y0) + j, 0, static_cast<int>(h) - 1));
                    l->colour[k] += static_cast<float>(rgba[(row * w + column) * 4 + k]) * (i ? x - x0 : 1.f - x + x0) * (j ? y - y0 : 1.f - y + y0);
                }
                l->read = true;
            }
        });
        std::map<std::uint32_t, std::vector<std::uint8_t>> ramps; // Skate 1's: the colour of each level of its grey lightmaps, 32 texels
        const auto bright = [](const P3& c) { return .2126f * c[0] + .7152f * c[1] + .0722f * c[2]; };
        // The light as a colour is multiplied by it, 0..255 (map.frag host_foreign_lightmap: the older cities keep four grey lightmaps in one, and their light can pass 1: halved here)
        const auto light_of = [&](const Lit& l, std::uint32_t& how) {
            const auto& m = map.materials[l.material - 1]; const auto& c = l.light.colour; P3 out{c[0], c[1], c[2]}; how = 255u;
            const auto* channel = m.retail ? m.retail->parameter(assets::kSkate2LightmapChannel) : nullptr;
            if (channel && !channel->values.empty() && channel->values.front().size() == 1 && channel->values.front()[0] >= '0' && channel->values.front()[0] <= '3') {
                const float grey = channel->values.front()[0] == '3' ? (c[0] + c[1] + c[2]) / 3.f : c[static_cast<std::size_t>(channel->values.front()[0] - '0')];
                const auto* ramp = m.retail->parameter("__skate1_ramp"); const auto id = ramp && !ramp->values.empty() ? static_cast<std::uint32_t>(std::strtoul(ramp->values.front().c_str(), nullptr, 10)) : 0u;
                if (id && id <= map.textures.size()) { // Skate 1: what its program multiplies the picture by, on the screen
                    auto [it, fresh] = ramps.try_emplace(id); std::uint32_t w = 0, h = 0;
                    if (fresh) try { if (!blend_export::texture_pixels(map.textures[id - 1], nullptr, it->second, w, h) || w < 32) it->second.clear(); } catch (const std::exception&) { it->second.clear(); }
                    if (it->second.size() >= 128) {
                        const float x = std::clamp(grey / 255.f * 32.f - .5f, 0.f, 31.f); const auto a = static_cast<std::size_t>(x), b = std::min<std::size_t>(a + 1, 31); const float t = x - static_cast<float>(a);
                        const auto at = [&](std::size_t k) { return static_cast<float>(it->second[a * 4 + k]) * (1.f - t) + static_cast<float>(it->second[b * 4 + k]) * t; };
                        for (std::size_t k = 0; k < 3; ++k) out[k] = at(k) * (at(3) / 255.f * 4.f) * (.5f / 1.41f);
                        how = 253u;
                    }
                }
                if (how == 255u) { for (std::size_t k = 0; k < 3; ++k) out[k] = grey * std::sqrt((l.chroma.read ? l.chroma.colour[k] / 255.f : 1.f) * 4.5f) * .5f; how = 254u; }
            }
            if (const auto it = tint.find(l.material); it != tint.end()) for (std::size_t k = 0; k < 3; ++k) out[k] *= it->second[k];
            return out;
        };
        for (std::size_t n = 0; n < patches.size(); ++n) {
            Patch& p = patches[n]; const auto& five = lit[n];
            if (!five[0].light.read) { p.ways = p.lean = p.light = p.beside = 0; continue; }
            std::uint32_t how = 0, same = 0; const P3 here = light_of(five[0], how);
            if (how != 255u && bright(here) < 9.f) { p.buried = true; p.light = p.beside = 0; continue; }
            p.light = how << 24; p.beside = 0;
            for (std::size_t k = 0; k < 3; ++k) p.light |= static_cast<std::uint32_t>(std::lround(std::clamp(here[k], 0.f, 255.f))) << (8 * k);
            for (std::size_t side = 0; side < 4; ++side) {
                float share = five[side + 1].light.read ? std::clamp(bright(light_of(five[side + 1], same)) / std::max(bright(here), 4.f), 0.f, 1.6f) : 1.f;
                if (side == 2 && !p.top && (p.ways >> 20 & 15u) == 15u) share *= .55f; // (the foot of a hedge is dark)
                p.beside |= static_cast<std::uint32_t>(std::lround(share * 128.f)) << (8 * side);
            }
        }
    }

private:
    struct Face { P3 p{}, e{}, f{}, n{}; std::size_t first = 0; };
    static constexpr float lift = .20f; // m over the hedge the probes start at
    const assets::SkateMap& map;
    const std::unordered_map<std::uint32_t, P3>& tint;
    std::vector<Face> all;
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> grid; // 1 m squares

    static float dot(const P3& a, const P3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
    static P3 cross(const P3& a, const P3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
    static int cell(float a) { return static_cast<int>(std::floor(a)); }
    static std::uint64_t key(int x, int z) { return static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32 | static_cast<std::uint32_t>(z); }
    std::vector<std::uint32_t> around(const P3& at) const { // the faces within half a metre and a little more
        std::vector<std::uint32_t> found;
        for (int x = cell(at[0] - .5f); x <= cell(at[0] + .5f); ++x) for (int z = cell(at[2] - .5f); z <= cell(at[2] + .5f); ++z)
            if (const auto it = grid.find(key(x, z)); it != grid.end()) found.insert(found.end(), it->second.begin(), it->second.end());
        std::sort(found.begin(), found.end()); found.erase(std::unique(found.begin(), found.end()), found.end());
        return found;
    }
    float down(const P3& from, const P3& out, const std::vector<std::uint32_t>& faces) const { // from there against `out` to the first face, 9.2 m where there is none
        const P3 way{-out[0], -out[1], -out[2]}; float first = 9.f + lift;
        for (const auto k : faces) {
            const Face& q = all[k]; const P3 h = cross(way, q.f); const float det = dot(q.e, h);
            if (std::abs(det) < 1e-9f) continue;
            const P3 s{from[0] - q.p[0], from[1] - q.p[1], from[2] - q.p[2]}; const float u = dot(s, h) / det;
            if (u < -.002f || u > 1.002f) continue;
            const P3 c = cross(s, q.e); const float v = dot(way, c) / det, w = dot(q.f, c) / det;
            if (v >= -.002f && u + v <= 1.004f && w > 0.f) first = std::min(first, w);
        }
        return first;
    }
};
} // namespace skate3::viewer::grown_plants
