// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== grown plants ==== HOST: the grown trees' trunks as they are drawn, solid. The map's own collision keeps every triangle it has; the
// prisms come after them. One line a trunk that can be reached and that the game's own trunk does not cover (<folder>/trunks-<map>.txt):
//   trunk X Y Z RADIUS RADIUS_AT_1.5 LEAN_X LEAN_Z HEIGHT     metres; # starts a note
// X Y Z: the middle of the bark on the ground. LEAN: how far the trunk moves sideways a metre up. Above 1.5 m the radius stays.
#include "skate3/park_collision.hpp"
#include <algorithm>
#include <cmath>
#include <istream>
#include <sstream>
#include <string>

namespace skate3 {
struct TrunkCount { std::uint32_t trunks{}, refused{}; };
inline TrunkCount add_trunks(std::istream& lines, CollisionAsset& asset) {
    constexpr std::uint16_t wood = 0x3AA; // the word most of the game's own trunks carry, in all six maps: sound 42, physics 7 (a jump is not turned to land on it)
    const auto mesh = static_cast<std::uint32_t>(asset.mesh_names.size()); // (a small number: the collision picture keeps 16 bits of it)
    TrunkCount count;
    for (std::string line; std::getline(lines, line);) {
        std::istringstream s(line.substr(0, line.find('#')));
        std::string what;
        if (!(s >> what)) continue;
        float x{}, y{}, z{}, foot{}, r{}, lean_x{}, lean_z{}, height{};
        const bool whole = what == "trunk" && s >> x >> y >> z >> foot >> r >> lean_x >> lean_z >> height;
        const auto thick = [](float v) { return v >= .04f && v <= 4.f; };
        if (!whole || !thick(foot) || !thick(r) || !(height >= .5f && height <= 30.f) || !(std::max({std::abs(x), std::abs(y), std::abs(z)}) <= 1e5f) || count.trunks >= 100000 || !(std::hypot(lean_x, lean_z) < 2.f)) { ++count.refused; continue; }
        struct Ring { float up, r; };
        std::vector<Ring> rings{{-.3f - foot, foot}}; // under the ground, on a slope too; open below: a ray down from inside still finds the ground
        if (foot > r + .06f) { // the roots' flare: half of it is gone at the third ring, on every model
            const float chest = std::min(height, 1.5f);
            rings.push_back({0.f, foot});
            rings.push_back({std::min(.4f * foot, .5f * chest), .5f * (foot + r)});
            if (height > 1.5f) rings.push_back({chest, r});
        }
        rings.push_back({height, r});
        rings.push_back({height + 2.5f * r, 0.f}); // a point: nobody stands on it
        const int sides = foot < .25f ? 6 : 8; // (forests: 18 triangles a slim trunk, 24 a plain one, 72 a big one with its roots)
        const float swell = sides == 6 ? 1.0996f : 1.0539f; // corners this much outside the circle: the prism has the circle's area
        const auto corner = [&](const Ring& q, int k) {
            const float a = 6.2831853f * static_cast<float>(k % sides) / static_cast<float>(sides);
            return Vec3{x + lean_x * q.up + q.r * swell * std::cos(a), y + q.up, z + lean_z * q.up + q.r * swell * std::sin(a)};
        };
        std::vector<WorldBakeTriangle> prism;
        for (std::size_t i = 1; i < rings.size(); ++i)
            for (int k = 0; k < sides; ++k) {
                const Vec3 a = corner(rings[i - 1], k), b = corner(rings[i - 1], k + 1), c = corner(rings[i], k), d = corner(rings[i], k + 1);
                prism.push_back({{a, c, b}, wood, 0});
                if (rings[i].r > 0.f) prism.push_back({{b, c, d}, wood, 0});
            }
        ++count.trunks;
        for (auto& t : bake_world_collision(prism, .001f)) { // (the game's own builder: the corners' edge bytes)
            t.mesh = mesh;
            t.cluster = count.trunks; // each trunk its own query mesh (retail_collision_world)
            asset.triangles.push_back(t);
        }
    }
    if (count.trunks) asset.mesh_names.push_back("TRUNKS");
    return count;
}
// Takes them out again (their trees could not be read after all): the asset is as it was before add_trunks.
inline void drop_trunks(CollisionAsset& asset) {
    if (asset.mesh_names.empty() || asset.mesh_names.back() != "TRUNKS") return;
    asset.mesh_names.pop_back();
    std::erase_if(asset.triangles, [mesh = asset.mesh_names.size()](const Triangle& t) { return t.mesh == mesh; });
}
} // namespace skate3
