// HOST (Community Edition custom maps): bake_world_collision (src/park_collision.cpp), the park editor's collision builder
// fed with a map's own triangles. What a seam must come out as for the wheels to roll over it:
//  - a flat seam inside one mesh is a matched interior edge (byte 0x1A: flat, not convex, matched);
//  - an open border is an unmatched edge (0x80 set);
//  - a ramp that stands on a floor without sharing its vertices gets the floor as the neighbour of its foot edge (a concave
//    corner, matched), and floor tiles meeting in a T are flat and matched (the HOST resting-edge stage);
//  - a box on the floor keeps its convex corners, surfaces are carried, the triangles are one-sided.
#include "skate3/trunk_collision.hpp"
#include <cmath>
#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace skate3;

namespace {
int checks = 0;
void require(bool ok, const std::string& what) {
    if (!ok) throw std::runtime_error(what);
    ++checks;
}
WorldBakeTriangle tri(Vec3 a, Vec3 b, Vec3 c, std::uint16_t surface = 0x83, std::uint32_t mesh = 0) {
    WorldBakeTriangle t;
    t.points = {a, b, c};
    t.surface = surface;
    t.mesh = mesh;
    return t;
}
// A quad a, b, c, d (counter-clockwise seen from its front) as two triangles.
void quad(std::vector<WorldBakeTriangle>& out, Vec3 a, Vec3 b, Vec3 c, Vec3 d, std::uint16_t surface = 0x83, std::uint32_t mesh = 0) {
    out.push_back(tri(a, b, c, surface, mesh));
    out.push_back(tri(a, c, d, surface, mesh));
}
bool same(Vec3 a, Vec3 b) { return std::fabs(a.x - b.x) < 1e-4f && std::fabs(a.y - b.y) < 1e-4f && std::fabs(a.z - b.z) < 1e-4f; }
// The byte of the edge from a to b (either direction) of the first triangle that has it and passes `pick`.
template <class Pick> int edge_byte(const std::vector<Triangle>& tris, Vec3 a, Vec3 b, Pick pick) {
    for (const auto& t : tris) {
        if (!pick(t)) continue;
        for (std::size_t k = 0; k < 3; ++k)
            if ((same(t.points[k], a) && same(t.points[(k + 1) % 3], b)) || (same(t.points[k], b) && same(t.points[(k + 1) % 3], a))) return t.edges[k];
    }
    return -1;
}
Vec3 normal(const Triangle& t) {
    const Vec3 u{t.points[1].x - t.points[0].x, t.points[1].y - t.points[0].y, t.points[1].z - t.points[0].z};
    const Vec3 v{t.points[2].x - t.points[0].x, t.points[2].y - t.points[0].y, t.points[2].z - t.points[0].z};
    Vec3 n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
    const float l = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    return {n.x / l, n.y / l, n.z / l};
}
const auto any = [](const Triangle&) { return true; };
const auto up = [](const Triangle& t) { return normal(t).y > 0.99f; };
} // namespace

int main() {
    try {
        // ---- a floor of two quads sharing an edge (right handed, +Y up: counter-clockwise from above is +X then -Z)
        {
            std::vector<WorldBakeTriangle> in;
            quad(in, {0, 0, 0}, {0, 0, 2}, {2, 0, 2}, {2, 0, 0});
            quad(in, {2, 0, 0}, {2, 0, 2}, {4, 0, 2}, {4, 0, 0});
            ParkFuseStats stats;
            const auto out = bake_world_collision(in, 0.02f, &stats);
            require(out.size() == 4 && stats.triangles == 4 && stats.welded == 6, "the floor keeps its four triangles, 12 corners welded to 6");
            for (const auto& t : out) require(t.has_edges && t.has_surface && t.one_sided && t.surface == 0x83 && normal(t).y > 0.99f, "edges, surface 0x83, one sided, facing up");
            require((edge_byte(out, {2, 0, 0}, {2, 0, 2}, any) & 0xBF) == 0x1A, "the seam between the quads is flat and matched");
            require((edge_byte(out, {0, 0, 0}, {2, 0, 2}, any) & 0xBF) == 0x1A, "a quad's diagonal is flat and matched");
            require((edge_byte(out, {0, 0, 0}, {0, 0, 2}, any) & 0x80) != 0, "the floor's border is an open edge");
            require(stats.resting_edges == 0, "nothing rests on anything here");
        }
        // ---- floor tiles that meet in a T: the long tile's edge is not an edge of the two short ones
        {
            std::vector<WorldBakeTriangle> in;
            quad(in, {0, 0, 0}, {0, 0, 4}, {2, 0, 4}, {2, 0, 0}, 0x83, 0);
            quad(in, {2, 0, 0}, {2, 0, 2}, {4, 0, 2}, {4, 0, 0}, 0x83, 1);
            quad(in, {2, 0, 2}, {2, 0, 4}, {4, 0, 4}, {4, 0, 2}, 0x83, 1);
            ParkFuseStats stats;
            const auto out = bake_world_collision(in, 0.02f, &stats);
            require(stats.resting_edges >= 3, "the T junction's edges rest on the tile beside them");
            const int long_edge = edge_byte(out, {2, 0, 4}, {2, 0, 0}, any), short_edge = edge_byte(out, {2, 0, 0}, {2, 0, 2}, [](const Triangle& t) {
                return t.points[0].x > 1.9f && t.points[1].x > 1.9f && t.points[2].x > 1.9f; });
            require(long_edge >= 0 && (long_edge & 0xBF) == 0x1A, "the long tile's edge along the T is flat and matched");
            require(short_edge >= 0 && (short_edge & 0xBF) == 0x1A, "a short tile's edge along the T is flat and matched");
        }
        // ---- a ramp standing on a floor tile, no shared vertices, no bottom face: rises along +Z from the floor to 1 m over 3 m
        {
            std::vector<WorldBakeTriangle> in;
            quad(in, {-5, 0, -5}, {-5, 0, 5}, {5, 0, 5}, {5, 0, -5}, 0x83, 0);
            quad(in, {-1, 0, 0}, {-1, 1, 3}, {1, 1, 3}, {1, 0, 0}, 0x85, 1);          // the slope, facing up and back along -Z
            quad(in, {-1, 1, 3}, {-1, 0, 3}, {1, 0, 3}, {1, 1, 3}, 0x85, 1);          // its back wall, facing +Z
            ParkFuseStats stats;
            const auto out = bake_world_collision(in, 0.02f, &stats);
            const auto slope = [](const Triangle& t) { const auto n = normal(t); return n.y > 0.5f && n.z < -0.1f; };
            const auto wall = [](const Triangle& t) { return normal(t).z > 0.99f; };
            const int foot = edge_byte(out, {-1, 0, 0}, {1, 0, 0}, slope);
            require(foot >= 0 && (foot & 0x80) == 0, "the ramp's foot edge is matched (it rests on the floor)");
            require((foot & 0x20) == 0, "and concave: the floor rises into the ramp");
            const int back = edge_byte(out, {-1, 0, 3}, {1, 0, 3}, wall);
            require(back >= 0 && (back & 0x80) == 0 && (back & 0x20) == 0, "the back wall's foot is a matched concave corner with the floor");
            const int crest = edge_byte(out, {-1, 1, 3}, {1, 1, 3}, slope);
            require(crest >= 0 && (crest & 0x80) == 0 && (crest & 0x20) != 0, "the ramp's top edge is a matched convex edge");
            for (const auto& t : out) if (slope(t)) require(t.surface == 0x85, "the ramp keeps its own surface");
            require(stats.resting_edges >= 2, "the two foot edges were matched by the resting stage");
        }
        // ---- two boxes side by side from different objects: the faces between them go, the tops become one flat run
        {
            const auto box = [](std::vector<WorldBakeTriangle>& out, float x0, float x1, std::uint32_t mesh) {
                const float y0 = 0.f, y1 = 1.f, z0 = 0.f, z1 = 1.f;
                quad(out, {x0, y1, z0}, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, 0x83, mesh); // top
                quad(out, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, 0x83, mesh); // bottom
                quad(out, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {x1, y0, z0}, 0x83, mesh); // -Z side
                quad(out, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, 0x83, mesh); // +Z side
                quad(out, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, 0x83, mesh); // -X side
                quad(out, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x1, y0, z1}, 0x83, mesh); // +X side
            };
            std::vector<WorldBakeTriangle> in;
            box(in, 0.f, 1.f, 0);
            box(in, 1.f, 2.f, 1);
            ParkFuseStats stats;
            const auto out = bake_world_collision(in, 0.02f, &stats);
            require(stats.coincident == 4 && out.size() == 20, "the two touching faces are removed (4 triangles)");
            const int seam = edge_byte(out, {1, 1, 0}, {1, 1, 1}, up);
            require(seam >= 0 && (seam & 0xBF) == 0x1A, "the seam across the two tops is flat and matched");
            const int corner = edge_byte(out, {0, 1, 0}, {0, 1, 1}, up);
            require(corner >= 0 && (corner & 0x80) == 0 && (corner & 0x20) != 0, "a box's top corner edge is matched and convex");
        }
        // ---- ==== grown plants ==== the grown trees' trunks from their lines (skate3/trunk_collision.hpp)
        {
            CollisionAsset map;
            map.mesh_names = {"ground"};
            map.triangles.resize(2);
            std::istringstream lines("# a note\n"
                                     "trunk 10 5 -20 .32 .3 .1 0 3\n"     // leaning: one band and a point
                                     "trunk 10.1 5 -20 .9 .6 0 0 3 # elm\n" // a flared foot: four bands and a point, right through the first
                                     "trunk 0 0 0 .01 .01 0 0 3\n"
                                     "trunk 0 0 0 .3\n");
            const auto count = add_trunks(lines, map);
            require(count.trunks == 2 && count.refused == 2, "two trunks; the thread and the short line are refused");
            require(map.triangles.size() == 2 + 24 + 72 && !map.triangles[1].has_surface && map.mesh_names.size() == 2, "they come after the map's own triangles, none lost to each other");
            for (std::size_t i = 2; i < map.triangles.size(); ++i) {
                const auto& t = map.triangles[i];
                const bool first = i < 26;
                require(t.mesh == 1 && t.cluster == (first ? 1u : 2u) && t.surface == 0x3AA && t.one_sided && t.has_edges && t.has_surface, "wood, one sided, each trunk its own cluster");
                const Vec3 n = normal(t), m{(t.points[0].x + t.points[1].x + t.points[2].x) / 3.f, (t.points[0].y + t.points[1].y + t.points[2].y) / 3.f, (t.points[0].z + t.points[1].z + t.points[2].z) / 3.f};
                require(n.x * (m.x - (first ? 10.f + .1f * (m.y - 5.f) : 10.1f)) + n.z * (m.z + 20.f) > 0.f && n.y < 0.5f, "every side faces away from the trunk's middle and none can be stood on");
            }
            const float x = 10.1f + .6f * 1.0539f;
            const int side = edge_byte(map.triangles, {x, 6.5f, -20.f}, {x, 8.f, -20.f}, any);
            require(side >= 0 && (side & 0x80) == 0 && (side & 0x20) != 0, "the corner between two sides is matched and convex");
            drop_trunks(map);
            require(map.triangles.size() == 2 && map.triangles[0].mesh == 0 && map.mesh_names == std::vector<std::string>{"ground"}, "refused plants take their trunks along: the map's own collision is left");
            drop_trunks(map);
            require(map.triangles.size() == 2 && map.mesh_names.size() == 1, "a map without trunks stays as it is");
            // switched off they are not there at all: every query gives what it gives in the map alone (query_bounds gives whole leaves of its tree)
            CollisionAsset field;
            field.mesh_names = {"ground"};
            for (int i = 0; i < 40; ++i) for (int k = 0; k < 40; ++k) {
                const float u = static_cast<float>(i), v = static_cast<float>(k);
                field.triangles.push_back({}); field.triangles.back().points = {{{u, 0, v}, {u, 0, v + 1}, {u + 1, 0, v}}};
            }
            CollisionAsset planted = field;
            std::istringstream wood("trunk 11 0 7 .4 .3 0 0 3\ntrunk 25 0 30 .4 .3 0 0 3\n");
            add_trunks(wood, planted);
            const auto wooden = trunk_triangles(planted);
            planted.mesh_names.push_back("later");
            require(wooden.second > wooden.first && trunk_triangles(planted) == wooden, "found by their name, also with another mesh after them");
            const CollisionWorld bare(field), grown(planted);
            const auto near_first = [](const CollisionWorld& w) { return w.query_bounds({10, 0, 6}, {12, 1, 8}); };
            require(grown.has_trunks() && near_first(grown).size() > near_first(bare).size() && grown.static_tree_matches_serial_build(), "the trunks are found while they are solid");
            trunks_off = true;
            bool same = true;
            for (int i = 0; i < 39; ++i) for (int k = 0; k < 39; ++k) {
                const float u = static_cast<float>(i), v = static_cast<float>(k);
                same = same && bare.query_bounds({u, 0, v}, {u + 1, 1, v + 1}) == grown.query_bounds({u, 0, v}, {u + 1, 1, v + 1});
            }
            require(same && !grown.debug_raycast({9, 1, 7}, {1, 0, 0}, 4.f, false), "switched off, the map is the one without them");
            trunks_off = false;
            require(grown.debug_raycast({9, 1, 7}, {1, 0, 0}, 4.f, false).has_value(), "and solid again");
        }
        std::printf("world_collision_bake_tests: %d checks passed\n", checks);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "world_collision_bake_tests FAILED: %s\n", e.what());
        return 1;
    }
}
