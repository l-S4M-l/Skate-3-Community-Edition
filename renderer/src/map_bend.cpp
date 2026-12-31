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
    const float amount = std::clamp(s.amount, -map_bend_max_amount, map_bend_max_amount), size = std::clamp(s.size, map_bend_min_size, map_bend_max_size);
    if (!(std::abs(amount) >= 1e-4f)) return b; // (NaN too)
    b.centre = s.pinned ? s.pin : follow;
    const float turned = s.direction * pi / 180.f;
    b.across[0] = std::cos(turned);
    b.across[1] = std::sin(turned);
    b.start = std::clamp(s.start, map_bend_min_start, map_bend_max_start);
    if (s.shape == MapBendSettings::fold) {
        b.one_side = true;
        b.turn = pi * std::min(std::abs(amount), 1.f);
        b.curve = (amount < 0.f ? std::min(amount, -1.f) : std::max(amount, 1.f)) / size;
    } else {
        b.closed = true;
        b.turn = pi;
        b.curve = amount / size;
    }
    return b;
}

bool bent_box(const MapBend& b, Vec3 lo, Vec3 hi, Vec3& out_lo, Vec3& out_hi) {
    out_lo = lo, out_hi = hi;
    if (!b.on()) return true;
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
} // namespace
std::uint32_t float_to_half(float f) {
    const std::uint32_t bits = std::bit_cast<std::uint32_t>(f), sign = (bits >> 16) & 0x8000u;
    const float a = std::abs(f);
    if (!(a < 65520.f)) return sign | 0x7C00u;
    if (a < 6.1035156e-5f) return sign | static_cast<std::uint32_t>(std::lrint(a * 16777216.f));
    const std::uint32_t rounded = (bits & 0x7FFFFFFFu) + 0xFFFu + ((bits >> 13) & 1u);
    return sign | ((rounded >> 13) - (112u << 10));
}
namespace {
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
