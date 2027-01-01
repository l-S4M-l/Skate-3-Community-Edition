// SPDX-License-Identifier: GPL-3.0-only
// HOST: half-edge collapse simplification with plane quadrics, for map packs' levels of detail (mesh_simplify.hpp).
#include "skate3/assets/mesh_simplify.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <unordered_map>

namespace skate3::assets::simplify {
namespace {

using V3 = std::array<double, 3>;
V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
double dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
double length(const V3& a) { return std::sqrt(dot(a, a)); }

// A symmetric 4 x 4 quadric (its 10 distinct terms): the sum of squared distances to a set of planes.
struct Quadric {
    double a2{}, ab{}, ac{}, ad{}, b2{}, bc{}, bd{}, c2{}, cd{}, d2{};
    void add_plane(double a, double b, double c, double d) {
        a2 += a * a; ab += a * b; ac += a * c; ad += a * d; b2 += b * b; bc += b * c; bd += b * d; c2 += c * c; cd += c * d; d2 += d * d;
    }
    Quadric& operator+=(const Quadric& q) {
        a2 += q.a2; ab += q.ab; ac += q.ac; ad += q.ad; b2 += q.b2; bc += q.bc; bd += q.bd; c2 += q.c2; cd += q.cd; d2 += q.d2;
        return *this;
    }
    double error(const V3& p) const {
        const double x = p[0], y = p[1], z = p[2];
        return a2 * x * x + 2 * ab * x * y + 2 * ac * x * z + 2 * ad * x + b2 * y * y + 2 * bc * y * z + 2 * bd * y + c2 * z * z + 2 * cd * z + d2;
    }
};

// Triangles a collapse may gather at one vertex: each later collapse there walks them all, against each other (a zone's packing hung on it).
constexpr std::size_t kMostAround = 128;

struct Collapse {
    double cost;
    std::uint32_t from, to;
    std::uint32_t from_version, to_version;
    bool operator<(const Collapse& o) const { return cost > o.cost; } // (a min-heap in std::priority_queue)
};

} // namespace

Result simplify(std::span<const std::array<float, 3>> positions, std::span<const std::uint32_t> indices, std::span<const std::uint8_t> locked_by_id,
                std::size_t target_triangles, double max_error, std::span<const Corner> corners, double max_slide) {
    Result result;
    // the triangles by local vertex ids, and by points: with corners given, the vertices at one position are one point
    std::unordered_map<std::uint32_t, std::uint32_t> local;
    std::vector<std::uint32_t> global;
    std::vector<std::array<std::uint32_t, 3>> tris;
    tris.reserve(indices.size() / 3);
    for (std::size_t t = 0; t + 2 < indices.size(); t += 3) {
        std::array<std::uint32_t, 3> tri{};
        for (std::size_t k = 0; k < 3; ++k) {
            const auto [it, added] = local.try_emplace(indices[t + k], static_cast<std::uint32_t>(global.size()));
            if (added) global.push_back(indices[t + k]);
            tri[k] = it->second;
        }
        tris.push_back(tri);
    }
    auto wedges = tris; // the same triangles by vertex
    std::vector<V3> pos;
    std::vector<std::uint8_t> locked;
    {
        std::map<std::array<float, 3>, std::uint32_t> at;
        std::vector<std::uint32_t> point_of(global.size());
        for (std::size_t v = 0; v < global.size(); ++v) {
            const auto& p = positions[global[v]];
            auto point = static_cast<std::uint32_t>(pos.size());
            if (!corners.empty()) point = at.try_emplace(p, point).first->second;
            if (point == pos.size()) {
                pos.push_back({p[0], p[1], p[2]});
                locked.push_back(0);
            }
            point_of[v] = point;
            if (global[v] < locked_by_id.size() && locked_by_id[global[v]]) locked[point] = 1;
        }
        for (auto& tri : tris)
            for (auto& v : tri) v = point_of[v];
    }
    const std::size_t n = pos.size();
    std::vector<std::uint8_t> removed(n), border(n);
    std::vector<std::uint32_t> version(n);
    const auto corner = [&](std::uint32_t wedge) -> const Corner& { return corners[global[wedge]]; };
    std::vector<std::uint8_t> alive(tris.size(), 1);
    std::vector<std::vector<std::uint32_t>> around(n); // the triangles at each vertex (dead ones dropped lazily)
    std::vector<Quadric> q(n);
    std::vector<V3> facing(tris.size()); // each triangle's own unit normal as given: no collapse may turn one far from it
    std::size_t living = 0;
    for (std::uint32_t t = 0; t < tris.size(); ++t) {
        const auto& tri = tris[t];
        if (tri[0] == tri[1] || tri[1] == tri[2] || tri[0] == tri[2]) { alive[t] = 0; continue; }
        const V3 nrm = cross(sub(pos[tri[1]], pos[tri[0]]), sub(pos[tri[2]], pos[tri[0]]));
        const double len = length(nrm);
        for (const auto v : tri) around[v].push_back(t);
        ++living;
        if (len <= 1e-12) continue;
        const V3 u{nrm[0] / len, nrm[1] / len, nrm[2] / len};
        facing[t] = u;
        Quadric k;
        k.add_plane(u[0], u[1], u[2], -dot(u, pos[tri[0]]));
        for (const auto v : tri) q[v] += k;
    }
    // open edges and seams keep their line: a plane stands on each
    {
        struct Side { std::uint32_t count{}, tri{}, a{}, b{}; bool seam{}; };
        std::map<std::pair<std::uint32_t, std::uint32_t>, Side> edges;
        for (std::uint32_t t = 0; t < tris.size(); ++t) {
            if (!alive[t]) continue;
            for (std::size_t k = 0; k < 3; ++k) {
                auto a = tris[t][k], b = tris[t][(k + 1) % 3], wa = wedges[t][k], wb = wedges[t][(k + 1) % 3];
                if (a > b) { std::swap(a, b); std::swap(wa, wb); }
                auto& e = edges[{a, b}];
                if (e.count++ == 0) { e.tri = t; e.a = wa; e.b = wb; }
                else if (!corners.empty() && (corner(e.a).uv != corner(wa).uv || corner(e.b).uv != corner(wb).uv || corner(e.a).light != corner(wa).light || corner(e.b).light != corner(wb).light)) e.seam = true;
            }
        }
        for (const auto& [key, e] : edges) {
            if (e.count == 1) border[key.first] = border[key.second] = 1;
            if (e.count != 1 && !e.seam) continue;
            const V3 along = sub(pos[key.second], pos[key.first]), side = cross(along, facing[e.tri]);
            const double len = length(side);
            if (len <= 1e-12) continue;
            const V3 u{side[0] / len, side[1] / len, side[2] / len};
            Quadric k;
            k.add_plane(u[0], u[1], u[2], -dot(u, pos[key.first]));
            q[key.first] += k;
            q[key.second] += k;
        }
    }
    // how far (metres) the texture of triangle t would lie off at `to` if its corner k moved there and took that vertex's place in it
    const auto slide = [&](std::uint32_t t, std::size_t k, std::uint32_t to, std::uint32_t wedge) {
        const auto& tri = tris[t];
        const V3 &p0 = pos[tri[k]], &p1 = pos[tri[(k + 1) % 3]], &p2 = pos[tri[(k + 2) % 3]];
        const V3 e1 = sub(p1, p0), e2 = sub(p2, p0), d = sub(pos[to], p0), nrm = cross(e1, e2);
        const double area = dot(nrm, nrm);
        if (area <= 1e-14) return 0.0;
        const double u = dot(cross(d, e2), nrm) / area, v = dot(cross(e1, d), nrm) / area;
        const Corner &c0 = corner(wedges[t][k]), &c1 = corner(wedges[t][(k + 1) % 3]), &c2 = corner(wedges[t][(k + 2) % 3]), &c = corner(wedge);
        double worst = 0.0;
        for (const auto map : {&Corner::uv, &Corner::light}) {
            const double a1 = double((c1.*map)[0]) - (c0.*map)[0], b1 = double((c1.*map)[1]) - (c0.*map)[1], a2 = double((c2.*map)[0]) - (c0.*map)[0], b2 = double((c2.*map)[1]) - (c0.*map)[1];
            const double scale = std::sqrt(std::abs(a1 * b2 - a2 * b1) / std::sqrt(area)); // texture lengths a metre
            if (scale <= 1e-7) continue;
            const double x = (c0.*map)[0] + u * a1 + v * a2 - (c.*map)[0], y = (c0.*map)[1] + u * b1 + v * b2 - (c.*map)[1];
            worst = std::max(worst, std::sqrt(x * x + y * y) / scale);
        }
        return worst;
    };
    // the vertex at `to` that corner k of triangle t becomes: its texture must not slide further than allowed, its shading not turn
    const auto partner = [&](std::uint32_t t, std::size_t k, std::uint32_t to) {
        double best = INFINITY;
        std::uint32_t found = UINT32_MAX;
        const auto& w = corner(wedges[t][k]).normal;
        for (const auto o : around[to]) {
            if (!alive[o]) continue;
            const auto at = wedges[o][tris[o][0] == to ? 0 : tris[o][1] == to ? 1 : 2];
            const auto& m = corner(at).normal;
            const double alike = double(m[0]) * w[0] + double(m[1]) * w[1] + double(m[2]) * w[2];
            if (at == found || alike < 0.5) continue;
            const double away = slide(t, k, to, at), cost = away + (1.0 - alike) * 0.1;
            if (away <= max_slide && cost < best) { best = cost; found = at; }
        }
        return found;
    };
    const auto area_of = [&](std::uint32_t t) { return length(cross(sub(pos[tris[t][1]], pos[tris[t][0]]), sub(pos[tris[t][2]], pos[tris[t][0]]))) * 0.5; };
    const auto normal_of = [&](const std::array<std::uint32_t, 3>& tri, std::uint32_t from, std::uint32_t to) {
        V3 p[3];
        for (std::size_t k = 0; k < 3; ++k) p[k] = pos[tri[k] == from ? to : tri[k]];
        return cross(sub(p[1], p[0]), sub(p[2], p[0]));
    };
    std::priority_queue<Collapse> heap;
    const auto push = [&](std::uint32_t from, std::uint32_t to) {
        if (locked[from] || removed[from] || removed[to] || from == to) return;
        Quadric sum = q[from];
        sum += q[to];
        heap.push({std::max(0.0, sum.error(pos[to])), from, to, version[from], version[to]});
    };
    for (std::uint32_t t = 0; t < tris.size(); ++t) {
        if (!alive[t]) continue;
        for (std::size_t k = 0; k < 3; ++k) {
            push(tris[t][k], tris[t][(k + 1) % 3]);
            push(tris[t][(k + 1) % 3], tris[t][k]);
        }
    }
    std::vector<std::uint32_t> mark(n, 0);
    std::uint32_t stamp = 0;
    struct Move { std::uint32_t tri; std::size_t corner; std::uint32_t wedge; };
    std::vector<Move> moved; // the corners a collapse moves, each with the vertex it becomes
    double surface = 0.0, lost = 0.0;
    for (std::uint32_t t = 0; t < tris.size(); ++t)
        if (alive[t]) surface += area_of(t);
    while (living > target_triangles && !heap.empty()) {
        const Collapse c = heap.top();
        heap.pop();
        if (removed[c.from] || removed[c.to] || version[c.from] != c.from_version || version[c.to] != c.to_version) continue;
        if (c.cost > max_error) break;
        // the edge must still exist, and the link condition hold (the two share no neighbour but the edge's own opposite corners)
        ++stamp;
        bool edge = false;
        std::size_t shared_faces = 0;
        for (const auto t : around[c.from])
            if (alive[t]) {
                for (const auto v : tris[t]) mark[v] = stamp;
                if (tris[t][0] == c.to || tris[t][1] == c.to || tris[t][2] == c.to) { edge = true; ++shared_faces; }
            }
        if (!edge) continue;
        std::size_t common = 0;
        ++stamp;
        std::vector<std::uint32_t> to_neighbours;
        for (const auto t : around[c.to])
            if (alive[t])
                for (const auto v : tris[t])
                    if (v != c.to && v != c.from) to_neighbours.push_back(v);
        // (count the from-side neighbours seen above that are also the to-side's)
        {
            const std::uint32_t seen = stamp - 1;
            std::sort(to_neighbours.begin(), to_neighbours.end());
            to_neighbours.erase(std::unique(to_neighbours.begin(), to_neighbours.end()), to_neighbours.end());
            for (const auto v : to_neighbours) common += mark[v] == seen;
        }
        if (common > shared_faces) continue;
        if (border[c.from] && shared_faces != 1) continue; // (an open edge shortens along itself only)
        if (around[c.from].size() + around[c.to].size() > kMostAround) continue;
        // no triangle may flip or collapse to a sliver, and the whole keeps nine tenths of its surface (leaves, thin sheets)
        bool ok = true;
        double loss = 0.0;
        moved.clear();
        for (const auto t : around[c.from]) {
            if (!alive[t]) continue;
            const auto& tri = tris[t];
            loss += area_of(t);
            if (tri[0] == c.to || tri[1] == c.to || tri[2] == c.to) continue; // (removed by the collapse)
            // against the triangle's own normal as given (step by step a little each time would add up to a flip)
            const V3 after = normal_of(tri, c.from, c.to);
            const double la = length(after);
            loss -= la * 0.5;
            if (la <= 1e-12 || dot(facing[t], after) < 0.25 * la) { ok = false; break; }
            // a sliver: area small against its longest edge squared
            V3 p[3];
            for (std::size_t k = 0; k < 3; ++k) p[k] = pos[tri[k] == c.from ? c.to : tri[k]];
            const double e = std::max({dot(sub(p[1], p[0]), sub(p[1], p[0])), dot(sub(p[2], p[1]), sub(p[2], p[1])), dot(sub(p[0], p[2]), sub(p[0], p[2]))});
            if (la < 0.02 * e) { ok = false; break; }
            if (corners.empty()) continue;
            const std::size_t k = tri[0] == c.from ? 0 : tri[1] == c.from ? 1 : 2;
            const auto other = partner(t, k, c.to);
            if (other == UINT32_MAX) { ok = false; break; }
            moved.push_back({t, k, other});
        }
        if (!ok || (!corners.empty() && lost + loss > surface * 0.1)) continue;
        lost += std::max(loss, 0.0);
        // collapse: the edge's triangles go, the rest move onto `to`
        for (const auto& m : moved) wedges[m.tri][m.corner] = m.wedge;
        for (const auto t : around[c.from]) {
            if (!alive[t]) continue;
            auto& tri = tris[t];
            if (tri[0] == c.to || tri[1] == c.to || tri[2] == c.to) {
                alive[t] = 0;
                --living;
                continue;
            }
            for (std::size_t k = 0; k < 3; ++k)
                if (tri[k] == c.from) {
                    tri[k] = c.to;
                    if (corners.empty()) wedges[t][k] = c.to;
                }
            around[c.to].push_back(t);
        }
        removed[c.from] = 1;
        around[c.from].clear();
        q[c.to] += q[c.from];
        ++version[c.to];
        result.error = std::max(result.error, c.cost);
        // the costs round `to` changed
        std::vector<std::uint32_t> keep;
        keep.reserve(around[c.to].size());
        for (const auto t : around[c.to])
            if (alive[t]) keep.push_back(t);
        around[c.to] = std::move(keep);
        for (const auto t : around[c.to])
            for (const auto v : tris[t])
                if (v != c.to) {
                    push(v, c.to);
                    push(c.to, v);
                }
    }
    result.indices.reserve(living * 3);
    for (std::uint32_t t = 0; t < tris.size(); ++t)
        if (alive[t])
            for (const auto v : wedges[t]) result.indices.push_back(global[v]);
    return result;
}

} // namespace skate3::assets::simplify
