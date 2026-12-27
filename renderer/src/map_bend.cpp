// ==== map bend ==== render/map_bend.hpp (research/MAP_BEND.md)
#include "skate3/render/map_bend.hpp"

#include <bit>
#include <cstring>
#include <execution>
#include <numeric>

namespace skate3::render {

MapBend map_bend(const MapBendSettings& s, Vec3 follow) {
    MapBend b;
    constexpr float pi = 3.14159265358979f;
    const float amount = std::clamp(s.amount, -1.f, 1.f), size = std::clamp(s.size, map_bend_min_size, map_bend_max_size);
    if (!(std::abs(amount) >= 1e-4f)) return b; // (NaN too)
    b.centre = s.pinned ? s.pin : follow;
    const float turned = s.direction * pi / 180.f;
    b.across[0] = std::cos(turned);
    b.across[1] = std::sin(turned);
    b.start = std::clamp(s.start, map_bend_min_start, map_bend_max_start);
    if (s.shape == MapBendSettings::fold) {
        b.one_side = true;
        b.turn = pi * std::abs(amount);
        b.curve = (amount < 0.f ? -1.f : 1.f) / size;
    } else {
        b.closed = true;
        b.turn = pi;
        b.curve = amount / size;
    }
    b.spikes = s.spikes > 0.f ? std::min(s.spikes, 1.f) : 0.f;
    return b;
}

bool bent_box(const MapBend& b, Vec3 lo, Vec3 hi, Vec3& out_lo, Vec3& out_hi, bool spikes) {
    out_lo = lo, out_hi = hi;
    if (!b.on()) return true;
    if (b.spikes > 0.f && spikes) hi.y = std::max(hi.y, b.centre.y + bend_spike_reach / std::abs(b.curve)); // (as long as a point can get)
    const Vec3 c{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f}, e{hi.x - c.x, hi.y - c.y, hi.z - c.z};
    const float u = (c.x - b.centre.x) * b.across[0] + (c.z - b.centre.z) * b.across[1];
    const float reach = e.x * std::abs(b.across[0]) + e.z * std::abs(b.across[1]);
    if (b.one_side ? u + reach <= b.start : std::abs(u) + reach <= b.start) return true; // wholly in the flat part (out_* the box as given)
    const float seam = b.start + b.turn / std::abs(b.curve);
    if (b.closed && std::abs(u) - reach >= seam) return false;
    const float h0 = lo.y - b.centre.y, h1 = hi.y - b.centre.y;
    float radius = std::sqrt(e.x * e.x + e.y * e.y + e.z * e.z) * std::max({1.f, std::abs(1.f - h0 * b.curve), std::abs(1.f - h1 * b.curve)});
    if (b.closed && std::abs(u) + reach > seam) radius += std::max(std::abs(h0), std::abs(h1)); // (what crosses the seam ends on its ground line)
    const Vec3 m = bent(b, c);
    out_lo = {m.x - radius, m.y - radius, m.z - radius};
    out_hi = {m.x + radius, m.y + radius, m.z + radius};
    return true;
}

std::array<float, 4> map_middle(std::span<const assets::SkateVertex> vertices, std::span<const std::uint32_t> indices) {
    std::array<float, 4> box{};
    std::vector<float> at[2];
    const std::size_t step = std::max<std::size_t>(indices.size() / 3 / 200000, 1) * 3;
    for (std::size_t i = 0; i + 2 < indices.size(); i += step) {
        const float* p = vertices[indices[i]].position;
        at[0].push_back(p[0]), at[1].push_back(p[2]);
    }
    if (at[0].empty()) return box;
    for (std::size_t k = 0; k < 2; ++k) {
        const auto pick = [&](double part) {
            const auto n = at[k].begin() + static_cast<std::ptrdiff_t>(part * static_cast<double>(at[k].size() - 1));
            std::nth_element(at[k].begin(), n, at[k].end());
            return *n;
        };
        box[k] = pick(0.02), box[k + 2] = pick(0.98);
    }
    return box;
}

float bend_edge_limit(const BendMeshLimits& l, const float* a, const float* b) {
    const float x = (a[0] + b[0]) * 0.5f - l.centre[0], z = (a[2] + b[2]) * 0.5f - l.centre[1];
    // A straight edge stands off a curve of radius R by edge^2 / 8 R: 0.8 thousandths of the distance (about a pixel) at R = 120 m
    return std::max(l.edge * l.edge, 0.77f * (std::sqrt(x * x + z * z) - l.fine));
}

namespace {
float half_to_float(std::uint32_t h) {
    const std::uint32_t sign = (h & 0x8000u) << 16, exponent = (h >> 10) & 31u, mantissa = h & 1023u;
    if (exponent == 31u) return std::bit_cast<float>(sign | 0x7F800000u | mantissa << 13);
    if (!exponent) return (sign ? -1.f : 1.f) * static_cast<float>(mantissa) * 5.9604645e-8f;
    return std::bit_cast<float>(sign | (exponent + 112u) << 23 | mantissa << 13);
}
std::uint32_t float_to_half(float f) {
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(f), sign = (bits >> 16) & 0x8000u;
    const float a = std::abs(f);
    if (!(a < 65520.f)) return sign | 0x7C00u;
    if (a < 6.1035156e-5f) return sign | static_cast<std::uint32_t>(std::lrint(a * 16777216.f));
    const std::uint32_t rounded = (bits & 0x7FFFFFFFu) + 0xFFFu + ((bits >> 13) & 1u);
    return sign | ((rounded >> 13) - (112u << 10));
}
std::uint32_t mean_halves(std::uint32_t a, std::uint32_t b) {
    const float u = (half_to_float(a & 0xFFFFu) + half_to_float(b & 0xFFFFu)) * 0.5f, v = (half_to_float(a >> 16) + half_to_float(b >> 16)) * 0.5f;
    return float_to_half(u) | float_to_half(v) << 16;
}
// What the rasterizer gives half way along the edge (map.vert's outputs are linear in the vertex's fields)
assets::SkateVertex middle(const assets::SkateVertex& a, const assets::SkateVertex& b, bool halves) {
    assets::SkateVertex m = a;
    for (int k = 0; k < 3; ++k) m.position[k] = (a.position[k] + b.position[k]) * 0.5f, m.normal[k] = (a.normal[k] + b.normal[k]) * 0.5f;
    for (int k = 0; k < 2; ++k) {
        m.uv[k] = (a.uv[k] + b.uv[k]) * 0.5f;
        // (its sign is frame data, its size the coordinate: map.vert reads abs)
        const float x = a.lightmap_uv[k], y = b.lightmap_uv[k];
        m.lightmap_uv[k] = std::signbit(x) == std::signbit(y) ? (x + y) * 0.5f : std::copysign((std::abs(x) + std::abs(y)) * 0.5f, x);
        if (halves) m.decal_uv[k] = std::bit_cast<float>(mean_halves(std::bit_cast<std::uint32_t>(a.decal_uv[k]), std::bit_cast<std::uint32_t>(b.decal_uv[k])));
        else m.decal_uv[k] = (a.decal_uv[k] + b.decal_uv[k]) * 0.5f;
    }
    for (int k = 0; k < 3; ++k) m.tangent_frame[k] = static_cast<std::int8_t>((a.tangent_frame[k] + b.tangent_frame[k]) / 2);
    return m;
}

struct Splitter {
    std::span<const assets::SkateVertex> vertices;
    const BendMeshLimits& limits;
    std::uint32_t first_new; // this part's first added vertex, numbered on its own (moved when the parts are joined)
    std::vector<assets::SkateVertex> added;
    std::vector<std::uint32_t> indices, counts;
    // the middles made in this part: (lower index, higher index) -> vertex; open addressing
    std::vector<std::array<std::uint32_t, 3>> table = std::vector<std::array<std::uint32_t, 3>>(1u << 12, {~0u, ~0u, 0u});
    std::size_t used = 0;

    const assets::SkateVertex& at(std::uint32_t i) const { return i < first_new ? vertices[i] : added[i - first_new]; }
    static std::size_t hash(std::uint32_t a, std::uint32_t b) { return static_cast<std::size_t>((std::uint64_t{a} << 32 | b) * 0x9E3779B97F4A7C15ull >> 20); }
    std::uint32_t half_way(std::uint32_t a, std::uint32_t b, bool halves) {
        if (a > b) std::swap(a, b);
        if (used * 2 >= table.size()) {
            auto old = std::exchange(table, std::vector<std::array<std::uint32_t, 3>>(table.size() * 2, {~0u, ~0u, 0u}));
            for (const auto& e : old) if (e[0] != ~0u) {
                std::size_t k = hash(e[0], e[1]) & (table.size() - 1);
                while (table[k][0] != ~0u) k = (k + 1) & (table.size() - 1);
                table[k] = e;
            }
        }
        std::size_t k = hash(a, b) & (table.size() - 1);
        while (table[k][0] != ~0u) {
            if (table[k][0] == a && table[k][1] == b) return table[k][2];
            k = (k + 1) & (table.size() - 1);
        }
        const std::uint32_t made = first_new + static_cast<std::uint32_t>(added.size());
        added.push_back(middle(at(a), at(b), halves));
        table[k] = {a, b, made};
        ++used;
        return made;
    }
    void split(std::uint32_t a, std::uint32_t b, std::uint32_t c, bool halves, int depth) {
        const std::uint32_t v[3]{a, b, c};
        int longest = -1;
        float most = 1.f;
        for (int k = 0; k < 3; ++k) {
            const float *p = at(v[k]).position, *q = at(v[(k + 1) % 3]).position;
            const float dx = q[0] - p[0], dz = q[2] - p[2]; // (upright edges stay straight)
            const float over = (dx * dx + dz * dz) / bend_edge_limit(limits, p, q);
            if (over > most) most = over, longest = k;
        }
        if (longest < 0 || depth >= 40) { indices.insert(indices.end(), {a, b, c}); return; }
        const std::uint32_t p = v[longest], q = v[(longest + 1) % 3], r = v[(longest + 2) % 3], m = half_way(p, q, halves);
        split(p, m, r, halves, depth + 1);
        split(m, q, r, halves, depth + 1);
    }
};
} // namespace

std::vector<std::array<std::uint32_t, 4>> BendSpikes::words() const {
    std::vector<std::array<std::uint32_t, 4>> out(2 + (cells.size() + 3) / 4);
    out[0] = {std::bit_cast<std::uint32_t>(origin[0]), std::bit_cast<std::uint32_t>(origin[1]), std::bit_cast<std::uint32_t>(1.f / cell), side};
    out[1][0] = std::bit_cast<std::uint32_t>(lowest);
    for (std::size_t k = 0; k < cells.size(); ++k) out[2 + k / 4][k % 4] = cells[k];
    return out;
}

bool BendSpikes::any(Vec3 lo, Vec3 hi) const {
    const auto at = [&](float v, int axis) { return std::clamp(static_cast<int>(std::floor((v - origin[axis]) / cell)), 0, static_cast<int>(side) - 1); };
    for (int z = at(lo.z, 1) - 0; z <= at(hi.z, 1); ++z)
        for (int x = at(lo.x, 0); x <= at(hi.x, 0); ++x)
            if (const std::uint32_t c = cells.empty() ? 0u : cells[static_cast<std::size_t>(z) * side + static_cast<std::size_t>(x)]; c && hi.y > lowest + 0.25f * static_cast<float>(c >> 20)) return true;
    return false;
}

Vec3 spiked(const MapBend& b, const BendSpikes& m, Vec3 p) {
    const float u = (p.x - b.centre.x) * b.across[0] + (p.z - b.centre.z) * b.across[1];
    const float turned_by = std::clamp((std::min((std::abs(u) - b.start) * std::abs(b.curve), b.turn) - 0.4f) / 1.2f, 0.f, 1.f);
    if (!(b.spikes > 0.f) || turned_by <= 0.f || (b.one_side && u <= 0.f)) return p;
    const float gx = (p.x - m.origin[0]) / BendSpikes::cell - 0.5f, gz = (p.z - m.origin[1]) / BendSpikes::cell - 0.5f, x = std::floor(gx), z = std::floor(gz);
    if (x < 0.f || z < 0.f || x >= BendSpikes::side - 1.f || z >= BendSpikes::side - 1.f) return p;
    float pointed = 0.f;
    std::uint32_t building = 0;
    for (int k = 0; k < 4; ++k) {
        const std::uint32_t c = m.cells[(static_cast<std::size_t>(z) + static_cast<std::size_t>(k >> 1)) * BendSpikes::side + static_cast<std::size_t>(x) + static_cast<std::size_t>(k & 1)];
        pointed += static_cast<float>(c & 1023u) / 1023.f * (k & 1 ? gx - x : 1.f - gx + x) * (k >> 1 ? gz - z : 1.f - gz + z);
        if ((c & 1023u) > (building & 1023u)) building = c;
    }
    const float ground = m.lowest + 0.25f * static_cast<float>(building >> 20), tall = 0.25f * static_cast<float>((building >> 10) & 1023u), above = p.y - ground;
    if (!building || above <= 0.f) return p;
    const float radius = 1.f / std::abs(b.curve), much = b.spikes * turned_by * turned_by * (3.f - 2.f * turned_by);
    const float longer = std::max(std::min(std::max(3.5f * tall, 0.6f * radius), bend_spike_reach * radius - (ground - b.centre.y)) - tall, 0.f);
    return {p.x, p.y + std::min(above / tall, 1.f) * pointed * std::sqrt(pointed) * much * longer, p.z};
}

BendSpikes bend_spikes(Vec3 centre, std::size_t count, const std::function<const float*(std::size_t)>& at) {
    constexpr int side = static_cast<int>(BendSpikes::side);
    constexpr float cell = BendSpikes::cell, none = INFINITY;
    BendSpikes out;
    out.origin[0] = std::floor(centre.x / cell - side / 2) * cell, out.origin[1] = std::floor(centre.z / cell - side / 2) * cell;
    out.cells.assign(static_cast<std::size_t>(side) * side, 0);
    const auto index = [](int x, int z) { return static_cast<std::size_t>(z) * side + static_cast<std::size_t>(x); };
    std::vector<float> top(out.cells.size(), -none);
    for (std::size_t k = 0; k < count; ++k)
        if (const float* p = at(k)) {
            const float x = std::floor((p[0] - out.origin[0]) / cell), z = std::floor((p[2] - out.origin[1]) / cell);
            if (x >= 0.f && z >= 0.f && x < side && z < side) { float& t = top[index(static_cast<int>(x), static_cast<int>(z))]; t = std::max(t, p[1]); }
        }
    // the ground: two sweeps carry each cell's height out over its neighbours, 35 % higher a metre
    std::vector<float> ground(top);
    for (float& g : ground) if (g == -none) g = none; // (no surface there: it holds nothing down)
    constexpr float step = 0.35f * cell, across = step * 1.41421356f;
    const auto low = [&](int x, int z, int dx, int dz, float rise) { return x + dx < 0 || z + dz < 0 || x + dx >= side || z + dz >= side ? none : ground[index(x + dx, z + dz)] + rise; };
    for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x)
        ground[index(x, z)] = std::min({ground[index(x, z)], low(x, z, -1, 0, step), low(x, z, 0, -1, step), low(x, z, -1, -1, across), low(x, z, 1, -1, across)});
    for (int z = side; z-- > 0;) for (int x = side; x-- > 0;)
        ground[index(x, z)] = std::min({ground[index(x, z)], low(x, z, 1, 0, step), low(x, z, 0, 1, step), low(x, z, 1, 1, across), low(x, z, -1, 1, across)});
    const auto tall = [&](std::size_t k) { return top[k] == -none ? 0.f : std::max(top[k] - ground[k], 0.f); };
    // how far each tall cell is from its building's edge (cells; two sweeps again)
    std::vector<float> inside(top.size(), 0.f);
    for (std::size_t k = 0; k < top.size(); ++k) if (tall(k) >= 6.f) inside[k] = none;
    const auto edge = [&](int x, int z, int dx, int dz, float away) { return x + dx < 0 || z + dz < 0 || x + dx >= side || z + dz >= side ? away : inside[index(x + dx, z + dz)] + away; };
    for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x)
        inside[index(x, z)] = std::min({inside[index(x, z)], edge(x, z, -1, 0, 1.f), edge(x, z, 0, -1, 1.f), edge(x, z, -1, -1, 1.414f), edge(x, z, 1, -1, 1.414f)});
    for (int z = side; z-- > 0;) for (int x = side; x-- > 0;)
        inside[index(x, z)] = std::min({inside[index(x, z)], edge(x, z, 1, 0, 1.f), edge(x, z, 0, 1, 1.f), edge(x, z, 1, 1, 1.414f), edge(x, z, -1, 1, 1.414f)});
    // each building: its tips where it is thickest, 45 m apart; a cell is as much of the point as it is nearer the tip than the edge (its own
    // share's too, so two tips meet low between them)
    out.lowest = none;
    for (std::size_t k = 0; k < top.size(); ++k) if (inside[k] > 0.f) out.lowest = std::min(out.lowest, ground[k]);
    std::vector<std::uint8_t> seen(top.size(), 0);
    std::vector<std::uint32_t> found;
    std::vector<std::array<float, 2>> tips;
    for (std::uint32_t first = 0; first < top.size(); ++first) {
        if (seen[first] || inside[first] <= 0.f) continue;
        found.assign(1, first), seen[first] = 1;
        for (std::size_t next = 0; next < found.size(); ++next) {
            const int x = static_cast<int>(found[next] % BendSpikes::side), z = static_cast<int>(found[next] / BendSpikes::side);
            for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx)
                if (x + dx >= 0 && z + dz >= 0 && x + dx < side && z + dz < side)
                    if (const std::size_t k = index(x + dx, z + dz); !seen[k] && inside[k] > 0.f) seen[k] = 1, found.push_back(static_cast<std::uint32_t>(k));
        }
        if (found.size() < 4) continue;
        const auto place = [](std::uint32_t k) { return std::array<float, 2>{static_cast<float>(k % BendSpikes::side), static_cast<float>(k / BendSpikes::side)}; };
        std::stable_sort(found.begin(), found.end(), [&](std::uint32_t i, std::uint32_t j) { return inside[i] > inside[j]; });
        tips.clear();
        for (const std::uint32_t k : found) {
            const auto q = place(k);
            if (std::none_of(tips.begin(), tips.end(), [&](const auto& t) { return std::hypot(t[0] - q[0], t[1] - q[1]) < 45.f / cell; })) tips.push_back(q);
        }
        out.buildings += static_cast<std::uint32_t>(tips.size());
        std::vector<std::array<float, 2>> of(tips.size(), {none, 0.f}); // each tip's share: its ground, its top over it
        std::vector<std::pair<std::uint32_t, float>> share(found.size());
        for (std::size_t n = 0; n < found.size(); ++n) {
            const auto q = place(found[n]);
            float d0 = none, d1 = none;
            for (std::uint32_t t = 0; t < tips.size(); ++t)
                if (const float d = std::hypot(tips[t][0] - q[0], tips[t][1] - q[1]); d < d0) d1 = d0, d0 = d, share[n].first = t;
                else d1 = std::min(d1, d);
            const float rim = std::min(inside[found[n]], 0.5f * (d1 - d0) + 0.25f); // (the line between two tips is an edge as well)
            share[n].second = std::max(rim, 0.f) / std::max(rim + d0, 1e-3f);
            of[share[n].first][0] = std::min(of[share[n].first][0], ground[found[n]]);
        }
        for (std::size_t n = 0; n < found.size(); ++n) of[share[n].first][1] = std::max(of[share[n].first][1], top[found[n]] - of[share[n].first][0]);
        for (std::size_t n = 0; n < found.size(); ++n) {
            const auto [base, height] = of[share[n].first];
            const auto part = static_cast<std::uint32_t>(std::lround(std::clamp(share[n].second, 0.f, 1.f) * 1023.f));
            if (part) out.cells[found[n]] = part | static_cast<std::uint32_t>(std::clamp(height * 4.f, 1.f, 1023.f)) << 10 | static_cast<std::uint32_t>(std::clamp((base - out.lowest) * 4.f, 0.f, 4095.f)) << 20;
        }
    }
    if (out.lowest == none) out.lowest = 0.f;
    return out;
}

BendMesh split_for_bend(std::span<const assets::SkateVertex> vertices, std::span<const std::uint32_t> indices, std::uint32_t first_new_vertex,
                        const BendMeshLimits& limits, const std::function<bool(std::uint32_t)>& keep, const std::function<bool(std::uint32_t)>& halves) {
    BendMesh out;
    const std::size_t triangles = indices.size() / 3, part_size = 32768, parts = (triangles + part_size - 1) / part_size;
    std::vector<Splitter> part;
    part.reserve(parts);
    for (std::size_t k = 0; k < parts; ++k) part.push_back({vertices, limits, first_new_vertex, {}, {}, {}});
    std::for_each(std::execution::par, part.begin(), part.end(), [&](Splitter& s) {
        const std::size_t k = static_cast<std::size_t>(&s - part.data());
        for (std::size_t t = k * part_size; t < std::min(triangles, (k + 1) * part_size); ++t) {
            const std::size_t before = s.indices.size();
            const std::uint32_t *v = &indices[3 * t], material = vertices[v[0]].material;
            if (keep(material)) s.indices.insert(s.indices.end(), {v[0], v[1], v[2]});
            else s.split(v[0], v[1], v[2], halves(material), 0);
            s.counts.push_back(static_cast<std::uint32_t>(s.indices.size() - before));
        }
        s.table = {};
    });
    std::vector<std::array<std::uint32_t, 2>> at(parts + 1); // where each part's vertices and indices go
    for (std::size_t k = 0; k < parts; ++k) at[k + 1] = {at[k][0] + static_cast<std::uint32_t>(part[k].added.size()), at[k][1] + static_cast<std::uint32_t>(part[k].indices.size())};
    out.added.resize(at[parts][0]), out.indices.resize(at[parts][1]), out.first.resize(triangles + 1);
    out.first[triangles] = at[parts][1];
    std::for_each(std::execution::par, part.begin(), part.end(), [&](const Splitter& s) {
        const std::size_t k = static_cast<std::size_t>(&s - part.data());
        std::copy(s.added.begin(), s.added.end(), out.added.begin() + at[k][0]);
        std::transform(s.indices.begin(), s.indices.end(), out.indices.begin() + at[k][1], [&](std::uint32_t i) { return i < first_new_vertex ? i : i + at[k][0]; });
        std::uint32_t begin = at[k][1];
        for (std::size_t t = 0; t < s.counts.size(); ++t) out.first[k * part_size + t] = begin, begin += s.counts[t];
    });
    return out;
}

} // namespace skate3::render
