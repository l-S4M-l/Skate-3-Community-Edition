// board_world::split_query_runs (HOST, frame rate, dmo-frame-drops 2026-11-17): the query meshes of a world copy whose appended
// DMO / park triangles keep their models' local ids are cut into compact runs. The order of the triangles is kept, so every query must
// return exactly what it returned over the merged meshes: the toolkit's line candidates and the ground geometry search's line hits
// (SceneService::query_lines, 82C20BF0's batch). Data-free: a synthetic static grid plus copies of one box model scattered over 400 m.
#include "offboard_contacts.hpp"
#include "skate3/trunk_collision.hpp"
#include <chrono>
#include <cstdio>
#include <random>
#include <sstream>
#include <vector>

namespace bw = skate3::viewer::reference::offboard::board_world;
namespace gq = skate3::viewer::reference::offboard::ground_query;
namespace gqs = skate3::viewer::reference::offboard::ground_query_scene;
using skate3::Triangle;
using skate3::Vec3;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}
Triangle tri(Vec3 a, Vec3 b, Vec3 c, std::uint32_t mesh, std::uint32_t cluster, std::uint16_t surface) {
    Triangle t;
    t.points = {a, b, c};
    t.mesh = mesh; t.cluster = cluster; t.surface = surface; t.has_surface = true;
    return t;
}
// A 1 m box (12 triangles), model ids mesh 0 / cluster 0 like a decoded DMO ClusteredMesh, at `o` with height h.
void add_box(std::vector<Triangle>& out, Vec3 o, float w, float h, float d, std::uint16_t surface) {
    const Vec3 p[8]{{o.x, o.y, o.z}, {o.x + w, o.y, o.z}, {o.x + w, o.y, o.z + d}, {o.x, o.y, o.z + d},
                    {o.x, o.y + h, o.z}, {o.x + w, o.y + h, o.z}, {o.x + w, o.y + h, o.z + d}, {o.x, o.y + h, o.z + d}};
    const int f[12][3]{{0, 2, 1}, {0, 3, 2}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}};
    for (const auto& q : f) out.push_back(tri(p[q[0]], p[q[1]], p[q[2]], 0, 0, surface));
}

// HOST performance (research/PERFORMANCE.md): the parallel build (chunked per-triangle tables, the triangle hierarchy's top halves
// on their own threads) must build exactly the serial build's world: every table, both hierarchies and their orders.
void parallel_build_identical() {
    skate3::CollisionAsset big;
    big.name = "parallel";
    std::mt19937 rng(77);
    std::uniform_real_distribution<float> where(-900.f, 900.f), lift(-5.f, 40.f), size(0.05f, 6.f);
    for (int k = 0; k < 300000; ++k) {
        const Vec3 o{where(rng), lift(rng), where(rng)};
        const Vec3 b{o.x + size(rng), o.y + size(rng) - 3.f, o.z + size(rng)}, c{o.x - size(rng), o.y + size(rng), o.z + size(rng)};
        // runs of 1..40 triangles per (mesh, cluster); every 997th a degenerate one (left out and counted)
        const auto cluster = static_cast<std::uint32_t>(k / (1 + k % 40));
        if (k % 997 == 0) big.triangles.push_back(tri(o, o, o, 0, cluster, 3));
        else big.triangles.push_back(tri(o, b, c, 0, cluster, static_cast<std::uint16_t>(1 + k % 7)));
    }
    std::size_t invalid_parallel = 0, invalid_serial = 0;
    bw::BoardWorld::set_parallel_build(true);
    const bw::BoardWorld parallel = bw::retail_collision_world(big, &invalid_parallel);
    bw::BoardWorld::set_parallel_build(false);
    const bw::BoardWorld serial = bw::retail_collision_world(big, &invalid_serial);
    bw::BoardWorld::set_parallel_build(true);
    check(invalid_parallel == invalid_serial && invalid_serial > 0, "parallel build: the same invalid triangles left out");
    check(parallel.triangles().size() == serial.triangles().size(), "parallel build: the same triangle count");
    check(parallel.structure_fingerprint() == serial.structure_fingerprint(), "parallel build: identical tables and hierarchies");
    std::uniform_real_distribution<float> probe(-950.f, 950.f), len(-30.f, 30.f);
    for (int q = 0; q < 2000; ++q) {
        const skate3::viewer::reference::offboard::Vector3 a{probe(rng), probe(rng) * 0.05f, probe(rng)};
        const skate3::viewer::reference::offboard::Vector3 e{a.x + len(rng), a.y + len(rng), a.z + len(rng)};
        if (parallel.line_candidates(a, e, 0.3f) != serial.line_candidates(a, e, 0.3f)) { check(false, "parallel build: line candidates"); break; }
    }
    std::printf("parallel build: %zu triangles (%zu left out), fingerprint %016llx\n", parallel.triangles().size(), invalid_parallel,
                static_cast<unsigned long long>(parallel.structure_fingerprint()));
}
// A custom map's collision is one mesh (bake_world_collision). On foot, the thick ground lines must find what they find in the same
// triangles cut into compact runs, and without testing every triangle of the map (Prototype 2's city: 39 fps, frames of 0.8 s).
void one_mesh_map() {
    skate3::CollisionAsset map;
    map.name = "one mesh";
    std::mt19937 rng(5);
    std::uniform_real_distribution<float> where(-390.f, 390.f), size(0.3f, 3.f);
    for (int x = 0; x < 400; ++x) // a bumpy 800 m ground, 320,000 triangles, in an order that runs along it
        for (int z = 0; z < 400; ++z) {
            const auto at = [&](int i, int j) { return Vec3{-400.f + 2.f * i, 0.1f * static_cast<float>((i * 7 + j * 13) % 5), -400.f + 2.f * j}; };
            map.triangles.push_back(tri(at(x, z), at(x, z + 1), at(x + 1, z), 0, 0, 1));
            map.triangles.push_back(tri(at(x + 1, z), at(x, z + 1), at(x + 1, z + 1), 0, 0, 2));
        }
    for (int k = 0; k < 3000; ++k) add_box(map.triangles, {where(rng), 0.f, where(rng)}, size(rng), size(rng), size(rng), 3);
    const bw::BoardWorld whole = bw::retail_collision_world(map);
    bw::split_query_runs(map.triangles, 0, 64, 8.f);
    const bw::BoardWorld runs = bw::retail_collision_world(map);
    check(whole.query_metadata().meshes.size() == 1 && runs.query_metadata().meshes.size() > 1000, "one mesh: the map is one query mesh, its copy is cut");
    std::size_t hits = 0;
    double whole_ms = 0.0;
    for (int q = 0; q < 300; ++q) {
        const auto& t = map.triangles[q % 2 ? 320000 + rng() % 36000 : rng() % 320000];
        gq::GroundQueryPacket packet;
        packet.context.matching_id_2952 = -1;
        for (std::size_t l = 0; l < packet.lines.size(); ++l) {
            const float s = -0.45f + 0.15f * static_cast<float>(l);
            packet.lines[l] = gq::Line{{t.points[0].x + s, t.points[0].y + 1.f, t.points[0].z - s}, {t.points[0].x + s, t.points[0].y - 1.5f, t.points[0].z - s}, 0.05f};
        }
        const auto began = std::chrono::steady_clock::now();
        const auto a = gqs::SceneService{&whole}.query_lines(packet);
        whole_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        const auto b = gqs::SceneService{&runs}.query_lines(packet);
        for (std::size_t l = 0; l < a.size(); ++l) {
            check(a[l].has_value() == b[l].has_value(), "one mesh: hit / miss identical");
            if (!a[l] || !b[l]) continue;
            ++hits;
            check(a[l]->fraction == b[l]->fraction && a[l]->packed_surface == b[l]->packed_surface && a[l]->position.y == b[l]->position.y && a[l]->face_normal.y == b[l]->face_normal.y,
                  "one mesh: hits identical");
        }
    }
    std::printf("one mesh of %zu triangles: %zu hits compared, %.4f ms per 7-line batch\n", whole.triangles().size(), hits, whole_ms / 300);
    check(hits > 1000, "one mesh: the queries hit something");
    check(whole_ms / 300 < 2.0, "one mesh: a batch does not test the whole map");
}
} // namespace

int main() {
    parallel_build_identical();
    one_mesh_map();
    skate3::CollisionAsset asset;
    asset.name = "split";
    // the static part: a 400 x 400 m ground of 10 m cells, one retail-like cluster per 4 x 4 cells
    for (int x = 0; x < 40; ++x)
        for (int z = 0; z < 40; ++z) {
            const float x0 = -200.f + 10.f * x, z0 = -200.f + 10.f * z;
            const std::uint32_t cluster = static_cast<std::uint32_t>((x / 4) * 10 + z / 4);
            asset.triangles.push_back(tri({x0, 0.f, z0}, {x0, 0.f, z0 + 10.f}, {x0 + 10.f, 0.f, z0}, 0, cluster, 1));
            asset.triangles.push_back(tri({x0 + 10.f, 0.f, z0}, {x0, 0.f, z0 + 10.f}, {x0 + 10.f, 0.f, z0 + 10.f}, 0, cluster, 1));
        }
    { // No Invisible Walls (Mods > Other): an upright out-of-bounds slab is left out of the off-board queries while the switch is on
        skate3::CollisionAsset edge = asset;
        const auto ground = edge.triangles.size();
        for (const float z : {50.f, 53.f}) // one piece: two sides and the top between them
            edge.triangles.push_back(tri({-20.f, 0.f, z}, {20.f, 0.f, z}, {20.f, 30.f, z}, 0, 900, 1));
        edge.triangles.push_back(tri({20.f, 30.f, 50.f}, {20.f, 30.f, 53.f}, {20.f, 0.f, 50.f}, 0, 900, 1));
        for (std::size_t i = ground; i < edge.triangles.size(); ++i) { edge.triangles[i].surface = 0x300; edge.triangles[i].has_surface = true; }
        const bw::BoardWorld world = bw::retail_collision_world(edge);
        const auto walls = [&] {
            std::size_t n = 0;
            for (const auto i : world.line_candidates({5.f, 1.f, 45.f}, {5.f, 1.f, 58.f}, 0.3f)) n += i >= ground;
            return n;
        };
        check(walls() > 0 && !world.switched_off(ground), "switch off: the slab is found");
        skate3::invisible_walls_off = true;
        check(walls() == 0 && world.switched_off(ground) && !world.switched_off(0), "switch on: the slab is gone, the ground stays");
        skate3::invisible_walls_off = false;
    }
    { // ==== grown plants ==== the new trees' trunks, after the map's triangles: solid, and in no query while they are off
        skate3::CollisionAsset grown = asset;
        grown.mesh_names = {"MAP"};
        std::istringstream lines("trunk 5 0 5 .3 .25 0 0 3\n");
        const auto ground = grown.triangles.size();
        check(skate3::trunk_triangles(grown).second == 0 && skate3::add_trunks(lines, grown).trunks == 1 &&
                  skate3::trunk_triangles(grown) == std::pair(static_cast<std::uint32_t>(ground), static_cast<std::uint32_t>(grown.triangles.size())), "the trunk's triangles come last");
        const auto end = grown.triangles.size();
        grown.triangles.push_back(tri({40.f, 0.f, 40.f}, {40.f, 2.f, 40.f}, {42.f, 0.f, 40.f}, 0, 902, 1)); // (a placed object after them)
        const bw::BoardWorld copy = bw::retail_collision_world(grown);
        skate3::CollisionAsset alone = grown;
        alone.triangles.pop_back();
        const skate3::CollisionWorld world(std::move(alone));
        const auto met = [&] {
            std::size_t n = 0;
            for (const auto i : copy.line_candidates({5.f, 1.f, 3.f}, {5.f, 1.f, 7.f}, 0.1f)) n += i >= ground;
            for (const auto i : world.query_bounds({4.f, .5f, 4.f}, {6.f, 1.5f, 6.f})) n += i >= ground;
            return n + (world.debug_raycast({5.f, 1.f, 3.f}, {0.f, 0.f, 1.f}, 3.f, false) ? 1u : 0u);
        };
        check(world.has_trunks() && met() > 2 && !copy.switched_off(ground), "a trunk is solid");
        skate3::trunks_off = true;
        check(met() == 0 && copy.switched_off(ground) && copy.switched_off(end - 1) && !copy.switched_off(end) && !copy.switched_off(0), "trunks off: gone, the ground and what was placed stay");
        skate3::trunks_off = false;
    }
    { // the street objects of a world copy (user 2026-12-23, invisible but solid): one that is not spawned is in no query
        skate3::CollisionAsset street = asset;
        street.triangles.push_back(tri({0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, 0, 901, 1)); // left out: the objects' starts move with it
        std::vector<bw::BoardWorld::StreetObject> objects;
        for (int k = 0; k < 2; ++k) {
            objects.push_back({static_cast<std::uint32_t>(street.triangles.size()), 7u + static_cast<std::uint64_t>(k)});
            add_box(street.triangles, {10.f * k, 0.f, 0.f}, 1.f, 1.f, 1.f, 2);
        }
        std::size_t invalid = 0;
        bw::BoardWorld world = bw::retail_collision_world(street, &invalid, objects);
        const auto solid = [&](float x) { // triangles above the ground under a line through the box
            std::size_t n = 0;
            for (const auto i : world.line_candidates({x, 3.f, 0.f}, {x, -1.f, 0.f}, 0.1f)) n += i >= asset.triangles.size();
            return n > 0;
        };
        check(invalid == 1, "the sliver is left out");
        check(!solid(0.f) && !solid(10.f), "nothing spawned: neither object is solid");
        world.show_street_objects([](std::uint64_t id) { return id == 8u; });
        check(!solid(0.f) && solid(10.f) && !world.switched_off(0), "only the spawned object is solid, the ground always");
        world.show_street_objects([](std::uint64_t id) { return id == 7u; });
        check(solid(0.f) && !solid(10.f), "taken away again: its place is free");
    }
    const std::size_t static_count = asset.triangles.size();
    // the appended part: 300 boxes of a few sizes scattered over the map (DMO instances, all mesh 0 / cluster 0), then a 30 m long
    // strip of 600 triangles (a fused park: one mesh 0 / cluster 0)
    std::mt19937 rng(1234);
    std::uniform_real_distribution<float> where(-190.f, 190.f), size(0.4f, 3.f);
    for (int k = 0; k < 300; ++k) add_box(asset.triangles, {where(rng), 0.f, where(rng)}, size(rng), size(rng), size(rng) * 3.f, static_cast<std::uint16_t>(2 + k % 5));
    for (int k = 0; k < 300; ++k) {
        const float x0 = 20.f + 0.1f * k;
        asset.triangles.push_back(tri({x0, 0.5f, 20.f}, {x0, 0.5f, 22.f}, {x0 + 0.1f, 0.6f, 20.f}, 0, 0, 9));
        asset.triangles.push_back(tri({x0 + 0.1f, 0.6f, 20.f}, {x0, 0.5f, 22.f}, {x0 + 0.1f, 0.6f, 22.f}, 0, 0, 9));
    }
    const bw::BoardWorld merged = bw::retail_collision_world(asset);
    skate3::CollisionAsset split_asset = asset;
    bw::split_query_runs(split_asset.triangles, static_count, 64, 8.f);
    const bw::BoardWorld split = bw::retail_collision_world(split_asset);
    std::printf("query meshes: merged %zu, split %zu (static %zu triangles, appended %zu)\n", merged.query_metadata().meshes.size(),
                split.query_metadata().meshes.size(), static_count, asset.triangles.size() - static_count);
    check(split.triangles().size() == merged.triangles().size(), "same triangle count");
    check(split.query_metadata().meshes.size() > merged.query_metadata().meshes.size() + 300, "the appended part is split per instance");
    for (std::size_t i = 0; i < static_count; ++i)
        check(split_asset.triangles[i].mesh == asset.triangles[i].mesh && split_asset.triangles[i].cluster == asset.triangles[i].cluster,
              "static triangles untouched");
    std::size_t largest = 0;
    for (const auto& m : split.query_metadata().meshes)
        if (m.triangle_range.start >= static_count) {
            largest = std::max(largest, m.triangle_range.end - m.triangle_range.start);
            const auto& b = m.local_bounds;
            check(b.max.x - b.min.x <= 8.f + 3.f && b.max.z - b.min.z <= 9.f + 3.f, "appended runs are compact (extent cap; one triangle may exceed it)");
        }
    check(largest <= 64, "appended runs hold at most 64 triangles");

    // the same queries over both worlds
    std::uniform_real_distribution<float> along(-1.f, 1.f), radius(0.f, 0.3f), height(0.05f, 2.5f);
    std::size_t hits = 0, candidates = 0;
    for (int q = 0; q < 1500; ++q) {
        // half near the boxes / strip, half anywhere
        const Vec3 c = q % 2 ? Vec3{where(rng), height(rng), where(rng)}
                             : [&] { const auto& t = asset.triangles[static_count + static_cast<std::size_t>(rng() % (asset.triangles.size() - static_count))];
                                     return Vec3{t.points[0].x + along(rng), height(rng), t.points[0].z + along(rng)}; }();
        const skate3::viewer::reference::offboard::Vector3 start{c.x, c.y + 1.f, c.z}, end{c.x + along(rng) * 2.f, c.y - 2.f, c.z + along(rng) * 2.f};
        const float r = radius(rng);
        const auto a = merged.line_candidates(start, end, r), b = split.line_candidates(start, end, r);
        check(a == b, "line_candidates identical");
        candidates += a.size();
        gq::GroundQueryPacket packet;
        packet.context.matching_id_2952 = -1;
        for (std::size_t l = 0; l < packet.lines.size(); ++l) {
            const float s = static_cast<float>(l) * 0.15f;
            packet.lines[l] = gq::Line{{start.x + s, start.y, start.z - s}, {end.x + s, end.y, end.z - s}, r};
        }
        const auto ha = gqs::SceneService{&merged}.query_lines(packet), hb = gqs::SceneService{&split}.query_lines(packet);
        for (std::size_t l = 0; l < ha.size(); ++l) {
            check(ha[l].has_value() == hb[l].has_value(), "query_lines hit / miss identical");
            if (ha[l] && hb[l]) {
                ++hits;
                check(ha[l]->fraction == hb[l]->fraction && ha[l]->packed_surface == hb[l]->packed_surface && ha[l]->position.x == hb[l]->position.x &&
                          ha[l]->position.y == hb[l]->position.y && ha[l]->position.z == hb[l]->position.z && ha[l]->face_normal.y == hb[l]->face_normal.y,
                      "query_lines hits identical");
            }
        }
    }
    std::printf("1500 queries: %zu line candidates, %zu line hits compared\n", candidates, hits);
    check(hits > 1000, "the queries hit something");
    if (failures) { std::printf("board_world_split: %d failures\n", failures); return 1; }
    std::printf("board_world_split: ok\n");
    return 0;
}
