// ==== map bend ==== render/map_bend.hpp (research/MAP_BEND.md): where a world point is drawn, the boxes the cull tests, the split map.
#include "skate3/render/map_bend.hpp"
#include "../../tools/deck_viewer/map_bend_play.hpp"

#include <bit>
#include <cstdio>
#include <map>
#include <random>
#include <tuple>

using namespace skate3;
using namespace skate3::render;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}
float distance(Vec3 a, Vec3 b) { return length(a - b); }
MapBendSettings settings(int shape, float amount, float direction = 0.f, float start = 30.f, float size = 150.f) {
    MapBendSettings s;
    s.shape = shape, s.amount = amount, s.direction = direction, s.start = start, s.size = size;
    return s;
}
} // namespace

int main() {
    { // while playing: nothing while off; what a video is told is what is picked, and it draws what play settles on
        viewer::map_bend_play::State play, video;
        check(!play.frame(false, true, {}, .016f).on(), "off is off");
        play.pick("shape", 2), play.pick("amount", 7), play.pick("direction", 3), play.pick("size", 1);
        const auto told = viewer::map_bend_play::State::from_text(viewer::map_bend_play::State::text(play.picked()));
        check(told && *told == play.picked() && told->amount < 0.f, "a video is told what is picked");
        check(!viewer::map_bend_play::State::from_text("roll 1"), "not a bend");
        const Vec3 here{10.f, 5.f, -3.f};
        MapBend live;
        for (int i = 0; i < 600; ++i) live = play.frame(true, true, here, 1.f / 60.f);
        const auto drawn = video.rendered(*told, here, 1.f / 60.f);
        check(live.live && !drawn.live && std::abs(live.curve - drawn.curve) < 1e-6f && distance(live.centre, drawn.centre) < 1e-3f, "the same bend");
    }
    const Vec3 centre{100.f, 20.f, -50.f};
    std::mt19937 random(7);
    std::uniform_real_distribution<float> any(-1.f, 1.f);

    { // amount 0 is off: every point exactly where it was
        const MapBend off = map_bend(settings(MapBendSettings::roll, 0.f), centre);
        check(!off.on(), "amount 0 is off");
        for (int i = 0; i < 1000; ++i) {
            const Vec3 p{1000.f * any(random), 100.f * any(random), 1000.f * any(random)}, q = bent(off, p);
            check(p.x == q.x && p.y == q.y && p.z == q.z, "amount 0 moves nothing");
        }
    }
    for (const int shape : {MapBendSettings::roll, MapBendSettings::fold})
        for (const float amount : {-1.f, -0.35f, 0.02f, 0.5f, 1.f})
            for (const float direction : {0.f, 40.f, 200.f}) {
                const MapBend b = map_bend(settings(shape, amount, direction), centre);
                const Vec3 across{b.across[0], 0.f, b.across[1]}, along{-b.across[1], 0.f, b.across[0]};
                const auto at = [&](float u, float h, float w) { return centre + across * u + Vec3{0.f, h, 0.f} + along * w; };
                // the flat part does not move, to the bit
                for (int i = 0; i < 200; ++i) {
                    const Vec3 p = at(29.9f * any(random), 50.f * any(random), 900.f * any(random)), q = bent(b, p);
                    check(p.x == q.x && p.y == q.y && p.z == q.z, "the flat part stays");
                }
                // on the ground, a step across is as long as it was, and it goes on without a jump at the edges of the flat part and the crease
                const float reach = b.closed ? std::min(b.start + b.turn / std::abs(b.curve) - 1.f, 2000.f) : 900.f; // (past 2 km a float is mm coarse)
                double walked = 0.0;
                const int steps = 20000;
                Vec3 last = bent(b, at(0.f, 0.f, 3.f));
                for (int i = 1; i <= steps; ++i) {
                    const Vec3 now = bent(b, at(reach * static_cast<float>(i) / steps, 0.f, 3.f));
                    walked += distance(now, last);
                    check(distance(now, last) < reach / steps * 1.05f + 1e-3f, "no jump");
                    last = now;
                }
                check(std::abs(walked - reach) < 0.01f * reach, "distances along the ground are kept");
                // what stands on the ground stands on it still: as high over it, square to it
                for (int i = 0; i < 300; ++i) {
                    const float u = reach * any(random), w = 300.f * any(random);
                    const MapBendFrame ground = bend_point(b, at(u, 0.f, w));
                    const Vec3 top = bent(b, at(u, 12.f, w)), up = turned(b, ground, {0.f, 1.f, 0.f});
                    check(std::abs(distance(top, ground.position) - 12.f) < 0.02f, "heights are kept");
                    check(distance(top, ground.position + up * 12.f) < 0.02f, "turned() is the way up there");
                    const float step = 0.05f;
                    const Vec3 on = (bent(b, at(u + step, 0.f, w)) - bent(b, at(u - step, 0.f, w))) * (0.5f / step);
                    check(distance(on, turned(b, ground, across)) < 0.05f, "turned() is the way across there");
                }
                // a box as drawn holds every drawn point of the box
                for (int i = 0; i < 400; ++i) {
                    const Vec3 middle = at(1.3f * reach * any(random), 40.f * any(random), 500.f * any(random));
                    const Vec3 half{25.f * std::abs(any(random)), 25.f * std::abs(any(random)), 25.f * std::abs(any(random))};
                    Vec3 lo, hi;
                    const bool drawn = bent_box(b, middle - half, middle + half, lo, hi);
                    for (int k = 0; k < 20; ++k) {
                        const auto f = bend_point(b, {middle.x + half.x * any(random), middle.y + half.y * any(random), middle.z + half.z * any(random)});
                        const Vec3 q = f.position;
                        if (!drawn) { check(f.gone, "a box left out has nothing to draw"); continue; }
                        constexpr float slack = 0.01f;
                        check(q.x >= lo.x - slack && q.y >= lo.y - slack && q.z >= lo.z - slack && q.x <= hi.x + slack && q.y <= hi.y + slack && q.z <= hi.z + slack,
                              "a bent box holds its points");
                    }
                }
            }
    { // a full tube: both ways round meet over the centre, twice the radius up; the fold at full: upside down, twice the crease's radius up
        const MapBend tube = map_bend(settings(MapBendSettings::roll, 1.f, 0.f, 30.f, 100.f), {});
        const float seam = 30.f + 3.14159265f * 100.f;
        const Vec3 a = bent(tube, {seam - 0.01f, 0.f, 0.f}), c = bent(tube, {0.01f - seam, 0.f, 0.f});
        check(std::abs(a.y - 200.f) < 0.1f && std::abs(c.y - 200.f) < 0.1f && std::abs(a.x - 30.f) < 0.1f && std::abs(c.x + 30.f) < 0.1f, "the tube closes");
        const Vec3 past = bent(tube, {seam + 50.f, 33.f, 7.f}), seamed = bent(tube, {seam, 0.f, 7.f});
        check(distance(past, seamed) < 0.01f && bend_point(tube, {seam + 50.f, 33.f, 7.f}).gone, "nothing past the seam");
        const MapBend fold = map_bend(settings(MapBendSettings::fold, 1.f, 0.f, 30.f, 100.f), {});
        const Vec3 over = bent(fold, {seam + 80.f, 10.f, 0.f});
        check(std::abs(over.y - 190.f) < 0.1f && std::abs(over.x - (30.f - 80.f)) < 0.1f, "the fold lies over");
        check(bent(fold, {-500.f, 3.f, 0.f}).x == -500.f, "the fold leaves the other side");
    }
    for (const float fine : {400.f, 0.f}) { // the split map: no edge too long, the same surface, and shared edges cut alike (every inner edge has its twin)
        std::vector<assets::SkateVertex> vertices;
        std::vector<std::uint32_t> indices;
        const int n = 6;
        for (int z = 0; z <= n; ++z)
            for (int x = 0; x <= n; ++x) {
                assets::SkateVertex v{};
                v.position[0] = 5.f + 23.f * static_cast<float>(x) + 3.f * any(random), v.position[1] = 4.f * any(random), v.position[2] = 5.f + 31.f * static_cast<float>(z) + 3.f * any(random); // (all positive: a sign in lightmap_uv means something else)
                v.uv[0] = v.position[0], v.uv[1] = v.position[2];
                v.lightmap_uv[0] = v.position[0] / 400.f, v.lightmap_uv[1] = v.position[2] / 400.f;
                v.material = 1u + static_cast<std::uint32_t>(z % 2);
                vertices.push_back(v);
            }
        for (int z = 0; z < n; ++z)
            for (int x = 0; x < n; ++x) {
                const auto i = static_cast<std::uint32_t>(z * (n + 1) + x);
                const std::uint32_t row = n + 1;
                for (const std::uint32_t k : {i, i + row, i + 1, i + 1, i + row, i + row + 1}) indices.push_back(k);
            }
        BendMeshLimits limits;
        limits.edge = 3.f, limits.fine = fine, limits.centre[0] = -30.f; // (0: the limit grows across the sheet)
        const auto whole = [](std::uint32_t) { return false; };
        const BendMesh mesh = split_for_bend(vertices, indices, static_cast<std::uint32_t>(vertices.size()), limits, whole, whole);
        const auto at = [&](std::uint32_t i) -> const assets::SkateVertex& { return i < vertices.size() ? vertices[i] : mesh.added[i - vertices.size()]; };
        check(mesh.first.size() == indices.size() / 3 + 1 && mesh.first.back() == mesh.indices.size(), "every triangle has its pieces");
        const auto area = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
            const float *p = at(a).position, *q = at(b).position, *r = at(c).position;
            return static_cast<double>((q[0] - p[0]) * (r[2] - p[2]) - (q[2] - p[2]) * (r[0] - p[0]));
        };
        std::map<std::tuple<float, float, float, float, float, float>, int> edges;
        for (std::size_t t = 0; t + 1 < mesh.first.size(); ++t) {
            double sum = 0.0;
            for (std::uint32_t k = mesh.first[t]; k < mesh.first[t + 1]; k += 3) {
                sum += area(mesh.indices[k], mesh.indices[k + 1], mesh.indices[k + 2]);
                for (int e = 0; e < 3; ++e) {
                    const float *p = at(mesh.indices[k + static_cast<std::uint32_t>(e)]).position, *q = at(mesh.indices[k + static_cast<std::uint32_t>((e + 1) % 3)]).position;
                    check((q[0] - p[0]) * (q[0] - p[0]) + (q[2] - p[2]) * (q[2] - p[2]) <= bend_edge_limit(limits, p, q) * 1.0001f, "no edge longer than the limit");
                    ++edges[{p[0], p[1], p[2], q[0], q[1], q[2]}];
                }
            }
            check(std::abs(sum - area(indices[3 * t], indices[3 * t + 1], indices[3 * t + 2])) < 0.05, "the pieces are the triangle");
        }
        std::size_t outer = 0;
        for (const auto& [e, count] : edges) {
            const auto& [a, b, c, d, f, g] = e;
            check(count == 1, "an edge is drawn once each way");
            outer += !edges.contains({d, f, g, a, b, c});
        }
        std::size_t rim = 0; // the pieces of the sheet's own border
        const auto halves = [&](const auto& self, const float* p, const float* q) -> std::size_t {
            const float m[3]{(p[0] + q[0]) * 0.5f, (p[1] + q[1]) * 0.5f, (p[2] + q[2]) * 0.5f};
            return (q[0] - p[0]) * (q[0] - p[0]) + (q[2] - p[2]) * (q[2] - p[2]) <= bend_edge_limit(limits, p, q) ? 1 : self(self, p, m) + self(self, m, q);
        };
        for (int k = 0; k < n; ++k)
            for (const auto& [i, j] : {std::pair{k, k + 1}, std::pair{n * (n + 1) + k, n * (n + 1) + k + 1}, std::pair{k * (n + 1), (k + 1) * (n + 1)}, std::pair{k * (n + 1) + n, (k + 1) * (n + 1) + n}})
                rim += halves(halves, vertices[static_cast<std::size_t>(i)].position, vertices[static_cast<std::size_t>(j)].position);
        check(outer == rim, "no crack inside the sheet");
        const auto& m = mesh.added.front();
        check(std::abs(m.uv[0] - m.position[0]) < 1e-3f && std::abs(m.lightmap_uv[1] - m.position[2] / 400.f) < 1e-5f, "the coordinates go along");
        const BendMesh kept = split_for_bend(vertices, indices, static_cast<std::uint32_t>(vertices.size()), limits, [](std::uint32_t) { return true; }, whole);
        check(kept.added.empty() && kept.indices == indices, "a material kept whole is not split");
    }
    { // the spikes: a building on a hillside is found (the hill is ground), its roof is drawn out into a point overhead, and stays as it is near by
        std::vector<Vec3> corners;
        const auto hill = [](float x) { return 0.2f * x; };
        for (int x = -100; x <= 100; ++x) for (int z = -100; z <= 100; ++z) corners.push_back({3.f * static_cast<float>(x), hill(3.f * static_cast<float>(x)), 3.f * static_cast<float>(z)});
        const auto block = [&](float x0, float z0, float height) { // 30 m square
            for (float x = x0; x <= x0 + 30.f; x += 3.f) for (float z = z0; z <= z0 + 30.f; z += 3.f) corners.push_back({x, hill(x0) + height, z});
        };
        block(200.f, 40.f, 20.f), block(-20.f, -60.f, 30.f), block(100.f, 0.f, 4.f);
        const BendSpikes found = bend_spikes({}, corners.size(), [&](std::size_t k) { return &corners[k].x; });
        check(found.buildings == 2, "two tall blocks, two points: neither the hill nor the low block");
        check(found.any({200.f, 40.f, 40.f}, {230.f, 60.f, 70.f}) && !found.any({0.f, 0.f, 150.f}, {30.f, 60.f, 180.f}) && !found.any({200.f, 20.f, 40.f}, {230.f, 30.f, 70.f}), "each where it stands");
        MapBendSettings s = settings(MapBendSettings::roll, 1.f, 0.f, 30.f, 150.f);
        s.spikes = 1.f;
        const MapBend b = map_bend(s, {});
        const float roof = hill(200.f) + 20.f;
        float highest = roof, at_edge = roof;
        for (float x = 200.f; x <= 230.f; x += 1.f) for (float z = 40.f; z <= 70.f; z += 1.f) highest = std::max(highest, spiked(b, found, {x, roof, z}).y);
        for (float z = 40.f; z <= 70.f; z += 1.f) at_edge = std::max(at_edge, spiked(b, found, {200.f, roof, z}).y);
        check(highest > roof + 30.f && highest <= 0.85f * 150.f, "its roof runs out into a long point, short of the tube's middle");
        check(at_edge < roof + 0.35f * (highest - roof), "its edges hardly move");
        const Vec3 foot{215.f, hill(200.f) - 3.f, 55.f}, near_roof{-5.f, hill(-20.f) + 30.f, -45.f};
        check(distance(spiked(b, found, foot), foot) == 0.f && distance(spiked(b, found, near_roof), near_roof) == 0.f, "its foot stays, and so does a building in the flat part");
        for (float x = 150.f; x < 260.f; x += 0.5f) { // no tear: a small step makes a small difference
            const float a = spiked(b, found, {x, roof, 55.f}).y, c = spiked(b, found, {x + 0.05f, roof, 55.f}).y;
            check(std::abs(a - c) < 1.5f, "side by side moves alike");
        }
        Vec3 lo, hi;
        check(bent_box(b, {200.f, hill(200.f), 40.f}, {230.f, roof, 70.f}, lo, hi, true), "its box is drawn");
        for (float x = 200.f; x <= 230.f; x += 2.f) for (float z = 40.f; z <= 70.f; z += 2.f) {
            const Vec3 q = bent(b, spiked(b, found, {x, roof, z}));
            check(q.x >= lo.x && q.y >= lo.y && q.z >= lo.z && q.x <= hi.x && q.y <= hi.y && q.z <= hi.z, "and holds the point");
        }
        const auto words = found.words();
        const std::size_t k = static_cast<std::size_t>((55.f - found.origin[1]) / 5.f) * BendSpikes::side + static_cast<std::size_t>((215.f - found.origin[0]) / 5.f);
        check(found.cells[k] && words[2 + k / 4][k % 4] == found.cells[k], "the table reads back");
    }
    std::printf(failures ? "map_bend: %d failures\n" : "map_bend: ok\n", failures);
    return failures ? 1 : 0;
}
