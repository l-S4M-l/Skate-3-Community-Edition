// SPDX-License-Identifier: GPL-3.0-only
// ==== Custom Cosmetics ==== (custom_cosmetics.hpp) skate3_custom_cosmetics_tests <game data> <dlc root>:
//  1. info.json: the fields, both spellings of the category, unicode escapes, every refusal (no items, no image, a file outside
//     the pack, an unknown category, another type), the folder reader skipping a broken pack.
//  2. with the game data (an empty argument skips it): every alias names a model of the game; test packs (PNG images written to a
//     temporary folder) become cas_db materials (the retail variant with the diffuse swapped) and Edit Skater parts (own wear-style
//     group, never tinted, never locked, the base's slot / gender / menu); the texture loads at powers of two, the thumbnail at the
//     grid's size; the ids are the same on a second load; a model that does not exist is left out with a reason.
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/cas_surface_tattoo.hpp"
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/assets/profile_save.hpp"
#include "skate3/assets/ropa.hpp"
#include "skate3/assets/skater_model.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace skate3::assets;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += ok ? 0 : 1;
}
std::string hex16(std::uint64_t v) { char b[17]; std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(v)); return b; }
void write_text(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
SkateTexture gradient(std::uint32_t w, std::uint32_t h) {
    SkateTexture t;
    t.width = w; t.height = h;
    t.rgba.resize(std::size_t(w) * h * 4);
    for (std::uint32_t y = 0; y < h; ++y)
        for (std::uint32_t x = 0; x < w; ++x) {
            auto* p = &t.rgba[(std::size_t(y) * w + x) * 4];
            p[0] = static_cast<std::uint8_t>(x * 255 / (w - 1)); p[1] = static_cast<std::uint8_t>(y * 255 / (h - 1)); p[2] = 40; p[3] = 255;
        }
    return t;
}
template <class F> bool throws(F f) { try { f(); } catch (const std::exception&) { return true; } return false; }
} // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const fs::path game = argc > 1 ? fs::path(argv[1]) : fs::path(), dlc = argc > 2 ? fs::path(argv[2]) : fs::path();
    const fs::path tmp = fs::temp_directory_path() /
                         ("skate3-custom-cosmetics-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    fs::remove_all(tmp, ec);
    {   // ==== tattoos ==== (user 2026-12-03: "allow multi tattoo") cas_tattoo_chart: each tattoo through its placement map on the
        // second-UV square; the ink chart multiplies (cacstamp_skin: skin x lerp(1, rgb, a)), white elsewhere; the colour chart holds
        // the player's pictures only, the later over the earlier
        const auto sheet = [](std::uint8_t r, std::uint8_t g, std::uint8_t b) {
            SkateTexture t;
            t.width = t.height = 2;
            for (int i = 0; i < 4; ++i) t.rgba.insert(t.rgba.end(), {r, g, b, 255});
            return t;
        };
        // (the placement's translation t puts the sheet's middle at .5 - t: U = s (u - (.5 - t)) + .5)
        const CasStamp red{sheet(255, 0, 0), {0.f, 2.f, .25f, .25f}, 1, true}; // U = 2u, V = 2v: the chart's first quarter
        const auto px = [](const SkateTexture& t, unsigned x, unsigned y) { const auto* p = &t.rgba[(std::size_t(y) * t.width + x) * 4]; return std::array<int, 4>{p[0], p[1], p[2], p[3]}; };
        const std::array<int, 4> white{255, 255, 255, 255}, black{0, 0, 0, 255}, r{255, 0, 0, 255}, b{0, 0, 255, 255};
        const auto one = cas_tattoo_chart(std::vector<CasStamp>{red});
        check(one.ink.width == 256 && one.ink.height == 256 && px(one.ink, 64, 64) == r && px(one.ink, 192, 192) == white &&
                  px(one.ink, 64, 192) == white && px(one.ink, 192, 64) == white,
              "tattoo chart: one tattoo's ink where its placement puts it, white elsewhere");
        check(one.colour.width == 256 && px(one.colour, 64, 64) == r && px(one.colour, 192, 192)[3] == 0, "tattoo chart: a picture's colours, clear elsewhere");
        CasStamp blue{sheet(0, 0, 255), {0.f, 2.f, 0.f, 0.f}, 1, true}; // the middle quarter (.25 .. .75), over the red one's corner
        const auto two = cas_tattoo_chart(std::vector<CasStamp>{red, blue});
        check(px(two.ink, 32, 32) == r && px(two.ink, 120, 120) == black && px(two.ink, 180, 180) == b, "tattoo chart: inks multiply where they meet");
        check(px(two.colour, 120, 120) == b, "tattoo chart: the later picture's colours over the earlier's");
        blue.local_png = false; // a retail sheet: V twice as fast (cas_stamp_v_gain), half as tall on the chart; no colour chart
        const auto retail = cas_tattoo_chart(std::vector<CasStamp>{blue});
        check(px(retail.ink, 128, 128) == b && px(retail.ink, 128, 90) == white && px(retail.ink, 90, 128) == b && retail.colour.width == 0,
              "tattoo chart: a retail sheet's V gain, ink only");
        check(cas_tattoo_chart(std::vector<CasStamp>{}).ink.width == 0, "tattoo chart: none without tattoos");
        // ==== several graphics ==== on a top, a deck or a hat they lie over one another, clear elsewhere
        auto shirt = std::vector<CasStamp>{red, blue};
        shirt[1].placement = {0.f, 1.f, 0.f, 0.f}; // (all over the red one, a game graphic)
        for (auto& s : shirt) s.zone = 0;
        const auto under = cas_tattoo_chart(std::vector<CasStamp>{shirt[0]}), over = cas_tattoo_chart(shirt);
        check(px(under.ink, 64, 64) == r && px(under.ink, 192, 192) == std::array<int, 4>{0, 0, 0, 0} && px(under.colour, 64, 64) == r, "graphics chart: one where it is put, clear elsewhere");
        check(px(over.ink, 120, 120) == b && px(over.colour, 120, 120)[3] == 0, "graphics chart: the later one hides the earlier, its colours too");
    }
    {   // ==== meshes ==== tie_custom_cosmetic_skin: a skin's open edge along the head's lower edge takes the head's place, weights,
        // shapes and normal there; its other points stay as they were
        const auto vertex = [](float x, float y, float z, std::array<float, 3> t, std::array<float, 3> b) {
            SkateVertex v{};
            v.position[0] = x; v.position[1] = y; v.position[2] = z;
            v.normal[0] = t[0]; v.normal[1] = t[1]; v.normal[2] = t[2];
            v.decal_uv[0] = b[0]; v.decal_uv[1] = b[1];
            std::memcpy(v.tangent_frame, &b[2], sizeof(float));
            v.material = 1;
            return v;
        };
        const std::array<float, 16> eye{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        CasPartGeometry head;
        head.slot = "Rostral";
        head.model.native_frames = true;
        const std::array<std::array<float, 2>, 4> head_points{{{0.f, 0.f}, {0.1f, 0.f}, {0.f, 0.1f}, {0.1f, 0.1f}}};
        for (const auto& q : head_points) head.model.vertices.push_back(vertex(q[0], 0, q[1], {1, 0, 0}, {0, 0, 1})); // N = T x B = (0, -1, 0)
        head.model.indices = {0, 1, 3, 0, 3, 2};
        auto& hs = head.model.skin.emplace();
        hs.joint_names = {"Spine2", "Neck"};
        hs.joint_parents = {-1, 0};
        hs.inverse_bind = {eye, eye};
        hs.joints.assign(4, {1, 0, 0, 0});
        hs.weights.assign(4, {1, 0, 0, 0});
        head.morphs.push_back({"fat", std::vector<std::array<float, 3>>(4, {0, 0, 0.002f})});
        CasPartGeometry skin;
        skin.slot = "OuterTorsoSkin";
        skin.model.native_frames = true;
        // its top edge half a millimetre off the head's, its frame leaning (N = (0, -1, 0.2)), on Spine2 alone
        const std::array<std::array<float, 3>, 5> skin_points{{{0.f, 0.0005f, 0.f}, {0.05f, 0.0005f, 0.f}, {0.1f, 0.0005f, 0.f}, {0.f, 0.f, -0.1f}, {0.1f, 0.f, -0.1f}}};
        for (const auto& q : skin_points) skin.model.vertices.push_back(vertex(q[0], q[1], q[2], {1, 0, 0}, {0, 0.2f, 1}));
        skin.model.indices = {0, 1, 3, 1, 2, 4, 1, 4, 3};
        auto& ss = skin.model.skin.emplace();
        ss.joint_names = {"Spine2"};
        ss.joint_parents = {-1};
        ss.inverse_bind = {eye};
        ss.joints.assign(5, {0, 0, 0, 0});
        ss.weights.assign(5, {1, 0, 0, 0});
        skin.morphs.push_back({"thin", std::vector<std::array<float, 3>>(5, {0.003f, 0, 0})});
        const auto tied = tie_custom_cosmetic_skin(skin, head);
        check(tied == 3, "tie: the skin's three points along the head's edge (" + std::to_string(tied) + ")");
        const auto& v1 = skin.model.vertices[1];
        check(std::abs(v1.position[0] - 0.05f) < 1e-6f && std::abs(v1.position[1]) < 1e-6f && std::abs(v1.position[2]) < 1e-6f,
              "tie: a point between two of the head's takes its place on the edge");
        const auto& s = *skin.model.skin;
        check(s.joint_names.size() == 2 && s.joint_names[1] == "Neck" && s.inverse_bind.size() == 2 && s.joint_parents.size() == 2,
              "tie: the head's joint the skin lacked is added to its table");
        check(s.joints[1][0] == 1 && std::abs(s.weights[1][0] - 1.f) < 1e-6f && s.joints[3][0] == 0 && std::abs(s.weights[3][0] - 1.f) < 1e-6f,
              "tie: the tied points take the head's weights, the others keep theirs");
        const auto fat = std::find_if(skin.morphs.begin(), skin.morphs.end(), [](const CasMorphTarget& m) { return m.name == "fat"; });
        check(fat != skin.morphs.end() && fat->position.size() == 5 && std::abs(fat->position[1][2] - 0.002f) < 1e-7f && fat->position[3][2] == 0.f,
              "tie: a shape only the head has is added, moving the tied points only");
        check(skin.morphs[0].position[1][0] == 0.f && std::abs(skin.morphs[0].position[3][0] - 0.003f) < 1e-7f,
              "tie: a shape only the skin has no longer moves the tied points");
        float bz;
        std::memcpy(&bz, v1.tangent_frame, sizeof bz);
        const float nx = v1.normal[1] * bz - v1.normal[2] * v1.decal_uv[1], ny = v1.normal[2] * v1.decal_uv[0] - v1.normal[0] * bz,
                    nz = v1.normal[0] * v1.decal_uv[1] - v1.normal[1] * v1.decal_uv[0];
        check(std::abs(nx) < 1e-5f && std::abs(ny + 1.f) < 1e-5f && std::abs(nz) < 1e-5f && std::abs(v1.normal[0] - 1.f) < 1e-5f,
              "tie: a tied point's normal is the head's, its tangent its own");
        CasPartGeometry away = skin;
        for (auto& v : away.model.vertices) v.position[1] += 0.01f;
        check(tie_custom_cosmetic_skin(away, head) == 0, "tie: nothing within 2 mm of the head's edge, nothing tied");
    }
    try {
        // ---- 1. info.json
        const fs::path pack = tmp / "packs" / "test_pack";
        check(write_png_file(pack / "mod" / "deck.png", gradient(64, 128)), "write_png_file writes a PNG");
        check(write_png_file(pack / "mod" / "thumbs" / "deck_thumb.png", gradient(16, 16)), "a thumbnail in a sub folder");
        const auto decoded = decode_image_file(pack / "mod" / "deck.png");
        check(decoded && decoded->width == 64 && decoded->height == 128 && decoded->rgba[4 * 63] == 255 && decoded->rgba[2] == 40,
              "decode_image_file reads it back (RGBA, top-down)");
        {   // the game's shading: the retail variant's gloss (its diffuse alpha) resampled onto the image, the colour kept
            SkateTexture retail = gradient(2, 2), image = gradient(4, 4);
            const std::uint8_t alphas[4] = {0, 100, 200, 40};
            for (int i = 0; i < 4; ++i) retail.rgba[std::size_t(i) * 4 + 3] = alphas[i];
            const auto colour = image.rgba;
            copy_custom_cosmetic_gloss(image, retail);
            const auto a = [&](int x, int y) { return int(image.rgba[(std::size_t(y) * 4 + std::size_t(x)) * 4 + 3]); };
            bool rgb = true;
            for (std::size_t i = 0; i < colour.size(); ++i) rgb = rgb && (i % 4 == 3 || image.rgba[i] == colour[i]);
            check(rgb && a(0, 0) == 0 && a(3, 0) == 100 && a(1, 0) == 25 && a(0, 3) == 200 && a(3, 3) == 40,
                  "copy_custom_cosmetic_gloss: the retail alpha, bilinear at the image's size; the colour unchanged");
        }
        const auto parsed = parse_custom_cosmetic_pack(R"({"id":"test_pack","name":"Test é","version":"1.0.0","type":"cosmetics_texture",
            "cosmetic_data":[{"image_file":"deck.png","comsetic_category":"skateboard","model":"skateboard","name":"Deck A","thumbnail":"thumbs/deck_thumb.png"},
                             {"image_file":"deck.png","cosmetic_category":"Deck","model":"0x0000157803E38811","id":"second"}]})", pack);
        check(parsed.id == "test_pack" && parsed.name == "Test \xc3\xa9" && parsed.items.size() == 2, "a pack with two items (unicode name)");
        check(parsed.items[0].category == "skateboard" && parsed.items[1].category == "deck", "both spellings of cosmetic_category");
        check(parsed.items[0].image == pack / "mod" / "deck.png" && parsed.items[0].thumbnail == pack / "mod" / "thumbs" / "deck_thumb.png",
              "images are found under mod/");
        check(parsed.items[1].name == "deck" && parsed.items[1].key == "second" && parsed.items[1].model == "0x0000157803e38811",
              "a missing name is the image's; the id is the key; the model is lower case");
        { // ==== item codes ==== Edit Skater's Ctrl+C (developer mode) copies "0x<model>:0x<variant>": split into model and material
            const auto coded = parse_custom_cosmetic_pack(R"({"id":"code_pack","type":"cosmetics_texture","cosmetic_data":[
                {"image_file":"deck.png","model":"0x534D000000000001:0x0000059603E38817"},
                {"image_file":"deck.png","model":"0x534d000000000001:0x0000059603e38817","material":"0x0000000000000002","id":"b"},
                {"image_file":"deck.png","model":"backpack","cosmetic_category":"props","id":"c"}]})", pack);
            check(coded.items[0].model == "0x534d000000000001" && coded.items[0].material == "0x0000059603e38817",
                  "an item code: the model and the variant");
            check(coded.items[1].model == "0x534d000000000001" && coded.items[1].material == "0x0000000000000002",
                  "an item code with \"material\" too: the material named wins");
            check(coded.items[2].model == "backpack" && coded.items[2].category == "props", "the backpack alias, category props");
            check(custom_cosmetic_category_slots("props") == std::vector<std::string_view>{"Equipment"}, "props are the Equipment slot");
        }
        const auto refused = [&](const char* json, const char* what) { check(throws([&] { parse_custom_cosmetic_pack(json, pack); }), what); };
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[]})", "refused: no items");
        refused(R"({"id":"x","type":"patch","cosmetic_data":[{"image_file":"deck.png","model":"skateboard"}]})", "refused: another type");
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"model":"skateboard"}]})", "refused: no image_file");
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png"}]})", "refused: no model");
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"../deck.png","model":"skateboard"}]})", "refused: outside the pack");
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"nope.png","model":"skateboard"}]})", "refused: a missing image");
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"skateboard","cosmetic_category":"spaceship"}]})",
                "refused: an unknown category");
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"skateboard"}],})", "refused: not JSON");
        {   // ==== mesh wear styles ==== an entry with "wear_style": its mesh, no image
            write_text(pack / "mod" / "crop.glb", "glTF");
            const auto ws = parse_custom_cosmetic_pack(R"({"id":"w","type":"cosmetics_texture","cosmetic_data":[
                {"model":"shortsleeve_tshirt_female","wear_style":true,"mesh_file":"crop.glb","name":"Crop"}]})", pack);
            check(ws.items.size() == 1 && ws.items[0].wear_style && ws.items[0].mesh == pack / "mod" / "crop.glb" && ws.items[0].image.empty() &&
                      ws.items[0].key == "crop.glb" && !ws.items[0].pbr,
                  "a wear style entry: its mesh, no image, keyed by its mesh");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"model":"shortsleeve_tshirt_female","wear_style":true}]})",
                    "refused: a wear style without a mesh");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"model":"shortsleeve_tshirt_female","wear_style":"yes","mesh_file":"crop.glb"}]})",
                    "refused: wear_style not true / false");
            // ==== meshes ==== "base_under": the base model drawn under the item's own mesh (a skirt's shorts)
            const auto under = parse_custom_cosmetic_pack(R"({"id":"u","type":"cosmetics_texture","cosmetic_data":[
                {"image_file":"deck.png","model":"retro_shorts_female","mesh_file":"crop.glb","base_under":true},
                {"image_file":"deck.png","model":"retro_shorts_female","mesh_file":"crop.glb","id":"b","base_under_material":"0x000023AF03E38817"}]})", pack);
            check(under.items[0].base_under && under.items[0].base_under_material.empty() && under.items[1].base_under &&
                      under.items[1].base_under_material == "0x000023af03e38817",
                  "base_under, and a named variant implies it");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"retro_shorts_female","base_under":true}]})",
                    "refused: base_under without a mesh of its own");
            // ==== cloth ==== "cloth": true (4 cm at the hem) or the sway in metres, only for an item's own mesh
            const auto clothy = parse_custom_cosmetic_pack(R"({"id":"c","type":"cosmetics_texture","cosmetic_data":[
                {"image_file":"deck.png","model":"retro_shorts_female","mesh_file":"crop.glb","cloth":true},
                {"image_file":"deck.png","model":"retro_shorts_female","mesh_file":"crop.glb","id":"b","cloth":0.07},
                {"model":"shortsleeve_tshirt_female","wear_style":true,"mesh_file":"crop.glb","id":"s","cloth":false}]})", pack);
            check(clothy.items[0].cloth == 0.04f && std::abs(clothy.items[1].cloth - 0.07f) < 1e-6f && clothy.items[2].cloth == 0.f,
                  "cloth: true is 4 cm at the hem, a number is the sway, false none");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"retro_shorts_female","cloth":true}]})",
                    "refused: cloth without a mesh of its own");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"retro_shorts_female","mesh_file":"crop.glb","cloth":"yes"}]})",
                    "refused: cloth that is not true / false or metres");
            // ==== props ==== another list ("slot"), a piercing's place, a wear style of another entry, a rope
            const auto props = parse_custom_cosmetic_pack(R"({"id":"p","type":"cosmetics_texture","cosmetic_data":[
                {"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","id":"on","slot":"props"},
                {"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","id":"neck","slot":"Equipment","style_of":"on"},
                {"image_file":"deck.png","model":"jeans_female","mesh_file":"crop.glb","id":"chain","slot":"belt","rope":true},
                {"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","id":"lip","slot":"piercing","location":"lip","rope":true,"cloth":0.01}]})", pack);
            check(props.items[0].slot == "Equipment" && props.items[1].slot == "Equipment" && props.items[1].style_of == "on" &&
                      props.items[0].style_of.empty(),
                  "props: a list word and a slot name, a wear style of another entry");
            check(props.items[2].slot == "Belt" && props.items[2].rope && props.items[2].cloth == 0.025f && props.items[3].slot == "Piercings" &&
                      props.items[3].location == "lip" && props.items[3].cloth == 0.01f,
                  "props: a rope sways 2.5 cm unless cloth says; a piercing's place");
            check(custom_cosmetic_target_slot("wrist") == "WristItem" && custom_cosmetic_target_slot("pants").empty() &&
                      custom_cosmetic_target_slot("Piercings") == "Piercings",
                  "props: the lists an item may go in (not the garments')");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","slot":"pants"}]})",
                    "refused: a slot that is no list an item can go in");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"female_thin_head","slot":"props"}]})",
                    "refused: a slot without a mesh of its own");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","slot":"props","location":"lip"}]})",
                    "refused: a location off the Piercings list");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","slot":"piercing","location":"toe"}]})",
                    "refused: a location that is no piercing's place");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","style_of":"gone"}]})",
                    "refused: a style_of naming no entry");
            refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","id":"a"},
                {"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","id":"b","style_of":"a"},
                {"image_file":"deck.png","model":"female_thin_head","mesh_file":"crop.glb","id":"c","style_of":"b"}]})",
                    "refused: a style of a style");
        }
        { // ==== props ==== a rope's cloth: each point its own particle (a 1 mm wire's round kept), the pieces held together
            CasPartGeometry g;
            auto& vs = g.model.vertices;
            const auto add = [&](float x, float y, float z) { SkateVertex v{}; v.position[0] = x; v.position[1] = y; v.position[2] = z; vs.push_back(v); };
            // two links (triangles) of a chain 1 mm apart, a 0.5 mm wire round (a triangle) below them, all hanging off y = 1
            add(0.f, 1.f, 0.f); add(0.01f, 1.f, 0.f); add(0.005f, 0.99f, 0.f);
            add(0.0105f, 1.f, 0.f); add(0.02f, 0.97f, 0.f); add(0.015f, 0.96f, 0.f);
            add(0.f, 0.9f, 0.f); add(0.0005f, 0.9f, 0.f); add(0.f, 0.9005f, 0.f);
            g.model.indices = {0, 1, 2, 3, 4, 5, 6, 7, 8};
            check(attach_custom_cosmetic_cloth(g, 0xCE5F000000000101ull, 0.03f, true), "a rope's cloth attaches");
            std::set<std::int16_t> particles(g.coord_index.begin(), g.coord_index.end());
            check(particles.size() == 9, "a rope: every point its own particle (nothing within 2 mm welded)");
            CasPartGeometry cloth_g = g;
            cloth_g.coord_index.clear();
            check(attach_custom_cosmetic_cloth(cloth_g, 0xCE5F000000000102ull, 0.03f, false), "the same as cloth attaches");
            std::set<std::int16_t> welded(cloth_g.coord_index.begin(), cloth_g.coord_index.end());
            check(welded.size() < 9, "cloth welds the points within 2 mm (a thin wire's round would be one point)");
        }
        { // items made to take minutes (another player's): tens of thousands of points in one place, one triangle metres wide
            CasPartGeometry heap;
            heap.model.vertices.resize(60000);
            heap.model.indices = {0, 1, 2};
            check(!attach_custom_cosmetic_cloth(heap, 0xCE5F000000000104ull, 0.03f), "60,000 points in one place: it hangs still");
            const auto triangle = [](std::initializer_list<std::array<float, 3>> corners) {
                CasPartGeometry g;
                for (const auto& c : corners) { SkateVertex v{}; for (std::size_t k = 0; k < 3; ++k) v.position[k] = c[k]; g.model.vertices.push_back(v); }
                g.model.indices = {0, 1, 2};
                return g;
            };
            const auto skin = triangle({{0.f, 1.f, 0.f}, {0.01f, 1.f, 0.f}, {0.f, 1.01f, 0.f}});
            check(trim_custom_cosmetic_covered(skin, triangle({{-2.4f, -2.4f, 0.01f}, {2.4f, -2.4f, 0.01f}, {0.f, 2.4f, 0.01f}})).model.indices.empty() &&
                      trim_custom_cosmetic_covered(skin, triangle({{-2.4f, -2.4f, 0.1f}, {2.4f, -2.4f, 0.1f}, {0.f, 2.4f, 0.1f}})).model.indices.size() == 3,
                  "a triangle metres wide covers the skin 1 cm under it, not 10 cm");
        }
        { // ==== props ==== (user 2026-12-12: "why do the chains go like bubbly ... same with the headphones, its when i wiggle it") a
          // 2 mm wire (rings of 8 points every 1 cm, 16 cm long) shaken 3 cm side to side at 3 Hz: as a rope every ring stays round
          // while the wire swings; with TU3's driver rule (a particle never behind its driver's plane) the rings blew up into blobs
            CasPartGeometry g;
            auto& vs = g.model.vertices;
            constexpr int kRings = 17, kRound = 8;
            constexpr float kRadius = 0.001f, kPi = 3.14159265f;
            for (int r = 0; r < kRings; ++r)
                for (int k = 0; k < kRound; ++k) {
                    SkateVertex v{};
                    const float a = 2.f * kPi * static_cast<float>(k) / kRound;
                    v.position[0] = kRadius * std::cos(a), v.position[1] = 1.f - 0.01f * static_cast<float>(r), v.position[2] = kRadius * std::sin(a);
                    vs.push_back(v);
                }
            for (int r = 0; r + 1 < kRings; ++r)
                for (int k = 0; k < kRound; ++k) {
                    const auto a = static_cast<std::uint32_t>(r * kRound + k), b = static_cast<std::uint32_t>(r * kRound + (k + 1) % kRound);
                    g.model.indices.insert(g.model.indices.end(), {a, b, a + kRound, b, b + kRound, a + kRound});
                }
            const std::uint64_t key = 0xCE5F000000000103ull;
            check(attach_custom_cosmetic_cloth(g, key, 0.02f, true), "a wire's rope cloth attaches");
            const auto rope = ropa::Store::process().effect(key);
            check(rope && rope->rope && rope->particles() == vs.size(), "a rope's effect is marked a rope, a particle per point");
            if (rope) {
                auto blob = std::make_shared<ropa::EffectData>(*rope);
                blob->rope = false;
                const auto shake = [&](const std::shared_ptr<const ropa::EffectData>& data, float& swing) {
                    ropa::Effect e(data);
                    ropa::Tuning tuning{};
                    ropa::Clock clock{};
                    std::vector<ropa::Driver> d(vs.size());
                    float worst = 0.f;
                    swing = 0.f;
                    for (int step = 0; step < 120; ++step) {
                        const float x = 0.03f * std::sin(2.f * kPi * 3.f * static_cast<float>(step) / 60.f);
                        for (std::size_t i = 0; i < vs.size(); ++i) {
                            const auto p = static_cast<std::size_t>(g.coord_index[i]);
                            d[p].pos = {vs[i].position[0] + x, vs[i].position[1], vs[i].position[2], 1.f};
                            d[p].normal = {vs[i].position[0] / kRadius, 0.f, vs[i].position[2] / kRadius, 0.f};
                        }
                        if (step == 0) e.snap_to(d);
                        e.update(1.f / 60.f, d, 0.f, 0.f, tuning, clock);
                        for (int r = 0; r < kRings; ++r) {
                            std::array<float, 3> mid{};
                            for (int k = 0; k < kRound; ++k)
                                for (std::size_t c = 0; c < 3; ++c)
                                    mid[c] += e.particles()[static_cast<std::size_t>(g.coord_index[static_cast<std::size_t>(r * kRound + k)])].pos[c] / kRound;
                            for (int k = 0; k < kRound; ++k) {
                                const auto& q = e.particles()[static_cast<std::size_t>(g.coord_index[static_cast<std::size_t>(r * kRound + k)])].pos;
                                const float dist = std::sqrt((q[0] - mid[0]) * (q[0] - mid[0]) + (q[1] - mid[1]) * (q[1] - mid[1]) + (q[2] - mid[2]) * (q[2] - mid[2]));
                                worst = std::max(worst, std::fabs(dist - kRadius));
                            }
                            if (r == kRings - 1) swing = std::max(swing, std::fabs(mid[0] - x));
                        }
                    }
                    return worst;
                };
                float rope_swing = 0.f, blob_swing = 0.f;
                const float round_rope = shake(rope, rope_swing), round_blob = shake(blob, blob_swing);
                check(round_blob > 0.003f, "TU3's driver rule on a thin wire: its rings blow up (" + std::to_string(round_blob * 1000) + " mm off round)");
                check(round_rope < 0.0003f, "a rope's rings stay round while it is shaken (" + std::to_string(round_rope * 1000) + " mm off round)");
                check(rope_swing > 0.003f, "a rope still swings behind the body (" + std::to_string(rope_swing * 1000) + " mm at its end)");
            }
        }
        write_text(pack / "info.json", R"({"id":"test_pack","name":"Test","version":"1.0.0","type":"cosmetics_texture","cosmetic_data":[
            {"image_file":"deck.png","model":"skateboard","name":"Test Deck","cosmetic_category":"skateboard"},
            {"image_file":"deck.png","model":"longsleeve_male","name":"Test Longsleeve","id":"ls"},
            {"image_file":"deck.png","model":"jeans_male","name":"Test Jeans","id":"jeans"},
            {"image_file":"deck.png","model":"cap_male","name":"Test Cap","id":"cap"},
            {"image_file":"deck.png","model":"no_such_model_at_all","name":"Missing","id":"missing"}]})");
        write_text(tmp / "packs" / "broken" / "info.json", "{ not json");
        { // every alias once (its own id: deck and skateboard are the same model)
            std::string all = R"({"id":"all_aliases","name":"All","version":"1.0.0","type":"cosmetics_texture","cosmetic_data":[)";
            bool first = true;
            for (const auto& a : custom_cosmetic_aliases()) {
                // ==== props ==== a head stands only under a prop with its own mesh in another list
                const std::string prop = a.slot == "Rostral" ? R"(,"mesh_file":"prop.glb","slot":"props")" : "";
                all += std::string(first ? "" : ",") + R"({"image_file":"deck.png","model":")" + std::string(a.alias) + R"(","id":")" +
                       std::string(a.alias) + R"(","name":"Alias )" + std::string(a.alias) + R"(")" + prop + "}";
                first = false;
            }
            write_text(tmp / "packs" / "all_aliases" / "info.json", all + "]}");
            write_text(tmp / "packs" / "all_aliases" / "mod" / "prop.glb", "glTF"); // (read only when drawn)
            check(write_png_file(tmp / "packs" / "all_aliases" / "mod" / "deck.png", gradient(64, 128)), "the all-aliases pack's image");
        }
        { // ==== mesh wear styles ==== a crop of the female tee (its mesh is read only when drawn) and a pack tee on the same model
            const fs::path styles = tmp / "packs" / "styles_pack";
            check(write_png_file(styles / "mod" / "tee.png", gradient(64, 128)), "the styles pack's tee image");
            write_text(styles / "mod" / "crop.glb", "glTF");
            write_text(styles / "info.json", R"({"id":"styles_pack","name":"Styles","version":"1.0.0","type":"cosmetics_texture","cosmetic_data":[
                {"model":"shortsleeve_tshirt_female","wear_style":true,"mesh_file":"crop.glb","name":"Crop","id":"crop"},
                {"image_file":"tee.png","model":"shortsleeve_tshirt_female","name":"Styles Tee","id":"tee"}]})");
        }
        // ---- PBR maps: found by name beside the base colour, or named; "shading" and "normal_format"
        const fs::path pbr = tmp / "packs" / "pbr_pack";
        for (const char* f : {"tee_basecolor.png", "tee_normal_gl.png", "tee_roughness.png", "tee_metallic.png", "tee_emissive.png"})
            check(write_png_file(pbr / "mod" / f, gradient(64, 128)), std::string("pbr pack image ") + f);
        check(write_png_file(pbr / "mod" / "plain.png", gradient(32, 32)), "pbr pack: an image without maps");
        const auto found_maps = find_custom_cosmetic_maps(pbr / "mod" / "tee_basecolor.png");
        check(found_maps.normal.filename() == "tee_normal_gl.png" && found_maps.normal_opengl && found_maps.roughness.filename() == "tee_roughness.png" &&
                  found_maps.metallic.filename() == "tee_metallic.png" && found_maps.emissive.filename() == "tee_emissive.png" && found_maps.ao.empty(),
              "maps found by name beside the base colour (_basecolor dropped; _normal_gl is OpenGL)");
        check(!find_custom_cosmetic_maps(pbr / "mod" / "plain.png").any(), "an image without maps has none");
        const auto shading = parse_custom_cosmetic_pack(R"({"id":"s","type":"cosmetics_texture","cosmetic_data":[
            {"image_file":"tee_basecolor.png","model":"shortsleeve_male"},
            {"image_file":"tee_basecolor.png","model":"shortsleeve_male","shading":"game","id":"g"},
            {"image_file":"plain.png","model":"shortsleeve_male","shading":"pbr"},
            {"image_file":"plain.png","model":"shortsleeve_male","normal_file":"tee_normal_gl.png","normal_format":"directx","id":"n"}]})", pbr);
        check(shading.items[0].pbr && !shading.items[1].pbr && shading.items[2].pbr && !shading.items[2].maps.any() &&
                  shading.items[3].pbr && !shading.items[3].maps.normal_opengl && shading.items[3].maps.roughness.empty(),
              "maps make an item PBR; shading game / pbr overrides; named maps replace the found ones; normal_format");
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"skateboard","normal_file":"nope.png"}]})",
                "refused: a named map that is not there");
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"skateboard","normal_format":"vulkan"}]})",
                "refused: an unknown normal_format");
        refused(R"({"id":"x","type":"cosmetics_texture","cosmetic_data":[{"image_file":"deck.png","model":"skateboard","shading":"toon"}]})",
                "refused: an unknown shading");
        {   // the pack's thumb.png (the launcher's picture) is a one-item pack's Edit Skater picture, unless the item names its own
            const fs::path tp = tmp / "thumb_pack";
            check(write_png_file(tp / "mod" / "tee.png", gradient(64, 128)) && write_png_file(tp / "mod" / "own.png", gradient(16, 16)) &&
                      write_png_file(tp / "thumb.png", gradient(32, 32)), "thumb pack images");
            const auto one = parse_custom_cosmetic_pack(R"({"id":"t","type":"cosmetics_texture","cosmetic_data":[
                {"image_file":"tee.png","model":"shortsleeve_male"}]})", tp);
            const auto own = parse_custom_cosmetic_pack(R"({"id":"t","type":"cosmetics_texture","cosmetic_data":[
                {"image_file":"tee.png","model":"shortsleeve_male","thumbnail":"own.png"}]})", tp);
            const auto two = parse_custom_cosmetic_pack(R"({"id":"t","type":"cosmetics_texture","cosmetic_data":[
                {"image_file":"tee.png","model":"shortsleeve_male"},
                {"image_file":"tee.png","model":"longsleeve_male","thumbnail":"thumb.png"}]})", tp);
            check(one.items[0].thumbnail == tp / "thumb.png", "a one-item pack: thumb.png is its Edit Skater picture");
            check(own.items[0].thumbnail == tp / "mod" / "own.png", "an item's own thumbnail wins over thumb.png");
            check(two.items[0].thumbnail.empty() && two.items[1].thumbnail == tp / "thumb.png",
                  "a pack of several items: each its image, unless it names thumb.png");
            fs::remove(tp / "thumb.png", ec);
            check(parse_custom_cosmetic_pack(R"({"id":"t","type":"cosmetics_texture","cosmetic_data":[
                {"image_file":"tee.png","model":"shortsleeve_male"}]})", tp).items[0].thumbnail.empty(), "no thumb.png: the image");
        }
        write_text(pbr / "info.json", R"({"id":"pbr_pack","name":"PBR","version":"1.0.0","type":"cosmetics_texture","cosmetic_data":[
            {"image_file":"tee_basecolor.png","model":"shortsleeve_male","name":"PBR Tee"}]})");
        std::vector<std::string> log;
        const auto packs = read_custom_cosmetic_packs(tmp / "packs", &log);
        check(packs.size() == 4 && packs[0].items.size() == custom_cosmetic_aliases().size() && packs[1].items.size() == 1 &&
                  packs[1].items[0].pbr && packs[2].items.size() == 2 && packs[2].items[0].wear_style && packs[3].items.size() == 5,
              "the folder reader keeps the good packs (folder order; the styles pack's wear style too)");
        check(log.size() == 1 && log[0].find("broken") != std::string::npos, "and names the broken one");

        {   // ==== hex colours ==== a record colour "#RRGGBB" (either case) and back
            const auto c = cac::hex_colour("#3a7F21");
            check(c && std::abs((*c)[0] - 0x3a / 255.f) < 1e-6f && std::abs((*c)[1] - 0x7f / 255.f) < 1e-6f && std::abs((*c)[2] - 0x21 / 255.f) < 1e-6f,
                  "hex colour: #3a7F21 parses");
            check(c && cac::hex_colour_name(*c) == "#3A7F21", "hex colour: back to #3A7F21");
            check(!cac::hex_colour("red_clothing") && !cac::hex_colour("#12345") && !cac::hex_colour("#12345G") && !cac::hex_colour(""),
                  "hex colour: a preset name, a short code and a bad digit are not hex colours");
            // a picked colour as a character program's tint: seen as picked (the programs end on a square root), within a hex step of the tint
            for (const auto* code : {"#000000", "#1B1512", "#3D2719", "#A01818", "#D9B36C", "#FFFFFF"}) {
                const auto seen = *cac::hex_colour(code);
                const auto kept = cac::hex_colour(cac::hex_colour_name(cac::tint_colour(seen)));
                bool near = kept.has_value();
                for (std::size_t k = 0; near && k < 3; ++k) near = std::abs((*kept)[k] - seen[k] * seen[k]) <= .5f / 255.f + 1e-6f;
                check(near, std::string("picked colour: ") + code + " is kept as its square, the tint");
            }
            const auto grey = cac::seen_colour({.1f, .1f, .1f}); // (grey_hair's base)
            check(grey[0] > .31f && grey[0] < .32f, "picked colour: the grey preset's tint is seen as mid grey, not near black");
            // on clothing: full brightness is the game's own white (2.5), dark picks hardly change, never darker for a brighter pick, and back
            const auto grey_tint = [](float v) { return cac::clothing_tint({v, v, v})[0]; };
            check(std::abs(grey_tint(1.f) - 2.5f) < 1e-3f && grey_tint(0.f) == 0.f && grey_tint(.25f) < .26f, "clothing colour: white is 2.5, a dark grey stays");
            bool rises = true, returns = true;
            for (int v = 0; v <= 255; ++v) {
                const float x = static_cast<float>(v) / 255.f;
                rises = rises && (v == 0 || grey_tint(x) > grey_tint(x - 1.f / 255.f));
                const std::array<float, 3> pick{x, x * .5f, x * .2f};
                const auto back = cac::picked_clothing_tint(cac::clothing_tint(pick));
                for (std::size_t k = 0; k < 3; ++k) returns = returns && std::abs(back[k] - pick[k]) < 1e-3f;
            }
            check(rises && returns, "clothing colour: brighter picks are brighter, and the tint goes back to the pick");
        }
        // ---- 2. the game data
        const auto cac = game / "content" / "createacharacter.big";
        if (game.empty() || !fs::exists(cac, ec)) {
            std::printf("SKIP: the game data part (no createacharacter.big)\n");
        } else {
            set_custom_cosmetics_dir({});
            // opened as the game opens it (with the Skate 2 / Skate 1 paths, none set here): marquee.big is merged too, so the marquee
            // aliases (cigarette, backpack) find their props
            const ForeignCasPaths game_paths{};
            const auto retail = open_cas_sources(cac, dlc.empty() ? std::vector<fs::path>{} : dlc_bigs_in(dlc), &game_paths);
            for (const auto& a : custom_cosmetic_aliases()) {
                bool found = false;
                for (const auto name : a.models)
                    for (const auto& [id, m] : retail->db->models)
                        found = found || (m.name == name && m.slot == a.slot);
                check(found, "alias " + std::string(a.alias) + " names a " + std::string(a.slot) + " model of the game");
            }
            check(custom_cosmetics().empty(), "no folder: no items (tools and tests see the retail data)");
            // ==== worn decks ==== a deck with a scuffed picture of its own (another size, to tell them apart)
            write_png_file(tmp / "packs" / "worn" / "mod" / "deck.png", gradient(64, 128));
            write_png_file(tmp / "packs" / "worn" / "mod" / "deck_worn.png", gradient(32, 32));
            write_text(tmp / "packs" / "worn" / "info.json", R"({"id":"worn","type":"cosmetics_texture","cosmetic_data":[
                {"image_file":"deck.png","worn_image_file":"deck_worn.png","model":"skateboard","name":"Worn Deck"}]})");
            set_custom_cosmetics_dir(tmp / "packs");
            const auto sources = open_cas_sources(cac, dlc.empty() ? std::vector<fs::path>{} : dlc_bigs_in(dlc), &game_paths);
            const auto items = custom_cosmetics();
            const auto want = custom_cosmetic_aliases().size() + 7;
            check(items.size() == want, "every alias item, the PBR tee, the worn deck, the styles pack's tee and 4 of the test pack's 5 load (the missing model is left out): " +
                                            std::to_string(items.size()) + " of " + std::to_string(want));
            // ---- the PBR tee's material: the maps, attached to a skater material, and through a .s3matx save / load
            const auto tee = std::find_if(items.begin(), items.end(), [](const CustomCosmetic& c) { return c.name == "PBR Tee"; });
            check(tee != items.end() && tee->pbr && tee->slot == "OuterTorso", "the PBR tee loads as a PBR item");
            if (tee != items.end()) {
                const auto built = build_custom_cosmetic_pbr_material(*tee, tee->slot);
                std::vector<std::uint32_t> kinds;
                for (const auto& m : built.maps) kinds.push_back(m.kind);
                check(kinds == std::vector<std::uint32_t>{11, 12, 13, 14, 15} && built.albedo.width == 64 && built.albedo.height == 128,
                      "PBR maps: strip, base colour, normal, occlusion / roughness / metallic, emissive; albedo = the base colour");
                const auto& strip = built.maps[0].texture;
                const auto word = [&](const SkateTexture& t, std::size_t w) {
                    std::uint32_t v = 0;
                    for (int b = 0; b < 4; ++b) v |= std::uint32_t(t.rgba[w * 4 + std::size_t(b)]) << (8 * b);
                    return v;
                };
                check(strip.width == pbr_strip_words && word(strip, 0) == pbr_strip_magic && word(strip, 1) == (1u | 2u | 4u | 8u) &&
                          std::bit_cast<float>(word(strip, 4)) == 1.0f,
                      "the strip: magic, flags (normal, OpenGL green, packed maps, emissive), emissive strength 1");
                const auto& orm = built.maps[3].texture;
                const auto& rough = gradient(64, 128);
                bool packed = orm.width == 64 && orm.height == 128;
                for (std::size_t i = 0; packed && i < orm.rgba.size(); i += 4)
                    packed = orm.rgba[i] == 255 && orm.rgba[i + 1] == rough.rgba[i] && orm.rgba[i + 2] == rough.rgba[i] && orm.rgba[i + 3] == 255;
                check(packed, "packed map: no occlusion map = 1, roughness and metallic from their maps' red");
                SkaterModel model;
                model.materials.push_back(SkaterMaterial{"Retail_OuterTorso"});
                model.materials.push_back(SkaterMaterial{"Retail_Arm"});
                attach_material_maps(model, built.maps);
                const auto& mat = model.materials[0];
                check(mat.host_pbr && mat.albedo && mat.normal && mat.specular && mat.params && !mat.native_params && !model.materials[1].host_pbr,
                      "attached: PBR material, base colour / normal / packed / strip ids; the other part untouched");
                const auto& placed = model.textures[mat.params - 1];
                check(word(placed, 3) == mat.params && word(placed, 2) == mat.params + 4 && model.textures[word(placed, 2) - 1].name.ends_with("_emissive"),
                      "attached strip: its own id and the emissive map's (the shader rebases them)");
                const auto saved = tmp / "pbr.native.s3matx";
                save_material_maps(built.maps, saved);
                const auto loaded = load_material_maps(saved);
                bool same = loaded.size() == built.maps.size();
                for (std::size_t i = 0; same && i < loaded.size(); ++i)
                    same = loaded[i].kind == built.maps[i].kind && loaded[i].material == built.maps[i].material && loaded[i].texture.rgba == built.maps[i].texture.rgba;
                check(same, "the PBR maps survive a .s3matx save and load (kinds 11..15)");
            }
            cac::PartDb parts;
            std::vector<int> mounted;
            for (const auto& r : sources->recipes) mounted.push_back(r.version);
            parts.load_recipe(*sources->part_recipe, mounted, sources->version());
            for (const auto& f : sources->foreign) parts.add_foreign_parts(*sources->db, f.models, f.source); // (as CasSession::ensure_loaded)
            const auto before = parts.parts.size();
            std::size_t style_count = 0;
            for (const auto& c : items) style_count += c.styles.size();
            const auto is_crop = [](const cac::Part& q) { return is_custom_cosmetic_model(std::strtoull(q.model.c_str(), nullptr, 16)); };
            // the shop parts of the female tee before (each gets the crop: the retail prints, then the pack items on the tee)
            const auto crop_models = custom_cosmetic_models();
            check(crop_models.size() == 1 && crop_models[0].base_name == "shortsleeve_tshirt_female" && is_custom_cosmetic_model(crop_models[0].model) &&
                      sources->db->models.contains(crop_models[0].model) && crop_models[0].variants > 0 &&
                      sources->db->models.at(crop_models[0].model).slot == "OuterTorso",
                  "a mesh wear style: a new OuterTorso model in the cas_db, listing the tee's variants");
            check(add_custom_cosmetic_parts(parts) == items.size() && parts.parts.size() >= before + items.size(),
                  "every item is an Edit Skater part");
            { // ==== worn decks ==== the clean one is listed, the worn one is its in-game twin (each names the other, as the retail "_d" pairs)
                const auto deck = std::find_if(items.begin(), items.end(), [](const CustomCosmetic& c) { return c.name == "Worn Deck"; });
                const auto* clean = deck == items.end() ? nullptr : parts.find(hex16(deck->model), hex16(deck->material));
                const auto* worn = deck == items.end() ? nullptr : parts.find(hex16(deck->model), hex16(deck->worn_material));
                check(clean && worn && deck->worn_material != deck->material && !clean->flag(cac::is_used_in_game) && worn->flag(cac::is_used_in_game) &&
                          clean->source == worn->source && clean->slot == worn->slot &&
                          clean->fields[cac::alternate_material_name] == worn->fields[cac::material_variant_name] &&
                          worn->fields[cac::alternate_material_name] == clean->fields[cac::material_variant_name],
                      "a worn deck: listed clean, paired with its in-game twin");
                if (clean && worn) {
                    const auto a = load_custom_cosmetic_texture(deck->texture), b = load_custom_cosmetic_texture(deck->worn_texture);
                    check(a && b && a->width == 64 && b->width == 32, "a worn deck: each has its own picture");
                    check(without_worn_twins("select\t11\t" + worn->model + "\t" + worn->material + "\n") == "select\t11\t" + clean->model + "\t" + clean->material + "\n",
                          "a worn deck: goes online clean");
                    const std::uint64_t id[] = {deck->worn_material};
                    check(custom_cosmetics_build_stamp(id).find(" worn ") != std::string::npos, "a worn deck: a changed scuffed picture builds the skater again");
                }
            }
            std::size_t crops = 0;
            for (const auto& q : parts.parts) crops += is_crop(q);
            check(parts.parts.size() - crops <= before + items.size() + style_count + 1, "its wear styles are parts too (and the worn deck's twin)");
            if (crop_models.size() == 1) {
                const auto& cm = crop_models[0];
                const auto base = hex16(cm.base_model), model = hex16(cm.model);
                std::size_t shop = 0, placed = 0;
                bool grouped = true;
                const CustomCosmetic* pack_tee = nullptr;
                for (const auto& c : items) if (c.name == "Styles Tee") pack_tee = &c;
                bool pack_tee_crop = false;
                for (const auto& q : parts.parts) {
                    if (q.model != base || q.flag(cac::is_used_in_game)) continue;
                    ++shop;
                    const auto* crop = parts.find(model, q.material);
                    if (!crop) continue;
                    ++placed;
                    const auto group = parts.wear_style_parts(q);
                    grouped = grouped && !crop->flag(cac::is_default_wear_style) && crop->slot == q.slot &&
                              parts.wear_style_group(*crop) == parts.wear_style_group(q) &&
                              std::find(group.begin(), group.end(), crop->index) != group.end();
                    if (pack_tee && q.material == hex16(pack_tee->material))
                        pack_tee_crop = custom_cosmetic_by_material(crop->material) == pack_tee && crop->thumbnail == q.thumbnail;
                }
                check(shop > 0 && placed == shop && crops == shop, "the crop: one part per shop part of the tee (" + std::to_string(placed) + " of " +
                                                                       std::to_string(shop) + "), nothing else");
                check(grouped, "each crop is in its part's wear-style group, not its default (Edit Clothing's wear style row offers it)");
                check(pack_tee_crop, "the pack tee on the same model gets the crop too (the same item: its image, its picture)");
                const auto shape = custom_cosmetic_shape(cm.model, 0);
                check(shape && shape->mesh.filename() == "crop.glb" && custom_cosmetic_model(model) == &cm,
                      "the crop's model draws with the pack's mesh (by id and by a part's model hex)");
                check(!custom_cosmetic_shape(cm.base_model, 0), "the tee itself keeps the game's shape");
                const auto stamp = custom_cosmetics_build_stamp(std::vector<std::uint64_t>{cm.base_model, cm.model});
                check(stamp.find(hex16(cm.model) + " style of " + base) != std::string::npos, "stamp: a build with the crop names it and its mesh");
            }
            const auto styled = [&](std::string_view model) {
                return std::any_of(items.begin(), items.end(), [&](const CustomCosmetic& c) { return c.model_name == model && !c.styles.empty(); });
            };
            check(styled("shortsleeve_tshirt_medium_hem_male") && styled("hoodie_zipup_male") && styled("fitted_cap_male") && styled("fitted_cap_male_4_backward"),
                  "a tee, a zip hoodie and caps get their retail wear styles (user: \"it default gives it the alternate modes\")");
            check(!styled("denim_straight_leg_pants_male"), "straight-leg jeans have none (retail: no other model in their wear-style group)");
            check(std::none_of(items.begin(), items.end(), [](const CustomCosmetic& c) { return c.slot == "SkateBoard" && !c.styles.empty(); }),
                  "a deck has no wear styles");
            for (const auto& c : items) {
                const auto what = c.name + " (" + c.slot + " " + c.model_name + ")";
                check(is_custom_cosmetic_material(c.material) && is_custom_cosmetic_texture(c.texture), what + ": marked ids");
                const auto m = sources->db->materials.find(c.material);
                const auto base = sources->db->materials.find(c.base_material);
                bool swapped = m != sources->db->materials.end() && base != sources->db->materials.end() &&
                               m->second.textures.size() == base->second.textures.size() && m->second.shader == base->second.shader;
                if (swapped)
                    for (std::size_t k = 0; k < m->second.textures.size(); ++k)
                        swapped = swapped && m->second.textures[k].first == base->second.textures[k].first &&
                                  (m->second.textures[k].first == "diffuse" ? m->second.textures[k].second == c.texture
                                                                             : m->second.textures[k].second == base->second.textures[k].second);
                check(swapped, what + ": the retail variant's maps, the diffuse swapped");
                const auto* p = parts.find(hex16(c.model), hex16(c.material));
                check(p && p->flag(cac::is_colourizable) && !p->flag(cac::is_used_in_game) && p->flag(cac::is_default_wear_style) &&
                          p->fields[cac::unlock] == cac::missing16 && p->thumbnail == "cosmetic-" + hex16(c.material),
                      what + ": a listed part, recolourable (the whole image), not locked, its own thumbnail");
                if (p) {
                    check(cac::slot_name(p->slot) == c.slot, what + ": in its model's slot");
                    check(p->source == CosmeticSource::custom, what + ": listed as Custom Cosmetics (a marquee prop's item too)");
                    const auto group = parts.wear_style_parts(*p); // the item (its group's default) and its wear styles, nothing else
                    const auto crops_in = static_cast<std::size_t>(std::count_if(group.begin(), group.end(), [&](int g) { return is_crop(parts.parts[static_cast<std::size_t>(g)]); }));
                    bool own_group = std::find(group.begin(), group.end(), p->index) != group.end() && group.size() <= 1 + c.styles.size() + crops_in;
                    for (const int g : group) {
                        const auto& q = parts.parts[static_cast<std::size_t>(g)];
                        own_group = own_group && (g == p->index || (!q.flag(cac::is_default_wear_style) && q.slot == p->slot &&
                                                                    custom_cosmetic_by_material(q.material) == &c && q.thumbnail == p->thumbnail));
                    }
                    check(own_group, what + ": its own wear-style group: the item and its styles");
                    for (const auto& s : c.styles) {
                        const auto sm = sources->db->materials.find(s.material);
                        bool same_image = sm != sources->db->materials.end();
                        if (same_image)
                            for (const auto& [channel, id] : sm->second.textures) same_image = same_image && (channel != "diffuse" || id == c.texture);
                        check(same_image && s.model != c.model && custom_cosmetic_by_material(s.material) == &c,
                              what + ": wear style " + s.model_name + " is the same image on another model");
                    }
                    check(custom_cosmetic_by_material(p->material) == &c, what + ": found by its part's material");
                }
                const auto t = load_custom_cosmetic_texture(c.texture);
                check(t && t->width == 64 && t->height == 128 && t->rgba.size() == 64u * 128u * 4u, what + ": its texture loads");
                const auto thumb = load_custom_cosmetic_thumbnail("cosmetic-" + hex16(c.material), 128, 128);
                check(thumb && thumb->width == 128 && thumb->height == 128 && thumb->rgba[3] == 0 && thumb->rgba[(64 * 128 + 64) * 4 + 3] == 255,
                      what + ": its thumbnail, fitted on a transparent square");
            }
            {   // cached builds: the stamp beside a built skater, and when it goes out of date
                const auto& c = items.front();
                const fs::path skater = tmp / "skaters" / "custom.s3skater", stamp = tmp / "skaters" / "custom.cosmetics.txt",
                               profile = tmp / "skaters" / "custom.profile.txt";
                fs::create_directories(skater.parent_path());
                const std::uint64_t base_id = c.base_material;
                check(custom_cosmetics_build_stamp(std::vector<std::uint64_t>{base_id}).empty(), "stamp: a build without custom items has none");
                save_custom_cosmetics_build_stamp(skater, std::vector<std::uint64_t>{base_id, c.material, c.material});
                check(fs::is_regular_file(stamp) && custom_cosmetics_build_current(skater), "stamp: written beside the skater, and current");
                fs::last_write_time(c.image, fs::last_write_time(c.image) + std::chrono::hours(1));
                check(!custom_cosmetics_build_current(skater), "stamp: a changed image makes the build out of date");
                save_custom_cosmetics_build_stamp(skater, std::vector<std::uint64_t>{base_id});
                check(!fs::exists(stamp) && custom_cosmetics_build_current(skater), "stamp: removed for a build without custom items");
                write_text(profile, "select\tSkateBoard\t" + hex16(c.model) + '\t' + hex16(c.material) + "\nscalar\ttruck\t0.7\n");
                check(!custom_cosmetics_build_current(skater), "stamp: none, and the profile names a custom item: built before the stamps");
                write_text(profile, "select\tSkateBoard\t" + hex16(c.model) + '\t' + hex16(base_id) + "\n");
                check(custom_cosmetics_build_current(skater), "stamp: none, and the profile names retail parts only: current");
                // ==== foreign cosmetics ==== a Skate 1 / Skate 2 item is stamped with the version of the host's rules for them
                const std::uint64_t skate1_top = foreign_model_id(CosmeticSource::skate1, 0x0000129b03e38817ull);
                check(custom_cosmetics_build_stamp(std::vector<std::uint64_t>{base_id, skate1_top}).find(hex16(skate1_top) + " foreign ") != std::string::npos,
                      "stamp: a Skate 1 item is stamped");
                save_custom_cosmetics_build_stamp(skater, std::vector<std::uint64_t>{base_id, skate1_top});
                check(fs::is_regular_file(stamp) && custom_cosmetics_build_current(skater), "stamp: a build with a Skate 1 item, current");
                fs::remove(stamp);
                write_text(profile, "select\tOuterTorso\t" + hex16(skate1_top) + '\t' + hex16(base_id) + "\n");
                check(!custom_cosmetics_build_current(skater), "stamp: none, and the profile names a Skate 1 item: built before the stamps");
            }
            { // ==== hex colours ==== (2026-12-23) a near-black picked hair colour: a dark tint with a dark highlight (it was the grey preset's)
                CasSession s;
                s.sources = sources;
                s.recipe_db = sources->db;
                s.db_big = game / "big" / "db.big";
                s.data_dir = tmp / "hair_data";
                s.record_path = tmp / "hair_profile" / "record.txt";
                if (s.ensure_loaded()) {
                    const auto hair = [&](const std::string& colour) {
                        s.new_player(true);
                        s.set_colour(1, colour);
                        const auto text = s.profile_text();
                        std::array<float, 6> v{};
                        const auto at = text.find("tint\tHair\t");
                        check(at != std::string::npos, "hair colour " + colour + ": a tint line");
                        if (at == std::string::npos) return v;
                        const char* p = text.c_str() + at + 10;
                        for (auto& x : v) { char* end = nullptr; x = std::strtof(p, &end); p = end + 1; } // "b,b,b<tab>h,h,h"
                        return v;
                    };
                    const auto black = hair(cac::hex_colour_name(cac::tint_colour(*cac::hex_colour("#1B1512"))));
                    check(*std::max_element(black.begin(), black.end()) < .04f, "hair colour: a picked near black is dark in both tones"); // (medium brown's highlight is .05, grey's .44)
                    // ... and both tones keep the picked hue (medium brown's per-channel ratio made the highlight olive, a dark brown's orange)
                    for (const auto* code : {"#1B1512", "#3D2719"}) {
                        const auto t = hair(cac::hex_colour_name(cac::tint_colour(*cac::hex_colour(code))));
                        check(std::abs(t[4] / t[3] - t[1] / t[0]) < .02f && std::abs(t[5] / t[3] - t[2] / t[0]) < .02f && t[3] > t[0],
                              std::string("hair colour: ") + code + ": a brighter highlight of the same hue");
                    }
                    const auto preset = hair("black_hair");
                    check(*std::max_element(preset.begin(), preset.end()) < .03f, "hair colour: as the black preset is");
                    const auto blond = hair("blond_hair");
                    const auto as_hex = hair(cac::hex_colour_name({blond[0], blond[1], blond[2]}));
                    bool same = true;
                    for (std::size_t k = 0; k < 6; ++k) same = same && std::abs(blond[k] - as_hex[k]) < .006f;
                    check(same, "hair colour: a preset's own tint as a hex colour keeps its two tones");
                    // clothing with a colour mask: a picked white is the game's own white, a graphic tee (tinted whole) keeps the colour as picked
                    const auto top = [&](bool masked, const std::string& colour) {
                        s.new_player(true);
                        const auto& tops = s.parts.by_slot[cac::outer_torso];
                        const auto i = std::find_if(tops.begin(), tops.end(), [&](int k) {
                            const auto& p = s.parts.parts[static_cast<std::size_t>(k)];
                            return p.source == CosmeticSource::skate3 && !p.flag(cac::is_skinned) && p.flag(cac::is_colourizable) == masked && !custom_cosmetic_by_material(p.material);
                        });
                        check(i != tops.end(), "clothing colour: a top");
                        if (i == tops.end()) return std::string();
                        s.record.installed[cac::outer_torso] = *i;
                        s.record.colours[9] = colour;
                        const auto text = s.profile_text();
                        const auto at = text.find("tint\tOuterTorso\t");
                        return at == std::string::npos ? std::string() : text.substr(at, text.find('\n', at) - at);
                    };
                    const auto white = top(true, "white_clothing");
                    check(white == "tint\tOuterTorso\t2.5,2.5,2.5\t0,0,0" && top(true, "#FFFFFF") == white, "clothing colour: a picked white is the game's own white: " + top(true, "#FFFFFF"));
                    check(top(false, "#FFFFFF").starts_with("tint\tOuterTorso\t1,1,1\t"), "clothing colour: a top tinted whole keeps its picture's own white");
                    // which hair takes a pick as the programs' tint: the game's own; not a marquee cut (tinted whole) or one with its own PBR maps
                    const auto cut = [&](CosmeticSource from) {
                        const auto& hairs = s.parts.by_slot[cac::hair];
                        const auto i = std::find_if(hairs.begin(), hairs.end(), [&](int k) { return s.parts.parts[static_cast<std::size_t>(k)].source == from; });
                        return i == hairs.end() ? nullptr : &s.parts.parts[static_cast<std::size_t>(*i)];
                    };
                    const auto* own = cut(CosmeticSource::skate3);
                    const auto* marquee = cut(CosmeticSource::marquee);
                    check(own && cac::takes_program_tint(*own), "hair colour: the game's own hair takes the tint");
                    check(marquee && !cac::takes_program_tint(*marquee), "hair colour: a marquee cut is seen as picked");
                    const auto shaded = std::find_if(s.parts.parts.begin(), s.parts.parts.end(), [](const cac::Part& p) {
                        const auto* c = custom_cosmetic_by_material(p.material);
                        return c && c->pbr;
                    });
                    check(shaded != s.parts.parts.end(), "hair colour: a part with its own PBR maps");
                    if (own && shaded != s.parts.parts.end()) {
                        auto model = *own;
                        model.material = shaded->material;
                        check(!cac::takes_program_tint(model), "hair colour: a hair with its own PBR maps is seen as picked");
                    }
                }
            }
            { // ==== Custom Cosmetics meshes ==== (user 2026-12-03: "the skin exposed on the crop tops don't allow custom tattoos on the
              // stomach/back area") a woman in a shaped top (the crop wear style) with an upper tattoo: the skin it leaves bare takes it
                ProfileSave profile;
                profile.open(tmp / "crop_profile");
                CasSession s;
                s.sources = sources;
                s.recipe_db = sources->db;
                s.db_big = game / "big" / "db.big";
                s.data_dir = tmp / "crop_data";
                s.record_path = tmp / "crop_profile" / "record.txt";
                s.profile = &profile;
                if (s.ensure_loaded()) {
                    s.new_player(false);
                    int crop = -1;
                    for (const int i : s.parts.by_slot[cac::outer_torso])
                        if (is_custom_cosmetic_model(std::strtoull(s.parts.parts[static_cast<std::size_t>(i)].model.c_str(), nullptr, 16))) { crop = i; break; }
                    check(crop >= 0, "crop tattoo: a part in the crop wear style");
                    if (crop >= 0) {
                        s.record.installed[cac::outer_torso] = crop;
                        s.record.set_stamp(3, "tattoo_test", "00000000deadbeef");
                        s.record.placements[1] = {0.f, 2.f, .1f, .2f};
                        const auto text = s.profile_text();
                        check(text.find("skin\tOuterTorso\t") != std::string::npos && text.find("stamp\tArm\t00000000deadbeef") != std::string::npos &&
                                  text.find("stamp\tOuterTorsoSkin\t00000000deadbeef") != std::string::npos,
                              "crop tattoo: the upper tattoo on the arms and on the skin the crop leaves bare");
                        s.record.topless = true;
                        check(s.profile_text().find("stamp\tOuterTorsoSkin\t") == std::string::npos, "crop tattoo: topless, on the bare torso only");
                        // ==== tattoos ==== (user 2026-12-03: "allow multi tattoo") a zone's other tattoos: stamp lines of the same part before
                        // the zone's own (a reader keeps the last as the stamp), on the skin the crop leaves bare too
                        s.record.topless = false;
                        s.record.tattoos = {{1, 2, {.5f, 3.f, .3f, .4f}, "tattoo_two", "00000000deadbee1"},
                                            {2, 0, {0.f, 2.f, .5f, .5f}, "tattoo_leg", "00000000deadbee2"}};
                        const auto many = s.profile_text();
                        const auto own = many.find("stamp\tArm\t00000000deadbeef"), other = many.find("stamp\tArm\t00000000deadbee1");
                        check(other != std::string::npos && own != std::string::npos && other < own &&
                                  many.find("stamp\tOuterTorsoSkin\t00000000deadbee1") < many.find("stamp\tOuterTorsoSkin\t00000000deadbeef") &&
                                  many.find("stamp\tLeg\t00000000deadbee2\t0\t2\t0.5\t0.5\t2") != std::string::npos,
                              "tattoos: the others before the zone's own, on its part (and the bare skin), the lower one on the legs");
                        s.record.save(s.record_path, s.parts);
                        cac::Record back;
                        check(back.load(s.record_path, s.parts) && back.tattoos == s.record.tattoos && back.stamp(3) && back.stamp(3)->path == "tattoo_test",
                              "tattoos: record.txt keeps them");
                        { // ==== face / hand tattoos ==== zones 5 / 6 live in the readable record alone, whatever the zones' own tattoos are
                            using Tattoo = cac::Record::Tattoo;
                            const auto read = [](const fs::path& p) {
                                std::ifstream in(p, std::ios::binary);
                                return std::string(std::istreambuf_iterator<char>(in), {});
                            };
                            const auto plain = s.record.tattoos;
                            s.save_record();
                            const auto save_before = read(profile.path());
                            const std::vector<Tattoo> ink{{5, 3, {.5f, 4.f, .003f, -.002f}, "tattoo_test", "00000000deadbeef"},
                                                          {6, 2, {0.f, 6.f, 0.f, 0.f}, "local-png:mine.png", "ffffffffffffffff"}};
                            s.record.tattoos.insert(s.record.tattoos.begin(), ink.begin(), ink.end());
                            const std::string face = "stamp\tTattooFace\t00000000deadbeef\t0.5\t4\t0.003\t-0.002\t3\n",
                                              hand = "stamp_png\tTattooHand\tffffffffffffffff\t0\t6\t0\t0\t2\tlocal-png:mine.png\t" +
                                                     local_cas_graphic_revision("local-png:mine.png") + "\n";
                            auto inked = s.profile_text();
                            const auto at = inked.find(face + hand);
                            check(at != std::string::npos, "face / hand tattoos: the profile text's lines, their last number the place");
                            if (at != std::string::npos) inked.erase(at, face.size() + hand.size());
                            check(inked == many, "face / hand tattoos: the rest of the profile text is as without them");
                            s.save_record();
                            check(!save_before.empty() && read(profile.path()) == save_before, "face / hand tattoos: SKATER.P does not change");
                            check(back.load(s.record_path, s.parts) && back.tattoos == s.record.tattoos, "face / hand tattoos: record.txt keeps them");
                            {
                                ProfileSave profile2;
                                profile2.open(tmp / "crop_profile");
                                CasSession s2;
                                s2.sources = sources;
                                s2.db_big = s.db_big;
                                s2.data_dir = s.data_dir;
                                s2.record_path = s.record_path;
                                s2.profile = &profile2;
                                const bool loaded = s2.ensure_loaded();
                                std::erase_if(s2.record.tattoos, [](const Tattoo& t) { return t.zone < ink_zone_face; });
                                check(loaded && s2.from_save && s2.record.tattoos == ink, "face / hand tattoos: they are worn again over the profile's skater");
                            }
                            // a damaged file: lines that do not read are left out, the numbers held to the place's limits, no more than cas_ink_most
                            s.record.tattoos = plain;
                            s.record.save(s.record_path, s.parts);
                            const auto file = read(s.record_path);
                            std::string damaged = "tattoo\t5\t5\t0\t4\t0\t0\tdeadbeef\tno_such_place\n"
                                                  "tattoo\t5\t-1\t0\t4\t0\t0\tdeadbeef\tno_such_place\n"
                                                  "tattoo\t7\t0\t0\t4\t0\t0\tdeadbeef\tno_such_zone\n"
                                                  "tattoo\t5\t0\tx\t4\t0\t0\tdeadbeef\tno_number\n"
                                                  "tattoo\t5\t0\t0\t4\t0\t0\tnot hex\tno_material\n"
                                                  "tattoo\t5\t0\t0\t4\t0\t0\tdeadbeef\t\n"
                                                  "tattoo\t5\t0\t0\t4\t0\n"
                                                  "tattoo\t6\t0\t0\t1e9\t5\t-5\tdeadbeef\tfar\n"
                                                  "tattoo\t6\t0\t0\t4\t0\t0\tdeadbeef\tfar\n" // (the same picture there again)
                                                  "tattoo\t6\t1\tnan\tinf\t0\t0\tdeadbeef\tno_finite\n";
                            write_text(s.record_path, file + damaged);
                            check(back.load(s.record_path, s.parts), "face / hand tattoos: a damaged record.txt still loads");
                            std::erase_if(back.tattoos, [](const Tattoo& t) { return t.zone < ink_zone_face; });
                            const auto held = [](const Tattoo& t) {
                                const auto& p = t.placement;
                                return std::isfinite(p[0]) && p[1] >= .5f && p[1] <= 25.f &&
                                       std::hypot(p[2], p[3]) <= cas_ink_spots(t.zone)[static_cast<std::size_t>(t.location)].reach * 1.0001f;
                            };
                            check(back.tattoos.size() == 2 && back.tattoos[0].path == "far" && back.tattoos[1].path == "no_finite" &&
                                      std::all_of(back.tattoos.begin(), back.tattoos.end(), held),
                                  "face / hand tattoos: damaged lines are left out, wild numbers held to the place's limits");
                            damaged.clear();
                            for (int k = 0; k < 20; ++k) damaged += "tattoo\t5\t" + std::to_string(k % 5) + "\t0\t4\t0\t0\tdeadbeef\tt" + std::to_string(k) + "\n";
                            write_text(s.record_path, file + damaged);
                            check(back.load(s.record_path, s.parts) && back.tattoos.size() == plain.size() + cas_ink_most && back.tattoos.back().path == "t15",
                                  "face / hand tattoos: no more than sixteen");
                        }
                        s.record.tattoos.clear();
                    }
                } else std::printf("SKIP: crop tattoo (no Edit Skater session: db.big?)\n");
            }
            const auto first = std::vector<CustomCosmetic>(items.begin(), items.end());
            const auto again = open_cas_sources(cac, {}, &game_paths);
            bool stable = custom_cosmetics().size() == first.size();
            for (std::size_t i = 0; stable && i < first.size(); ++i) stable = custom_cosmetics()[i].material == first[i].material;
            check(stable, "the same ids on another load");
            check(!load_custom_cosmetic_texture(0xCE5D000000000001ull), "an unknown item texture does not load");
            set_custom_cosmetics_dir({});
        }
    } catch (const std::exception& e) {
        check(false, std::string("exception: ") + e.what());
    }
    fs::remove_all(tmp, ec);
    std::printf("%s (%d failures)\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
