// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Grass, flowers and small plants for any square of ground, worked out when asked: a whole map of them does not fit in memory.
// A cell is [cx, cx+1) x [cz, cz+1) cell sizes. Each rule lays a world-wide jittered lattice over the ground triangles (per_m2 = plants a
// square metre seen from above, inside a drift if patchy), so a cell depends on nothing that was asked before and no border shows.
// patchy > 0: about that share of the ground stays bare; drifts are about patch_size across, one model each. Rules with the same seed,
// patchy and patch_size share their drifts. range is for whoever draws the plants.
// out: grouped by rule, in the rules' order; in a group, order rises evenly, so its first share q is an even thinning.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <execution>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace skate3::viewer::grown_plants {
struct GroundTriangle { float p[3][3]; float uv[3][2]; float light[3][2]; std::uint32_t material; std::uint8_t kind; };
struct CoverRule { std::uint32_t ground_kinds; std::vector<std::uint32_t> models; float per_m2, scale, patchy, patch_size, range, edge, min_up; std::uint32_t seed; };
struct CoverPlant { float x, y, z, yaw, scale, order; float up[3]; float uv[2], light[2]; std::uint32_t material, model; };

// How a blade of grass can be drawn with a copy of its lawn's own material, by that material's shader. 1: by the slim grass shader too; 2: by the general one alone; 0: not at all (earth or a
// second picture is painted over it, by a uv a blade has not got). The parks and cities added later (every DLC map, Industrial, Skate 2's) have no lawn of the first kind.
inline int blades_on(std::string_view shader) {
    if (shader == "environmentsimple.default" || shader.starts_with("model_")) return 1;
    return shader == "environment.default" || shader == "environmentsimple.diffuse" ? 2 : 0;
}

inline constexpr std::uint8_t cover_print = 9, cover_water = 30; // the game's flat printed flowers (taken out: what grows there stands on the ground under them); water

class CoverField {
public:
    // Triangles of kinds no rule names are kept only where they lie over ground (they shade it out); give paving, decks and the rest too.
    CoverField(std::vector<GroundTriangle> in, std::vector<CoverRule> rules, float cell_size) : rules_(std::move(rules)), size_(cell_size) {
        std::uint32_t wanted = 0;
        for (const auto& r : rules_) wanted |= r.ground_kinds;
        wanted_ = wanted;
        // ---- ground, and of the rest only what could lie over it (seen in coarse squares first: a map is mostly neither)
        struct Heights { float low = 1e30f, high = -1e30f; };
        std::unordered_map<std::uint64_t, Heights> heights;
        Tri t;
        for (const auto& g : in)
            if (has(wanted, g.kind) && make(g, t))
                over_squares(t, square, [&](std::uint64_t k) {
                    auto& h = heights[k];
                    h.low = std::min({h.low, g.p[0][1], g.p[1][1], g.p[2][1]});
                    h.high = std::max({h.high, g.p[0][1], g.p[1][1], g.p[2][1]});
                });
        std::vector<Tri> all;
        Grid grid;
        for (const auto& g : in) {
            if (!make(g, t)) continue;
            const float low = std::min({g.p[0][1], g.p[1][1], g.p[2][1]}), high = std::max({g.p[0][1], g.p[1][1], g.p[2][1]});
            const bool ground = has(wanted, g.kind);
            bool near = false;
            over_squares(t, square, [&](std::uint64_t k) {
                const auto it = heights.find(k);
                if (it == heights.end() || (!ground && (high < it->second.low - level || low > it->second.high + room_over(g.kind)))) return;
                grid[k].push_back(static_cast<std::uint32_t>(all.size()));
                near = true;
            });
            if (near) all.push_back(t);
        }
        std::vector<GroundTriangle>().swap(in);
        // ---- for each ground triangle, what lies over some of it
        std::vector<std::vector<std::uint32_t>> above(all.size());
        in_pieces(all.size(), [&](std::size_t, std::size_t from, std::size_t to) {
            std::vector<std::uint32_t> seen(all.size(), 0);
            for (auto i = static_cast<std::uint32_t>(from); i < to; ++i) {
                if (!has(wanted, all[i].kind)) continue;
                over_squares(all[i], square, [&](std::uint64_t k) {
                    const auto it = grid.find(k);
                    if (it == grid.end()) return;
                    for (const auto c : it->second) {
                        if (c == i || seen[c] == i + 1) continue;
                        seen[c] = i + 1;
                        if (lies_over(all[i], all[c])) above[i].push_back(c);
                    }
                });
            }
        });
        // ---- keep the ground and what lies over it; the numbers keep their order
        std::vector<char> keep(all.size(), 0);
        for (std::size_t i = 0; i < all.size(); ++i)
            if (has(wanted, all[i].kind)) { keep[i] = 1; for (const auto c : above[i]) keep[c] = 1; }
        std::vector<std::uint32_t> now(all.size(), 0);
        for (std::size_t i = 0; i < all.size(); ++i)
            if (keep[i]) { now[i] = static_cast<std::uint32_t>(tris_.size()); tris_.push_back(all[i]); }
        over_start_.push_back(0);
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (!keep[i]) continue;
            for (const auto c : above[i]) over_.push_back(now[c]);
            over_start_.push_back(static_cast<std::uint32_t>(over_.size()));
        }
        for (auto& [k, list] : grid) {
            std::size_t n = 0;
            for (const auto i : list) if (keep[i]) list[n++] = now[i];
            list.resize(n);
        }
        tris_.shrink_to_fit(); over_.shrink_to_fit();
        for (std::uint32_t i = 0; i < tris_.size(); ++i)
            if (has(wanted, tris_[i].kind)) over_squares(tris_[i], size_, [&](std::uint64_t k) { auto& c = cells_[k]; c.tris.push_back(i); c.kinds |= 1u << tris_[i].kind; });
        // ---- where each set of kinds ends
        for (const auto& r : rules_) {
            if (!(r.edge > 0.f)) { mask_of_.push_back(-1); continue; }
            std::size_t m = 0;
            while (m < masks_.size() && masks_[m].first != r.ground_kinds) ++m;
            if (m == masks_.size()) masks_.push_back({r.ground_kinds, 0.f});
            masks_[m].second = std::max(masks_[m].second, r.edge);
            mask_of_.push_back(static_cast<int>(m));
        }
        for (std::size_t m = 0; m < masks_.size(); ++m) borders(m, grid);
        for (auto& [k, c] : cells_) c.tris.shrink_to_fit();
    }

    void cell(int cx, int cz, std::vector<CoverPlant>& out, float above = -1.f, float up_to = 1e9f) const { // (of the rules whose range lies in between)
        out.clear();
        const auto found = cells_.find(key(cx, cz));
        if (found == cells_.end()) return;
        const Cell& here = found->second;
        const float left = static_cast<float>(cx) * size_, top = static_cast<float>(cz) * size_;
        // what every rule needs of a triangle: its box within the cell, what lies over it there, and in which eighths of the cell
        std::vector<Piece> pieces;
        std::vector<Over> over;
        pieces.reserve(here.tris.size());
        const float part = static_cast<float>(sub) / size_;
        const auto eighth = [&](float q, float from) { return std::clamp(static_cast<int>((q - from) * part), 0, sub - 1); };
        const auto eighths = [&](const Box& b) { // a bit for each the box reaches
            const std::uint64_t row = (2u << eighth(b.x1, left)) - (1u << eighth(b.x0, left));
            std::uint64_t bits = 0;
            for (int k = eighth(b.z0, top); k <= eighth(b.z1, top); ++k) bits |= row << (k * sub);
            return bits;
        };
        for (const auto t : here.tris) {
            Box box = box_of(tris_[t]).cut({left, top, left + size_, top + size_});
            if (box.empty()) continue;
            Piece piece{box, t, static_cast<std::uint32_t>(over.size()), 0, 0, eighths(box)};
            for (auto i = over_start_[t]; i < over_start_[t + 1]; ++i) {
                const Box b = box_of(tris_[over_[i]]).cut(box);
                if (b.empty()) continue;
                over.push_back({b, over_[i]});
                piece.shaded |= eighths(b);
            }
            piece.end = static_cast<std::uint32_t>(over.size());
            pieces.push_back(piece);
        }
        std::vector<Drift> drifts;
        std::vector<std::uint32_t> near[sub * sub]; // the drifts that reach each eighth
        for (std::size_t ri = 0; ri < rules_.size(); ++ri) {
            const CoverRule& rule = rules_[ri];
            if (rule.models.empty() || !(rule.per_m2 > 0.f) || !(rule.ground_kinds & here.kinds) || !(rule.range > above && rule.range <= up_to)) continue;
            const int n = std::max(1, static_cast<int>(std::ceil(size_ * std::sqrt(rule.per_m2))));
            const float step = size_ / static_cast<float>(n);
            const auto chance = static_cast<std::uint32_t>(std::min(1.f, rule.per_m2 * step * step) * 65536.f);
            const std::uint64_t salt = mix(std::uint64_t{rule.seed} << 32 | (ri + 1));
            const bool patchy = rule.patchy > 0.f;
            const float wave = 4.f / std::max(rule.patch_size, .3f); // of the lobes of a drift's rim
            const std::uint64_t lobes = mix(rule.seed);
            std::uint64_t drifted = ~0ull;
            if (patchy) {
                find_drifts(rule, left, top, drifts);
                if (drifts.empty()) continue;
                drifted = 0;
                for (auto& list : near) list.clear();
                for (std::uint32_t d = 0; d < drifts.size(); ++d) {
                    const Drift& drift = drifts[d];
                    drifted |= eighths({drift.x - drift.hx, drift.z - drift.hz, drift.x + drift.hx, drift.z + drift.hz});
                    for (int k = eighth(drift.z - drift.hz, top); k <= eighth(drift.z + drift.hz, top); ++k)
                        for (int i = eighth(drift.x - drift.hx, left); i <= eighth(drift.x + drift.hx, left); ++i) near[k * sub + i].push_back(d);
                }
            }
            const Edges* edges = nullptr;
            if (const int m = mask_of_[ri]; m >= 0 && static_cast<std::size_t>(m) < here.edges.size() && !here.edges[m].segments.empty()) edges = &here.edges[m];
            const std::size_t first = out.size();
            for (const Piece& piece : pieces) {
                const Tri& tri = tris_[piece.tri];
                if (!(piece.reach & drifted) || !has(rule.ground_kinds, tri.kind) || tri.up[1] < rule.min_up) continue;
                const auto plant = [&](float x, float z, float u, float v, std::uint64_t h, std::uint32_t model) {
                    const Tri* on = &tri; const Piece* lies = &piece;
                    float y = tri.y(x, z); const float w = 1.f - u - v;
                    const int here_in = eighth(z, top) * sub + eighth(x, left);
                    if (tri.kind == cover_print) { // (the sheet itself is not drawn any more)
                        const float sheet = y; float a, b;
                        y = -1e30f;
                        for (const Piece& o : pieces) {
                            const Tri& g = tris_[o.tri];
                            if (g.kind == cover_print || g.up[1] < rule.min_up || !o.box.has(x, z) || !g.inside(x, z, a, b)) continue;
                            if (const float low = g.y(x, z); low > y && low < sheet + .1f && low > sheet - 1.2f) { y = low; on = &g; lies = &o; }
                        }
                        if (on == &tri) return;
                    }
                    for (int k = 0; k < 4; ++k) { // a clump is wide: where the ground breaks off or rises beside its foot it would stand in the air
                        const float px = x + (k == 0 ? brink : k == 1 ? -brink : 0.f), pz = z + (k == 2 ? brink : k == 3 ? -brink : 0.f);
                        float a, b, best = 1e30f;
                        if (on->inside(px, pz, a, b) || px < left || pz < top || px >= left + size_ || pz >= top + size_) continue;
                        const float want = on->y(px, pz);
                        for (const Piece& o : pieces)
                            if (const Tri& g = tris_[o.tri]; g.kind != cover_print && o.box.has(px, pz) && g.inside(px, pz, a, b)) best = std::min(best, std::abs(g.y(px, pz) - want));
                        if (best > .09f) return;
                    }
                    if (edges)
                        for (auto s = edges->start[here_in]; s < edges->start[here_in + 1]; ++s) {
                            const Segment& e = edges->segments[s];
                            const float a = std::clamp(((x - e.x) * e.dx + (z - e.z) * e.dz) * e.inverse, 0.f, 1.f), ax = e.x + a * e.dx - x, az = e.z + a * e.dz - z;
                            if (ax * ax + az * az < rule.edge * rule.edge && std::abs(e.y + a * e.dy - y) < .6f) return;
                        }
                    if (lies->shaded >> here_in & 1)
                        for (auto i = lies->first; i < lies->end; ++i)
                            if (over[i].box.has(x, z) && covers(over[i].tri, lies->tri, x, z, y, rule.ground_kinds)) return;
                    const std::uint64_t h2 = mix(h);
                    const auto mixed = [&](const float (&q)[3][2], int k) { return u * q[0][k] + v * q[1][k] + w * q[2][k]; };
                    out.push_back({x, y, z, static_cast<float>(h >> 48) * (6.2831853f / 65536.f), rule.scale * (.78f + .42f * unit(h2)), 0.f, {on->up[0], on->up[1], on->up[2]},
                        {mixed(tri.uv, 0), mixed(tri.uv, 1)}, {mixed(tri.light, 0), mixed(tri.light, 1)}, tri.material, patchy ? model : rule.models[(h2 >> 32) % rule.models.size()]});
                };
                const auto hash = [&](int i, int k) { return mix(salt ^ (std::uint64_t{static_cast<std::uint32_t>(i)} << 32 | static_cast<std::uint32_t>(k))); };
                const auto place = [&](int i, std::uint64_t h, int shift) { return (static_cast<float>(i) + static_cast<float>(h >> shift & 0xffff) / 65536.f) * step; };
                lattice(tri, piece.box, cx, cz, n, step, [&](int i, int k) {
                    const std::uint64_t h = hash(i, k);
                    if ((h & 0xffff) >= chance) return;
                    const float x = place(i, h, 16), z = place(k, h, 32);
                    float u, v;
                    if (!tri.inside(x, z, u, v)) return;
                    std::uint32_t model = 0;
                    if (patchy) {
                        float q = 1.69f; // (the rim reaches 1.3 radii)
                        for (const auto d : near[eighth(z, top) * sub + eighth(x, left)]) // where two meet, the nearer has the place: one kind there
                            if (const float other = drifts[d].out_from(x, z); other < q) { q = other; model = drifts[d].model; }
                        if (q >= 1.69f) return;
                        // 1 and more inside, down to 0 at the lobed rim, where it grows thinner
                        const float s = (1.f - std::sqrt(q) - .6f * (noise(x * wave, z * wave, lobes) - .5f)) * (1.f / .3f);
                        if (!(s > 0.f) || (s < 1.f && unit(mix(h ^ salt)) >= s)) return;
                    }
                    plant(x, z, u, v, h, model);
                });
            }
            const std::size_t count = out.size() - first;
            std::uint64_t dice = mix(salt ^ key(cx, cz));
            for (std::size_t k = count; k > 1; --k) { dice = mix(dice); std::swap(out[first + k - 1], out[first + static_cast<std::size_t>((dice >> 32) * k >> 32)]); }
            const float each = 1.f / static_cast<float>(std::max<std::size_t>(count, 1));
            for (std::size_t k = 0; k < count; ++k) out[first + k].order = (static_cast<float>(k) + .5f) * each;
        }
    }

    std::size_t memory() const {
        const auto bytes = [](const auto& v) { return v.capacity() * sizeof(v[0]); };
        std::size_t all = sizeof(*this) + bytes(tris_) + bytes(over_) + bytes(over_start_) + bytes(rules_) + bytes(masks_) + bytes(mask_of_);
        for (const auto& r : rules_) all += bytes(r.models);
        for (const auto& [k, c] : cells_) {
            all += sizeof(std::pair<const std::uint64_t, Cell>) + 3 * sizeof(void*) + bytes(c.tris) + bytes(c.edges);
            for (const auto& e : c.edges) all += bytes(e.start) + bytes(e.segments);
        }
        return all;
    }

private:
    static constexpr std::size_t shares = 64;
    template <class F> static void in_pieces(std::size_t n, F&& f) { // f(piece, from, to) on all cores: what the pieces make is joined in their order, so it is the same on any number of them
        std::array<std::size_t, shares> k{};
        for (std::size_t i = 0; i < shares; ++i) k[i] = i;
        std::for_each(std::execution::par, k.begin(), k.end(), [&](std::size_t i) { f(i, n * i / shares, n * (i + 1) / shares); });
    }
    static constexpr int sub = 8;                                      // a cell's border pieces are found by eighths of it
    static constexpr float brink = .25f;                               // how far out a clump must have ground under it
    static constexpr float square = 2.f, headroom = 2.5f, level = .02f; // (level: nearer in height than this is the same ground)
    struct Tri {
        float x[3], z[3], y0, gx, gz, bary[4], up[3], uv[3][2], light[3][2];
        std::uint32_t material;
        std::uint8_t kind;
        float y(float px, float pz) const { return y0 + gx * (px - x[0]) + gz * (pz - z[0]); }
        bool inside(float px, float pz, float& u, float& v) const {
            u = bary[0] * (px - x[2]) + bary[1] * (pz - z[2]); v = bary[2] * (px - x[2]) + bary[3] * (pz - z[2]);
            return u >= 0.f && v >= 0.f && u + v <= 1.f;
        }
    };
    struct Box {
        float x0, z0, x1, z1;
        Box cut(const Box& o) const { return {std::max(x0, o.x0), std::max(z0, o.z0), std::min(x1, o.x1), std::min(z1, o.z1)}; }
        bool empty() const { return !(x0 <= x1 && z0 <= z1); }
        bool has(float x, float z) const { return x >= x0 && x <= x1 && z >= z0 && z <= z1; }
    };
    static float room_over(std::uint8_t kind) { return kind == cover_water ? 1e9f : headroom; }
    static float least(const float (&v)[3]) { return std::min(v[0], std::min(v[1], v[2])); }
    static float most(const float (&v)[3]) { return std::max(v[0], std::max(v[1], v[2])); }
    static Box box_of(const Tri& t) { return {least(t.x), least(t.z), most(t.x), most(t.z)}; }
    struct Piece { Box box; std::uint32_t tri, first, end; std::uint64_t shaded, reach; }; // eighths: with something over them, reached by the box
    struct Over { Box box; std::uint32_t tri; };
    struct Segment { float x, z, dx, dz, y, dy, inverse; };
    struct Edges { std::vector<std::uint32_t> start; std::vector<Segment> segments; };
    struct Cell { std::vector<std::uint32_t> tris; std::vector<Edges> edges; std::uint32_t kinds = 0; };
    struct Drift {
        float x, z, hx, hz, xx, xz, zz; // the ellipse xx dx2 + 2 xz dx dz + zz dz2 = 1, and how far its rim reaches
        std::uint32_t model;
        float out_from(float px, float pz) const { // the ellipse's own measure, squared: 1 on it
            const float dx = px - x, dz = pz - z;
            return xx * dx * dx + 2.f * xz * dx * dz + zz * dz * dz;
        }
    };
    using Grid = std::unordered_map<std::uint64_t, std::vector<std::uint32_t>>;

    std::vector<CoverRule> rules_;
    std::uint32_t wanted_ = 0; // every kind something grows on
    float size_;
    std::vector<Tri> tris_;
    std::vector<std::uint32_t> over_start_, over_;
    std::unordered_map<std::uint64_t, Cell> cells_;
    std::vector<std::pair<std::uint32_t, float>> masks_; // kinds, the widest edge asked of them
    std::vector<int> mask_of_;                           // a rule's, -1: no edge

    static bool has(std::uint32_t mask, std::uint8_t kind) { return kind < 32 && (mask >> kind & 1u); }
    static std::uint64_t key(int x, int z) { return std::uint64_t{static_cast<std::uint32_t>(x)} << 32 | static_cast<std::uint32_t>(z); }
    static std::uint64_t mix(std::uint64_t v) {
        v += 0x9e3779b97f4a7c15ull; v = (v ^ (v >> 30)) * 0xbf58476d1ce4e5b9ull; v = (v ^ (v >> 27)) * 0x94d049bb133111ebull;
        return v ^ (v >> 31);
    }
    static float unit(std::uint64_t h) { return static_cast<float>(h & 0xffffff) / 16777216.f; }
    static int down(float q) { const int i = static_cast<int>(q); return i - (static_cast<float>(i) > q); } // floor, without the library call
    static float noise(float x, float z, std::uint64_t salt) { // 0..1, smooth
        const int i = down(x), k = down(z);
        const float u = x - static_cast<float>(i), v = z - static_cast<float>(k), a = u * u * (3 - 2 * u), b = v * v * (3 - 2 * v);
        const auto at = [&](int di, int dk) { return unit(mix(key(i + di, k + dk) ^ salt)); };
        const float near = at(0, 0) + (at(1, 0) - at(0, 0)) * a, far = at(0, 1) + (at(1, 1) - at(0, 1)) * a;
        return near + (far - near) * b;
    }

    static bool make(const GroundTriangle& g, Tri& t) { // false: stands on edge, or nonsense
        for (const auto& p : g.p) for (const float q : p) if (!(std::abs(q) < 1e5f)) return false;
        const float e1[3]{g.p[1][0] - g.p[0][0], g.p[1][1] - g.p[0][1], g.p[1][2] - g.p[0][2]}, e2[3]{g.p[2][0] - g.p[0][0], g.p[2][1] - g.p[0][1], g.p[2][2] - g.p[0][2]};
        const float d = e1[0] * e2[2] - e2[0] * e1[2];
        if (!(std::abs(d) > 2e-5f) || std::max(std::abs(e1[0]), std::abs(e2[0])) > 1000.f || std::max(std::abs(e1[2]), std::abs(e2[2])) > 1000.f) return false;
        for (int k = 0; k < 3; ++k) {
            t.x[k] = g.p[k][0]; t.z[k] = g.p[k][2];
            for (int r = 0; r < 2; ++r) { t.uv[k][r] = g.uv[k][r]; t.light[k][r] = g.light[k][r]; }
        }
        t.y0 = g.p[0][1]; t.gx = (e1[1] * e2[2] - e2[1] * e1[2]) / d; t.gz = (e2[1] * e1[0] - e1[1] * e2[0]) / d;
        const float det = (t.z[1] - t.z[2]) * (t.x[0] - t.x[2]) + (t.x[2] - t.x[1]) * (t.z[0] - t.z[2]);
        t.bary[0] = (t.z[1] - t.z[2]) / det; t.bary[1] = (t.x[2] - t.x[1]) / det; t.bary[2] = (t.z[2] - t.z[0]) / det; t.bary[3] = (t.x[0] - t.x[2]) / det;
        const float l = std::sqrt(t.gx * t.gx + 1.f + t.gz * t.gz);
        t.up[0] = -t.gx / l; t.up[1] = 1.f / l; t.up[2] = -t.gz / l;
        t.material = g.material; t.kind = g.kind;
        return true;
    }

    template <class F> static void over_squares(const Tri& t, float size, F&& f) {
        const auto at = [size](float q) { return static_cast<int>(std::floor(q / size)); };
        const Box b = box_of(t);
        for (int x = at(b.x0); x <= at(b.x1); ++x)
            for (int z = at(b.z0); z <= at(b.z1); ++z) f(key(x, z));
    }

    static bool lies_over(const Tri& a, const Tri& c) { // c covers some of a, from level with it to the headroom above
        float px[8], pz[8], qx[8], qz[8]; // a cut to c's outline, about a's first corner
        int n = 3;
        for (int k = 0; k < 3; ++k) { px[k] = a.x[k] - a.x[0]; pz[k] = a.z[k] - a.z[0]; }
        const float turn = (c.x[1] - c.x[0]) * (c.z[2] - c.z[0]) - (c.x[2] - c.x[0]) * (c.z[1] - c.z[0]) < 0.f ? -1.f : 1.f;
        for (int e = 0; e < 3 && n > 2; ++e) {
            const float ox = c.x[e] - a.x[0], oz = c.z[e] - a.z[0], dx = c.x[(e + 1) % 3] - c.x[e], dz = c.z[(e + 1) % 3] - c.z[e];
            int m = 0;
            for (int k = 0; k < n; ++k) {
                const int j = (k + 1) % n;
                const float here = turn * (dx * (pz[k] - oz) - dz * (px[k] - ox)), next = turn * (dx * (pz[j] - oz) - dz * (px[j] - ox));
                if (here >= 0.f) { qx[m] = px[k]; qz[m] = pz[k]; ++m; }
                if ((here >= 0.f) != (next >= 0.f)) { const float f = here / (here - next); qx[m] = px[k] + f * (px[j] - px[k]); qz[m] = pz[k] + f * (pz[j] - pz[k]); ++m; }
            }
            n = m;
            std::copy_n(qx, n, px); std::copy_n(qz, n, pz);
        }
        if (n < 3) return false;
        float area = 0.f, low = 1e30f, high = -1e30f;
        for (int k = 0; k < n; ++k) {
            const int j = (k + 1) % n;
            area += px[k] * pz[j] - px[j] * pz[k];
            const float x = px[k] + a.x[0], z = pz[k] + a.z[0], d = c.y(x, z) - a.y(x, z);
            low = std::min(low, d); high = std::max(high, d);
        }
        return std::abs(area) > 2e-4f && high >= -level && low < room_over(c.kind);
    }

    // Does c, over ground triangle t, take the place (x, y, z) from these kinds?
    bool covers(std::uint32_t c, std::uint32_t t, float x, float z, float y, std::uint32_t mask) const {
        const Tri& o = tris_[c];
        float u, v;
        if (!o.inside(x, z, u, v)) return false;
        const float d = o.y(x, z) - y;
        return o.kind != cover_print && d >= -level && d < room_over(o.kind) && (d > level || !has(mask, o.kind) || c < t); // (the same ground twice: the first one has it)
    }
    bool covered(std::uint32_t t, float x, float z, float y, std::uint32_t mask) const {
        for (auto i = over_start_[t]; i < over_start_[t + 1]; ++i)
            if (covers(over_[i], t, x, z, y, mask)) return true;
        return false;
    }

    // The border of a set of kinds: every edge of its ground, and of what lies over that, walked in short pieces; a piece with plantable
    // ground on one side only is border. Shared corners are not needed, so seams and T joints in the mesh leave no bare line.
    void borders(std::size_t m, const Grid& grid) {
        const std::uint32_t mask = masks_[m].first;
        const float reach = masks_[m].second;
        std::vector<char> walk(tris_.size(), 0);
        std::unordered_map<std::uint64_t, int> sides; // of edges between two clean triangles of the kinds: nothing to walk
        const auto edge_key = [&](const Tri& t, int e, int& side) {
            int a = e, b = (e + 1) % 3;
            const auto point = [&](int k) { return mix(mix(key(static_cast<int>(std::lround(t.x[k] * 1000.f)), static_cast<int>(std::lround(t.z[k] * 1000.f)))) + static_cast<std::uint64_t>(std::llround(t.y(t.x[k], t.z[k]) * 100.f))); };
            std::uint64_t pa = point(a), pb = point(b);
            if (pa > pb) { std::swap(pa, pb); std::swap(a, b); }
            const int o = 3 - a - b;
            side = (t.x[b] - t.x[a]) * (t.z[o] - t.z[a]) - (t.z[b] - t.z[a]) * (t.x[o] - t.x[a]) < 0.f ? 1 : 2;
            return mix(pa) ^ pb;
        };
        for (std::uint32_t i = 0; i < tris_.size(); ++i) {
            if (!has(mask, tris_[i].kind)) continue;
            walk[i] = 1;
            for (auto k = over_start_[i]; k < over_start_[i + 1]; ++k) walk[over_[k]] = 1;
            if (over_start_[i] != over_start_[i + 1]) continue;
            for (int e = 0; e < 3; ++e) { int side; const auto k = edge_key(tris_[i], e, side); sides[k] |= side; }
        }
        const auto plantable = [&](float x, float z, float low, float high) {
            const auto it = grid.find(key(static_cast<int>(std::floor(x / square)), static_cast<int>(std::floor(z / square))));
            if (it == grid.end()) return false;
            for (const auto t : it->second) {
                const Tri& g = tris_[t];
                float u, v;
                if (!has(wanted_, g.kind) || !g.inside(x, z, u, v)) continue;
                const float y = g.y(x, z);
                if (y >= low && y <= high && !covered(t, x, z, y, wanted_)) return true;
            }
            return false;
        };
        std::array<std::vector<std::pair<std::uint64_t, std::pair<int, Segment>>>, shares> by_piece; // (cell, (eighth, segment))
        const float part = size_ / sub;
        const auto put = [&](const Segment& s, auto& mine) {
            const auto at = [part](float q) { return static_cast<int>(std::floor(q / part)); };
            const float far = reach + part * .7072f;
            for (int gx = at(std::min(s.x, s.x + s.dx) - reach); gx <= at(std::max(s.x, s.x + s.dx) + reach); ++gx)
                for (int gz = at(std::min(s.z, s.z + s.dz) - reach); gz <= at(std::max(s.z, s.z + s.dz) + reach); ++gz) {
                    const float x = (static_cast<float>(gx) + .5f) * part, z = (static_cast<float>(gz) + .5f) * part;
                    const float a = std::clamp(((x - s.x) * s.dx + (z - s.z) * s.dz) * s.inverse, 0.f, 1.f), ax = s.x + a * s.dx - x, az = s.z + a * s.dz - z;
                    if (ax * ax + az * az > far * far) continue;
                    const int cx = static_cast<int>(std::floor(static_cast<float>(gx) / sub)), cz = static_cast<int>(std::floor(static_cast<float>(gz) / sub));
                    if (cells_.count(key(cx, cz))) mine.push_back({key(cx, cz), {(gz - cz * sub) * sub + gx - cx * sub, s}});
                }
        };
        in_pieces(tris_.size(), [&](std::size_t piece, std::size_t first, std::size_t end) { for (std::size_t i = first; i < end; ++i) {
            if (!walk[i]) continue;
            const Tri& t = tris_[i];
            const bool own = has(mask, t.kind);
            for (int e = 0; e < 3; ++e) {
                if (own) { int side; const auto it = sides.find(edge_key(t, e, side)); if (it != sides.end() && it->second == 3) continue; }
                const float x = t.x[e], z = t.z[e], dx = t.x[(e + 1) % 3] - x, dz = t.z[(e + 1) % 3] - z, length = std::hypot(dx, dz);
                if (length < 1e-4f) continue;
                const float y = t.y(x, z), dy = t.y(x + dx, z + dz) - y, nx = -dz / length * .02f, nz = dx / length * .02f;
                const int pieces = static_cast<int>(std::ceil(length / .2f));
                int from = -1, run = std::max(1, static_cast<int>(1.f / (length / static_cast<float>(pieces)))); // (segments of about 1 m at most)
                for (int k = 0; k <= pieces; ++k) {
                    bool border = false;
                    for (const float inner : {.03f, .5f, .97f}) {
                        if (k == pieces || border) break;
                        const float a = (static_cast<float>(k) + inner) / static_cast<float>(pieces), px = x + a * dx, pz = z + a * dz, py = y + a * dy;
                        // (over the ground, an edge looks down for it)
                        const float low = own ? py - .2f : py - headroom - level, high = own ? py + .2f : py + level;
                        border = plantable(px + nx, pz + nz, low, high) != plantable(px - nx, pz - nz, low, high);
                    }
                    if (from >= 0 && (!border || k - from >= run)) {
                        const float a = static_cast<float>(from) / static_cast<float>(pieces), b = static_cast<float>(k) / static_cast<float>(pieces), sx = dx * (b - a), sz = dz * (b - a);
                        put({x + a * dx, z + a * dz, sx, sz, y + a * dy, dy * (b - a), 1.f / (sx * sx + sz * sz)}, by_piece[piece]);
                        from = -1;
                    }
                    if (border && from < 0) from = k;
                }
            }
        } });
        std::unordered_map<std::uint64_t, std::vector<std::pair<int, Segment>>> found; // cell -> (eighth, segment)
        for (const auto& mine : by_piece) for (const auto& [k, s] : mine) found[k].push_back(s);
        for (auto& [k, list] : found) {
            Cell& c = cells_[k];
            c.edges.resize(masks_.size());
            Edges& e = c.edges[m];
            std::stable_sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            e.start.assign(sub * sub + 1, 0);
            for (const auto& [eighth, s] : list) ++e.start[eighth + 1];
            for (int i = 0; i < sub * sub; ++i) e.start[i + 1] += e.start[i];
            e.segments.reserve(list.size());
            for (const auto& [eighth, s] : list) e.segments.push_back(s);
        }
    }

    // One drift to a square of a world-wide grid, somewhere in it: an ellipse with a lobed rim.
    void find_drifts(const CoverRule& rule, float left, float top, std::vector<Drift>& out) const {
        out.clear();
        const float bare = std::clamp(rule.patchy, .01f, .98f), r0 = std::max(rule.patch_size, .3f) * .5f * 1.17f; // (1.17: its thin rim)
        const float apart = r0 * std::sqrt(3.14159f / -std::log(bare)), reach = r0 * 2.4f;
        const std::uint64_t salt = mix(std::uint64_t{rule.seed} + 0x5eed);
        for (int a = down((left - reach) / apart); a <= down((left + size_ + reach) / apart); ++a)
            for (int b = down((top - reach) / apart); b <= down((top + size_ + reach) / apart); ++b) {
                const std::uint64_t h = mix(key(a, b) ^ salt);
                const float x = (static_cast<float>(a) + .1f + .8f * unit(h)) * apart, z = (static_cast<float>(b) + .1f + .8f * unit(h >> 32)) * apart;
                if (x + reach < left || x - reach > left + size_ || z + reach < top || z - reach > top + size_) continue;
                const std::uint64_t h2 = mix(h), h3 = mix(h2);
                const float r = r0 * std::sqrt(.4f + 1.2f * unit(h2)), angle = unit(h2 >> 32) * 3.14159f, stretch = std::sqrt(1.f + unit(h3));
                const float c = std::cos(angle), s = std::sin(angle), wide = r * stretch, narrow = r / stretch;
                const float hx = 1.3f * std::sqrt(wide * wide * c * c + narrow * narrow * s * s), hz = 1.3f * std::sqrt(wide * wide * s * s + narrow * narrow * c * c);
                if (x + hx < left || x - hx > left + size_ || z + hz < top || z - hz > top + size_) continue;
                const float ia = 1.f / (wide * wide), ib = 1.f / (narrow * narrow);
                out.push_back({x, z, hx, hz, c * c * ia + s * s * ib, c * s * (ia - ib), s * s * ia + c * c * ib, rule.models[(h3 >> 32) % rule.models.size()]});
            }
    }

    // Calls f(i, k) for every lattice square of the cell that the triangle reaches within the box.
    template <class F> static void lattice(const Tri& t, const Box& box, int cx, int cz, int n, float step, F&& f) {
        const float left = static_cast<float>(cx) * step * static_cast<float>(n), top = static_cast<float>(cz) * step * static_cast<float>(n);
        const float per = 1.f / step;
        const int from = std::max(0, down((box.z0 - top) * per)), to = std::min(n - 1, down((box.z1 - top) * per));
        struct Side { float x, z, slope, south, north; } sides[3];
        int count = 0;
        for (int e = 0; e < 3; ++e) { // (a level edge's ends belong to the other two)
            const float px = t.x[e], pz = t.z[e], qx = t.x[(e + 1) % 3], qz = t.z[(e + 1) % 3];
            if (std::abs(qz - pz) > 1e-6f) sides[count++] = {px, pz, (qx - px) / (qz - pz), std::min(pz, qz), std::max(pz, qz)};
        }
        for (int k = from; k <= to; ++k) {
            const float a = top + static_cast<float>(k) * step, b = a + step;
            float lo = 1e30f, hi = -1e30f;
            for (int e = 0; e < count; ++e) { // the triangle's width within this row
                const Side& side = sides[e];
                const float from_z = std::max(a, side.south), to_z = std::min(b, side.north);
                if (from_z > to_z) continue;
                const float u = side.x + (from_z - side.z) * side.slope, v = side.x + (to_z - side.z) * side.slope;
                lo = std::min(lo, std::min(u, v)); hi = std::max(hi, std::max(u, v));
            }
            lo = std::max(lo, box.x0); hi = std::min(hi, box.x1);
            if (lo > hi) continue;
            const int first = std::max(0, down((lo - left) * per)), last = std::min(n - 1, down((hi - left) * per));
            for (int i = first; i <= last; ++i) f(cx * n + i, cz * n + k);
        }
    }
};
} // namespace skate3::viewer::grown_plants
