// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 sun ==== (assets/world_district.hpp WorldSky::Sun) the sun card stays drawn however the camera looks, on a made-up map; then,
// with the player's Skate 1 (SKATE1_DATA: its disc image or data folder; skipped without it), the quad, its two pictures, its direction
// against Skate 1's light and the unchanged dome.
#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/hud_style.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/world_district.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/render/visual_map.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace skate3::assets;
namespace render = skate3::render;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::printf("FAIL: %s\n", what); }
}

void check_card() {
    SkateMap map;
    SkateTexture texture;
    texture.name = "sun";
    texture.width = texture.height = 1;
    texture.rgba = {255, 255, 65, 255};
    map.textures.push_back(texture);
    SkateMaterial m;
    m.retail.emplace().shader = "model_transparentincandescent";
    m.retail->parameters.push_back({"__skate1_sun", {"1"}});
    m.retail->parameters.push_back({"__skate1_effect", {"transparentincandescent"}});
    m.skate2_program = true; // (as apply_skate1_programs leaves it)
    m.textures[0] = 1;
    m.alpha_mode = 2;
    m.skate2_additive = true;
    m.uv_scroll_params = 1;
    map.materials.push_back(m);
    for (int i = 0; i < 3; ++i) { // one point, the corners in the normals
        SkateVertex v{};
        v.position[0] = 1.f;
        v.normal[i] = 1000.f;
        v.material = 1;
        map.geometry.vertices.push_back(v);
        map.geometry.indices.push_back(static_cast<std::uint32_t>(i));
    }
    const auto data = render::build_visual_map(map);
    const auto& v = data.materials.at(1);
    check(v.family == render::host_family_additive && (v.flags & render::visual_material_flags::uv_scroll) && v.reserved[0] == 1u,
          "the card is an additive one, marked, its bank read by map.vert");
    check(data.skate1_programs && !data.skate2_programs, "it asks for Skate 1's programs, not Skate 2's");
    check(data.map_blend_count == 3, "the card's triangle is in the map's blended range");
    std::vector<render::DrawCluster> opaque, blend;
    render::make_host_clusters(data, opaque, blend);
    check(blend.size() == 1 && blend.front().never_cull, "the card is never culled: its point says nothing about where it is drawn");
}

std::vector<std::uint8_t> read(const std::filesystem::path& file) {
    skate3::io::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void check_disc(const std::filesystem::path& data) {
    const auto sky = load_skate1_sky(data);
    check(sky.has_value(), "Skate 1 has a sky");
    if (!sky) return;

    // the dome as it was before the sun was read
    float reach = 0.f, low = 0.f, high = 0.f;
    for (const auto& v : sky->vertices) {
        reach = std::max({reach, std::fabs(v.position[0]), std::fabs(v.position[2])});
        low = std::min(low, v.position[1]);
        high = std::max(high, v.position[1]);
    }
    std::printf("dome: %zu vertices, %zu triangles, +-%.0f wide, %.0f..%.0f high, picture %ux%u\n", sky->vertices.size(), sky->indices.size() / 3, reach,
                low, high, sky->textures[0].width, sky->textures[0].height);
    check(sky->shader == "model_sky" && sky->vertices.size() == 310 && sky->indices.size() == 1260, "the dome's mesh");
    check(std::fabs(reach - 2292.f) < 1.f && std::fabs(low + 323.f) < 1.f && std::fabs(high - 1372.f) < 1.f, "the dome's size");
    check(sky->textures[0].width == 2048 && sky->textures[0].height == 512 && sky->textures[1].width == 1 && sky->other_meshes == 1,
          "the dome's picture, the empty second one and one other mesh");

    check(sky->sun.has_value(), "the sun quad is read");
    if (!sky->sun) return;
    const auto& sun = *sky->sun;
    check(sun.indices.size() == 6, "two triangles");

    std::array<float, 3> middle{};
    for (const auto& v : sun.vertices)
        for (int k = 0; k < 3; ++k) middle[k] += v.position[k] / static_cast<float>(sun.vertices.size());
    const float distance = std::sqrt(middle[0] * middle[0] + middle[1] * middle[1] + middle[2] * middle[2]);
    float radius = 0.f, u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
    for (const auto& v : sun.vertices) {
        const float d[3]{v.position[0] - middle[0], v.position[1] - middle[1], v.position[2] - middle[2]};
        radius = std::max(radius, std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
        u0 = std::min(u0, v.uv[0]), u1 = std::max(u1, v.uv[0]), v0 = std::min(v0, v.uv[1]), v1 = std::max(v1, v.uv[1]);
    }
    constexpr float degrees = 57.29578f;
    // the game's own lean: the quad is a square, not quite square-on to the eye
    const auto &c0 = sun.vertices[sun.indices[0]], &c1 = sun.vertices[sun.indices[1]], &c2 = sun.vertices[sun.indices[2]];
    const float a[3]{c1.position[0] - c0.position[0], c1.position[1] - c0.position[1], c1.position[2] - c0.position[2]};
    const float b[3]{c2.position[0] - c0.position[0], c2.position[1] - c0.position[1], c2.position[2] - c0.position[2]};
    const float n[3]{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    const float tilt = std::acos(std::min(1.f, std::fabs(n[0] * middle[0] + n[1] * middle[1] + n[2] * middle[2]) /
                                                   (std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) * distance))) * degrees;
    std::printf("the quad leans %.1f degrees from square-on\n", tilt);
    check(tilt < 45.f, "the quad is seen from its face, not its edge");
    std::printf("sun: %zu vertices, middle (%.0f, %.0f, %.0f) = direction (%.3f, %.3f, %.3f), %.0f m, %.1f degrees up, side %.0f m (%.1f degrees across),"
                " uv %.2f..%.2f %.2f..%.2f\n",
                sun.vertices.size(), middle[0], middle[1], middle[2], middle[0] / distance, middle[1] / distance, middle[2] / distance, distance,
                std::asin(middle[1] / distance) * degrees, radius * 1.41421356f, 2.f * std::atan(radius * 0.70710678f / distance) * degrees, u0, u1, v0, v1);
    check(distance > 1000.f && distance < 2292.f && middle[1] > 0.f, "inside the dome, above the horizon");
    check(u0 > -0.01f && u1 < 1.01f && v0 > -0.01f && v1 < 1.01f, "the picture once across the quad");

    // the light meter's two sets, and the place the second is for: the X Games arena
    const auto city = read_skate1_tonemap(data), hall = read_skate1_tonemap(data, true);
    const auto arena = read_skate1_arena(data);
    check(city && hall && (*city)[1] == 0.89f && (*city)[2] == 1.31f && (*hall)[1] == 0.29f && (*hall)[2] == 0.9f && (*hall)[0] == 0.3f, "the tone maps");
    check(arena && arena->holds({-39.f, 0.f, 1967.f}) && arena->holds({-39.f, 0.f, 2070.f}) && !arena->holds({-39.f, 0.f, 2080.f}) &&
              arena->holds({100.f, 0.f, 1967.f}) && !arena->holds({120.f, 0.f, 1967.f}) && !arena->holds({456.f, -49.f, 639.f}), "the arena, not the city");
    const auto light = read_skate1_sun(data);
    check(light.has_value(), "Skate 1's light");
    if (light) {
        const auto& l = *light;
        const float length = std::sqrt(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]);
        const float apart = std::acos(std::clamp((l[0] * middle[0] + l[1] * middle[1] + l[2] * middle[2]) / (length * distance), -1.f, 1.f)) * degrees;
        std::printf("light: (%.3f, %.3f, %.3f), %.1f degrees up; %.1f degrees from the sun quad\n", l[0] / length, l[1] / length, l[2] / length,
                    std::asin(l[1] / length) * degrees, apart);
        check(apart < 15.f, "the quad stands where the light comes from");
    }

    // the two pictures, straight from the disc: the program samples `sun` alone, and `sunalpha` is the same picture again
    const auto models = data / "content" / "world" / "models";
    const auto model_bytes = read(models / "DIST_skybox.rx2"), set_bytes = read(models / "DIST_skybox_Textures.rx2");
    const auto model = parse_rx2(model_bytes, "sky", Rx2Layout::skate1);
    const auto set = parse_rx2(set_bytes, "set", Rx2Layout::skate1);
    std::vector<std::vector<std::uint8_t>> pictures;
    for (const auto& material : model.materials) {
        if (material.attributor_material != "model_transparentincandescent") continue;
        for (const char* channel : {"diffuse", "transparent"}) {
            const auto ref = material.texture_refs.find(channel);
            for (const auto& tx : set.textures)
                if (ref != material.texture_refs.end() && tx.guid && *tx.guid == ref->second) {
                    check(tx.width == 128 && tx.height == 128, "a sun picture is 128 x 128");
                    auto gpu = extract_xenos_texture(set_bytes, tx);
                    flip_texture_rows(gpu);
                    pictures.push_back(decode_texture_level(gpu, 0));
                }
        }
    }
    check(pictures.size() == 2, "the sun material has its two pictures");
    if (pictures.size() != 2) return;
    check(pictures[0] == pictures[1], "`sunalpha` is `sun` again");

    check(sun.texture.width == 128 && sun.texture.height == 128 && sun.texture.rgba.size() == pictures[0].size(), "the picture handed on");
    if (sun.texture.rgba.size() != pictures[0].size()) return;
    bool product = true;
    for (std::size_t i = 0; i < pictures[0].size(); i += 4) {
        for (int c = 0; c < 3; ++c)
            product = product && std::abs(static_cast<int>(sun.texture.rgba[i + c]) - pictures[0][i + c] * pictures[0][i + 3] / 255.f) <= 0.5f;
        product = product && sun.texture.rgba[i + 3] == 255;
    }
    check(product, "it is the program's output, rgb x a");
    const std::size_t centre = (64 * 128 + 64) * 4;
    std::printf("picture: 128x128, sun == sunalpha, rgb x a at the centre %u %u %u, at a corner %u %u %u\n", sun.texture.rgba[centre],
                sun.texture.rgba[centre + 1], sun.texture.rgba[centre + 2], sun.texture.rgba[0], sun.texture.rgba[1], sun.texture.rgba[2]);
    check(sun.texture.rgba[centre] > 240 && sun.texture.rgba[0] == 0 && sun.texture.rgba[1] == 0 && sun.texture.rgba[2] == 0,
          "bright in the middle, nothing at the corner: added, the quad's edge is not seen");
}

// ==== Classic Look ==== the letters of Skate 1's HUD (hud_style.hpp read_skate1_fonts), against the disc's own numbers
void check_fonts(const std::filesystem::path& data) {
    const auto fonts = read_skate1_fonts(data);
    check(fonts.size() == 3 && fonts[0].name == "NewCourierBlotStroke" && fonts[1].name == "TradeBld Stroke" && fonts[2].name == "Skate Monospaced Numbers", "the three fonts its movies name");
    if (fonts.size() != 3) return;
    const auto* a = fonts[0].metrics.mapped_glyph('A');
    check(a && a->width == 29.f && a->height == 32.f && a->u == 244.f && a->v == 121.f && a->advance == 26.f && a->x_offset == 3.f && a->y_offset == -27.f, "the typewriter A's measures");
    for (const auto& font : fonts) { // a digit is a solid letter in an edge, and nothing at its box's corner: the picture's blocks are in order
        const auto* g = font.metrics.mapped_glyph('1');
        check(g != nullptr, (font.name + ": has a 1").c_str());
        if (!g) continue;
        const auto alpha = [&](float x, float y) { return font.atlas.rgba[(static_cast<std::size_t>(g->v + y) * font.atlas.width + static_cast<std::size_t>(g->u + x)) * 4 + 3]; };
        int solid = 0;
        for (float x = 0.f; x < g->width; ++x) solid += alpha(x, g->height / 2.f) == 255;
        check(solid >= 3 && solid < static_cast<int>(g->width) && alpha(0.f, 0.f) < 128, (font.name + ": the 1's stem (" + std::to_string(solid) + " texels)").c_str());
    }
}
} // namespace

int main() try {
    check_card();
    if (const auto data = find_skate1_data()) check_disc(*data), check_fonts(*data);
    else std::puts("no Skate 1 data: the disc's sun is not checked");
    std::puts(failures ? "skate 1 sun: FAILED" : "skate 1 sun ok");
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
