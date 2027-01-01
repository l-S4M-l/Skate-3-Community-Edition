// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition, custom maps): how a custom map's materials reach the renderer (custom_map::visual_map). Transparency:
// a blended material's opacity is its albedo texel's alpha, so a material with an image and its own Alpha (glass) draws a copy
// of the image with that alpha folded in; a material with no opacity at all is not drawn.
#include "skate3/assets/custom_map.hpp"
#include <cmath>
#include <iostream>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::cout << (ok ? "  ok   " : "  FAIL ") << what << '\n';
    if (!ok) ++failures;
}
} // namespace

int main() {
    using namespace skate3::assets;
    try {
        custom_map::File file;
        custom_map::Texture image;
        image.name = "window.png";
        image.width = 2;
        image.height = 1;
        image.rgba = {200, 210, 220, 255, 10, 20, 30, 128}; // one opaque texel, one half see-through
        file.textures.push_back(image);

        const auto material = [](std::string name, std::int32_t albedo, float alpha, std::uint32_t mode) {
            custom_map::Material m;
            m.name = std::move(name);
            m.albedo = albedo;
            m.colour = {1.f, 1.f, 1.f, alpha};
            m.alpha_mode = mode;
            m.surface = "glass";
            return m;
        };
        file.materials.push_back(material("wall", 0, 1.f, 0));         // 0: opaque, the image as it is
        file.materials.push_back(material("glass", 0, 0.127f, 2));     // 1: the image, Alpha 0.127 (the 911 map's windows)
        file.materials.push_back(material("glass two", 0, 0.127f, 2)); // 2: the same image and opacity: shares the copy
        file.materials.push_back(material("helper", 0, 0.f, 2));       // 3: Alpha 0: never drawn
        file.materials.push_back(material("tint", -1, 0.5f, 2));       // 4: a plain colour at half opacity
        file.materials.push_back(material("smoke", 0, 1.f, 2));        // 5: blended by the image's own alpha only
        file.materials.push_back(material("baked", 0, 1.f, 0));        // 6: its lightmap is the whole light
        file.materials.push_back(material("no picture", 0, 1.f, 0));   // 7: asks for that without a lightmap
        file.materials[6].flags = file.materials[7].flags = 2;
        file.materials[6].lightmap = file.materials[0].lightmap = 0;
        for (std::uint32_t m = 0; m < 6; ++m)
            for (int corner = 0; corner < 3; ++corner) {
                custom_map::Vertex v{};
                v.position[0] = static_cast<float>(corner);
                v.position[2] = static_cast<float>(m);
                v.normal[1] = 1.f;
                v.material = m;
                file.vertices.push_back(v);
                file.indices.push_back(m * 3 + static_cast<std::uint32_t>(corner));
            }

        const SkateMap map = custom_map::visual_map(file, "test");
        check(map.materials.size() == 8 && map.geometry.vertices.size() == 18, "every material and vertex is kept");
        check(map.geometry.indices.size() == 15, "the triangle of the material with no opacity is left out (15 of 18 indices)");
        bool helper_drawn = false;
        for (const auto index : map.geometry.indices) helper_drawn |= map.geometry.vertices.at(index).material == 4; // one-based
        check(!helper_drawn, "none of the drawn triangles uses the unseen material");

        check(map.materials[0].host_sun_lit && !map.materials[6].host_sun_lit && map.materials[7].host_sun_lit,
              "only a lightmap marked as the whole light takes the live sun out");
        const auto texture = [&](std::size_t m) -> const SkateTexture& { return map.textures.at(map.materials.at(m).textures[0] - 1); };
        check(map.materials[0].alpha_mode == 0 && map.materials[0].textures[0] == 1 && map.materials[0].retail.has_value(),
              "an opaque material keeps the image itself and the retail program");
        check(map.materials[1].alpha_mode == 2 && !map.materials[1].retail, "glass is blended, on the renderer's plain path");
        const SkateTexture& faded = texture(1);
        check(map.materials[1].textures[0] != 1 && faded.width == 2 && faded.height == 1 && faded.rgba.size() == 8,
              "glass with an image draws its own copy of it");
        check(faded.rgba[0] == 200 && faded.rgba[1] == 210 && faded.rgba[2] == 220 && faded.rgba[4] == 10, "the copy keeps the image's colours");
        check(faded.rgba[3] == 32 && faded.rgba[7] == 16, "its alpha is the image's x the material's (255 -> 32, 128 -> 16 at Alpha 0.127)");
        check(map.materials[2].textures[0] == map.materials[1].textures[0], "a second material with the same image and Alpha shares the copy");
        check(file.textures[0].rgba[3] == 255 && map.textures[0].rgba[3] == 255, "the image itself is not changed");
        const SkateTexture& tint = texture(4);
        check(tint.width == 1 && tint.height == 1 && tint.rgba.size() == 4 && tint.rgba[3] == 128, "a plain colour carries its Alpha in its 1 x 1 texture");
        check(map.materials[5].alpha_mode == 2 && map.materials[5].textures[0] == 1, "Alpha 1 with a blended image keeps the image (its own alpha blends)");

        { // ==== the sea ==== a map's plain open water takes over the harbour's sea; a pool with a picture, a waterfall and a floor do not
            SkateMap harbour;
            for (const char* name : {"other", "normal", "cube"}) {
                SkateTexture picture;
                picture.name = name, picture.width = picture.height = 1, picture.rgba = {1, 2, 3, 255};
                harbour.textures.push_back(picture);
            }
            harbour.materials.resize(2);
            for (auto& m : harbour.materials) m.retail.emplace();
            harbour.materials[0].retail->shader = "environment.default";
            harbour.materials[1].retail->shader = "ocean.default";
            harbour.materials[1].retail->bindings = {{"normal", 2, 0, false, false}, {"environment", 3, 0, false, false}, {"lightmap", 0, 1, true, true}};
            const auto corner = [&](std::uint32_t m, float x, float z, float u, float v) {
                SkateVertex c{};
                c.position[0] = x, c.position[2] = z, c.normal[1] = 1.f, c.uv[0] = u, c.uv[1] = v, c.lightmap_uv[0] = 0.7f, c.lightmap_uv[1] = 0.8f, c.material = m;
                harbour.geometry.indices.push_back(static_cast<std::uint32_t>(harbour.geometry.vertices.size()));
                harbour.geometry.vertices.push_back(c);
            };
            corner(1, 0, 0, 0, 0), corner(1, 9000, 0, 1, 0), corner(1, 0, 9000, 0, 1);      // the largest triangle is not the sea's
            corner(2, 0, 0, 5, 5), corner(2, 10, 0, 9, 9), corner(2, 0, 10, 1, 1);          // a small one of the sea's, bent
            corner(2, 100, 50, 3, 7), corner(2, 500, 50, 4, 7), corner(2, 100, 450, 3, 6);  // its largest: 400 m a picture, v against z
            custom_map::File bay;
            bay.textures.push_back(image);
            bay.materials = {material("sea", -1, 1.f, 0), material("pool", 0, 1.f, 0), material("fall", -1, 1.f, 0), material("floor", -1, 1.f, 0), material("clear", -1, 0.5f, 2)};
            for (auto& m : bay.materials) m.surface = m.name == "floor" ? "concrete" : "water";
            for (std::uint32_t m = 0; m < 5; ++m)
                for (int k = 0; k < 3; ++k) {
                    custom_map::Vertex v{};
                    v.position[0] = k == 1 ? 800.f : 0.f, v.position[2] = k == 2 ? 200.f : 0.f, v.normal[m == 2 ? 0 : 1] = 1.f, v.material = m;
                    bay.indices.push_back(static_cast<std::uint32_t>(bay.vertices.size()));
                    bay.vertices.push_back(v);
                }
            check(custom_map::sea_materials(bay) == std::vector<bool>{true, false, false, false, false}, "only flat, plain, opaque water is open sea");
            SkateMap drawn = custom_map::visual_map(bay, "bay");
            const SkateMap before = drawn;
            check(custom_map::borrow_sea(drawn, bay, harbour) == 1, "one material takes over the harbour's sea");
            const auto& sea = drawn.materials[0];
            check(sea.retail && sea.retail->shader == "ocean.default" && sea.name == "sea" && sea.physics == before.materials[0].physics && !sea.host_sun_lit,
                  "it has the sea's program and keeps its own name and ground");
            check(drawn.textures.size() == before.textures.size() + 2 && drawn.textures.at(sea.retail->bindings[0].texture - 1).name == "normal" &&
                      drawn.textures.at(sea.retail->bindings[1].texture - 1).name == "cube" && sea.retail->bindings[2].texture == 0,
                  "only the pictures it uses come along, and its bindings point at them");
            const auto& v = drawn.geometry.vertices;
            check(std::abs(v[1].uv[0] - 2.f) < 1e-5f && std::abs(v[1].uv[1]) < 1e-5f && std::abs(v[2].uv[0]) < 1e-5f && std::abs(v[2].uv[1] + 0.5f) < 1e-5f && v[2].lightmap_uv[1] == 0.8f,
                  "its pictures lie as large and as turned as on the harbour's largest sea triangle");
            bool same = true;
            for (std::size_t m = 1; m < 5; ++m) same = same && drawn.materials[m].retail.has_value() == before.materials[m].retail.has_value() &&
                                                       (!before.materials[m].retail || drawn.materials[m].retail->shader == before.materials[m].retail->shader) && v[m * 3 + 1].uv[0] == before.geometry.vertices[m * 3 + 1].uv[0];
            check(same, "nothing else of the map changes");
            harbour.materials[1].retail->shader = "water.default";
            drawn = before;
            check(custom_map::borrow_sea(drawn, bay, harbour) == 0 && drawn.textures.size() == before.textures.size() && drawn.materials[0].retail->shader == before.materials[0].retail->shader,
                  "a world without a sea changes nothing");
        }
        { // ==== the far level ==== three cells of a map pack 32 m apart, and one 500 m away
            custom_map::File big;
            for (int i = 0; i < 5; ++i) big.materials.push_back(material("m" + std::to_string(i), -1, i == 4 ? 0.5f : 1.f, i == 3 ? 1u : i == 4 ? 2u : 0u)); // 3 cut-out, 4 glass
            const auto run = [&](std::uint32_t cell, std::uint32_t m, float x, float from, float to, float width = 1.f) {
                custom_map::LodIsland l;
                l.first_triangle = static_cast<std::uint32_t>(big.indices.size() / 3);
                l.triangle_count = 1;
                l.cell = cell;
                l.from_distance = from, l.to_distance = to;
                l.minimum = {x, 1.f, 1.f}, l.maximum = {x + width, 1.f, 1.f};
                for (int corner = 0; corner < 3; ++corner) {
                    custom_map::Vertex v{};
                    v.position[0] = x + (corner == 1 ? width : 0.f), v.position[1] = v.position[2] = 1.f;
                    v.material = m;
                    big.indices.push_back(static_cast<std::uint32_t>(big.vertices.size()));
                    big.vertices.push_back(v);
                }
                big.lods.push_back(l);
            };
            run(0, 0, 1.f, 0.f, 48.f), run(0, 0, 1.f, 48.f, INFINITY), run(0, 1, 1.f, 0.f, INFINITY), run(0, 4, 1.f, 0.f, INFINITY);
            run(1, 0, 33.f, 0.f, INFINITY), run(1, 3, 33.f, 0.f, INFINITY);
            run(2, 2, 65.f, 0.f, 200.f), run(2, 2, 65.f, 200.f, INFINITY);
            run(3, 0, 501.f, 0.f, INFINITY);
            run(4, 0, 2.f, 0.f, INFINITY, 300.f); // a cell wider than a block
            const std::size_t runs = big.lods.size(), triangles = big.indices.size() / 3;
            custom_map::merge_far_cells(big);
            const auto& l = big.lods;
            check(l.size() == runs + 2 && big.indices.size() / 3 == triangles + 5, "the near cells' last levels are added once more: one run per kind (4 opaque triangles, 1 cut-out)");
            check(l[0].block == 1 && l[3].block == 1 && l[7].block == 1 && l[8].block == 0 && l[9].block == 0 && !l[0].merged,
                  "their cells belong to the block; a lone run and a cell wider than a block stay as they are");
            const auto& far = l[runs];
            check(far.merged && far.block == 1 && far.first_triangle == triangles && far.triangle_count == 4 && far.from_distance == 200.f && far.to_distance == INFINITY,
                  "the block's run begins where every cell in it is at its last level (200 m)");
            check(far.minimum[0] == 1.f && far.maximum[0] == 66.f && far.cell > 4 && l[runs + 1].cell == far.cell, "its box holds them all, its cell is its own");
            check(big.indices[triangles * 3] == 3 && l[runs + 1].triangle_count == 1 && big.vertices[big.indices[std::size_t{l[runs + 1].first_triangle} * 3]].material == 3,
                  "it draws the last level's own triangles, the cut-out ones apart");
            check(custom_map::visual_lods(big).size() == l.size() && custom_map::visual_map(big, "big").geometry.indices.size() == big.indices.size(), "the drawn map holds them too");
        }
    } catch (const std::exception& e) {
        std::cout << "  FAIL exception: " << e.what() << '\n';
        ++failures;
    }
    std::cout << (failures ? "custom_map_material_tests FAILED\n" : "custom_map_material_tests passed\n");
    return failures ? 1 : 0;
}
