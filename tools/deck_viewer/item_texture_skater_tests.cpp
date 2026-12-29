// SPDX-License-Identifier: GPL-3.0-only
// ==== item textures ==== (item_texture.hpp) CasLiveSkater builds the default skater with a picture on every part: only the base maps change,
// a colour change paints them again in place, a moving picture gets a painted video's name, a line for another material changes nothing.
// Usage: skate3_item_texture_skater_tests <game data folder (big/, content/)> <repo root>
#include "skate3/io/long_path.hpp"
#include "cas_live_skater.hpp"
#include "skate3/assets/item_texture.hpp"
#include <cstring>
#include <iostream>
#include <set>
#include <thread>

using skate3::viewer::host::CasLiveSkater;
namespace assets = skate3::assets;
namespace fs = std::filesystem;

int main(int argc, char** argv) try {
    if (argc < 3) { std::cerr << "usage: skate3_item_texture_skater_tests <game data> <repo root>\n"; return 2; }
    int failures = 0;
    const auto check = [&](bool ok, const std::string& what) { failures += !ok; std::cout << (ok ? "ok   " : "FAIL ") << what << '\n'; };
    const fs::path data = fs::absolute(argv[1]), root = fs::absolute(argv[2]), dir = fs::temp_directory_path() / "skate3_item_texture_skater_tests", home = fs::current_path();
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "custom-graphics");
    fs::current_path(dir); // (custom-graphics/ is in the working folder)
    CasLiveSkater live;
    if (!live.open(data / "content/createacharacter.big", data, root / "private")) { std::cerr << "FAIL no Create-A-Skater data\n"; return 1; }
    // left half red, right half blue
    assets::SkateTexture picture;
    picture.width = 64, picture.height = 64;
    for (int i = 0; i < 64 * 64; ++i) for (const int v : {i % 64 < 32 ? 255 : 0, 0, i % 64 < 32 ? 0 : 255, 255}) picture.rgba.push_back(static_cast<std::uint8_t>(v));
    check(assets::write_png_file(dir / "custom-graphics/half.png", picture), "a picture");
    // the default recipe's own parts (local/cache/skaters/default.profile.txt has the same)
    struct Part { const char *slot, *model, *material; };
    const std::vector<Part> parts{{"Rostral", "9461df2eb3d482dc", "2c7f3817001715dc"}, {"Arm", "af71f8ae8ef28d10", "0000557b03e38817"}, {"Hair", "bab72a34fa64163b", "00000c4c03e38817"},
        {"Feet", "85b73da337acc9ce", "2c7f381700171aa8"}, {"Pants", "d92b14a037b78985", "2c7f3817001719cd"}, {"OuterTorso", "a3a732c5dd7e7e2c", "0000129b03e38817"},
        {"SkateBoard", "a841a65d5c4dd593", "000044e603e38817"}, {"SkateTruck", "c6f01c93097b7fb5", "000048e603e38817"}, {"SkateWheel", "87d0fa0ea0366b23", "00004acc03e38817"}};
    std::string plain = "male\t1\n", textured;
    for (const auto& p : parts) {
        plain += std::string("select\t") + p.slot + '\t' + p.model + '\t' + p.material + '\n';
        if (p.slot != std::string("Rostral") && p.slot != std::string("Arm"))
            textured += std::string("stamp_png\tTexture_") + p.slot + '\t' + p.material + "\t64\t64\t0\t0\t0\tlocal-png:half.png\t1\n";
    }
    const auto build = [&](const std::string& text) {
        live.submit(CasLiveSkater::parse(text));
        for (;;) {
            if (auto b = live.take()) return std::move(*b);
            if (!live.busy()) throw std::runtime_error("no skater was built");
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    };
    const auto base = [](const CasLiveSkater::Built& b, const std::string& slot) -> const assets::SkateTexture* {
        for (const auto& m : b.maps) if (m.kind == 5 && m.material == "Retail_" + slot) return &m.texture;
        return nullptr;
    };
    const auto halves = [](const assets::SkateTexture* t) { // the picture from edge to edge
        if (!t || t->rgba.empty()) return false;
        const auto red = [&](std::size_t x, std::size_t y) { const auto* p = &t->rgba[(y * t->width + x) * 4]; return p[0] > 250 && p[2] < 5 ? 1 : p[2] > 250 && p[0] < 5 ? -1 : 0; };
        for (const std::size_t y : {std::size_t(0), std::size_t(t->height / 2), std::size_t(t->height - 1)})
            if (red(0, y) != 1 || red(t->width * 3 / 8, y) != 1 || red(t->width * 5 / 8, y) != -1 || red(t->width - 1, y) != -1) return false;
        return true;
    };
    const auto before = build(plain), after = build(plain + textured);
    check(before.maps.size() == after.maps.size() && before.model.vertices.size() == after.model.vertices.size(), "the same skater");
    std::size_t others = 0;
    for (std::size_t i = 0; i < std::min(before.maps.size(), after.maps.size()); ++i) {
        const auto &a = before.maps[i], &b = after.maps[i];
        if (a.kind != 5) others += a.material != b.material || a.kind != b.kind || a.texture.rgba != b.texture.rgba;
    }
    check(others == 0, "its other maps as they were");
    for (const auto& p : parts) {
        const std::string slot = p.slot;
        const auto *a = base(before, slot), *b = base(after, slot);
        if (slot == "Rostral" || slot == "Arm") { check(a && b && a->rgba == b->rgba, slot + " has no picture: as it was"); continue; }
        check(halves(b) && !halves(a), slot + ": the picture over its whole map");
        bool gloss = a && b && a->width == b->width && a->height == b->height;
        for (std::size_t i = 3; gloss && i < a->rgba.size(); i += 4) gloss = a->rgba[i] == b->rgba[i];
        check(gloss, slot + ": its map's alpha kept");
    }
    // a colour: the bank stays white and the map is painted again, in place
    const auto tinted = live.retinted(CasLiveSkater::parse(plain + textured + "tint\tOuterTorso\t0.2,0.4,0.6\t0.2,0.4,0.6\n"));
    check(tinted && std::any_of(tinted->begin(), tinted->end(), [&](const auto& m) { return m.material == "Retail_OuterTorso" && m.kind == 5 && m.image && halves(m.image.get()); }),
          "a colour repaints the top's map without a rebuild, the picture keeps its own colours");
    check(build(plain).maps.size() == before.maps.size() && base(build(plain), "Pants")->rgba == base(before, "Pants")->rgba, "taken off: the item's own texture");
    const auto other = build(plain + "stamp_png\tTexture_Pants\t0000000000000001\t64\t64\t0\t0\t0\tlocal-png:half.png\t1\n");
    check(base(other, "Pants")->rgba == base(before, "Pants")->rgba, "a line for another material changes nothing");
    // placed: over part of the item's own texture, the right way round; moved, it is painted again in place
    const auto placed = [&](const char* top) {
        return plain + "stamp_png\tTexture_OuterTorso\t0000129b03e38817\t" + top + "\t1\tlocal-png:half.png\t1\n" +
               "stamp_png\tTexture_SkateBoard\t000044e603e38817\t0.0000\t1.0000\t0.0000\t0.0000\t1\tlocal-png:half.png\t1\n";
    };
    const auto partly = [](const assets::SkateTexture* t) { // some of it red, some blue, most of it neither
        if (!t) return false;
        std::size_t red = 0, blue = 0;
        for (std::size_t i = 0; i < t->rgba.size(); i += 4) {
            red += t->rgba[i] > 200 && t->rgba[i + 1] < 60 && t->rgba[i + 2] < 60;
            blue += t->rgba[i + 2] > 200 && t->rgba[i] < 60 && t->rgba[i + 1] < 60;
        }
        return red > 100 && blue > 100 && red + blue < t->rgba.size() / 8; // (under half the texels)
    };
    const auto put = build(placed("0.0000\t1.0000\t0.0000\t0.0000"));
    check(partly(base(put, "OuterTorso")) && partly(base(put, "SkateBoard")), "placed: over part of the map only");
    const auto moved = live.retinted(CasLiveSkater::parse(placed("0.0000\t0.5000\t0.2500\t0.0000")));
    check(moved && std::any_of(moved->begin(), moved->end(), [&](const auto& m) { return m.material == "Retail_OuterTorso" && m.kind == 5 && m.image && partly(m.image.get()); }),
          "a new placement repaints the top's map without a rebuild");
    const auto same = build(placed("0.0000\t0.5000\t0.2500\t0.0000")); // (the fast way paints the picture alone over the kept map)
    check(moved && std::any_of(moved->begin(), moved->end(), [&](const auto& m) { const auto* t = base(same, "OuterTorso"); return m.material == "Retail_OuterTorso" && m.image && t && m.image->rgba == t->rgba; }),
          "moved, the top's map is the one a rebuild makes");
    // several on a part: the later over the earlier, moved it is painted again alone, and a deck's under its grip
    const std::string over = placed("0.0000\t0.5000\t0.0000\t0.0000"), line = "stamp_png\tTexture_OuterTorso\t0000129b03e38817\t0.0000\t";
    const auto top_of = [&](const std::string& text) { const auto b = build(text); return base(b, "OuterTorso") ? base(b, "OuterTorso")->rgba : std::vector<std::uint8_t>{}; };
    const auto one = top_of(over), both = top_of(over + line + "0.2000\t0.2500\t0.0000\t1\tlocal-png:half.png\t1\n");
    std::size_t kept = 0, added = 0;
    for (std::size_t i = 0; i < one.size() && one.size() == both.size(); i += 4) {
        const bool painted = (one[i] > 200 && one[i + 2] < 60) || (one[i + 2] > 200 && one[i] < 60), same_there = std::equal(one.begin() + std::ptrdiff_t(i), one.begin() + std::ptrdiff_t(i) + 4, both.begin() + std::ptrdiff_t(i));
        kept += painted && same_there, added += !same_there;
    }
    check(kept > 100 && added > 100, "a second picture: the first is still there");
    const auto beside = line + "0.2000\t0.2500\t0.3000\t1\tlocal-png:half.png\t1\n";
    const auto again_moved = live.retinted(CasLiveSkater::parse(over + beside));
    const auto rebuilt = top_of(over + beside);
    check(again_moved && std::any_of(again_moved->begin(), again_moved->end(), [&](const auto& m) { return m.material == "Retail_OuterTorso" && m.image && m.image->rgba == rebuilt; }),
          "the second one moved: painted in place, as a rebuild makes it");
    // the game's own graphics on a deck: the others on the part's chart, the last line its own one
    const std::string graphic = "stamp_png\tSkateBoard\t0000000000000001\t0\t1\t0\t0\t3\tlocal-png:half.png\t1\n";
    const auto charts = [](const CasLiveSkater::Built& b) { return std::count_if(b.maps.begin(), b.maps.end(), [](const auto& m) { return m.material == "Retail_SkateBoard" && (m.kind == 16 || m.kind == 17); }); };
    check(charts(build(plain + graphic)) == 0 && charts(build(plain + graphic + graphic)) == 2, "a deck's second graphic is on its chart");
    const auto sources = assets::cas_sources();
    const auto model = sources->db->models.find(0xa3a732c5dd7e7e2cull);
    const auto bytes = model != sources->db->models.end() ? sources->read(assets::cas_model_path(model->second)) : std::nullopt;
    const auto frame_of_top = bytes ? assets::item_texture_frame(assets::read_cas_part_geometry(*bytes, "OuterTorso")) : assets::ItemTextureFrame{{}, {}};
    check(frame_of_top.step[0] > 0 && frame_of_top.step[3] < 0, "a tee's picture is the right way round");
    // hair: its program lights with bank rows 16 (the colour) and 17 (the highlight), both times the map squared. What the picture leaves free keeps both
    const std::string hair = plain + "select\tHair\tbab72a34fa64163b\t00000c4c03e38817\ntint\tHair\t0.08,0.04,0.02\t0.1,0.06,0.04\n";
    const auto lit = [&](const CasLiveSkater::Built& b, std::uint32_t row) {
        std::array<double, 3> out{};
        const auto* map = base(b, "Hair");
        const auto bank = std::find_if(b.maps.begin(), b.maps.end(), [](const auto& m) { return m.kind == 4 && m.material == "Retail_Hair"; });
        if (!map || bank == b.maps.end()) return out;
        for (std::size_t c = 0; c < 3; ++c) {
            float colour{};
            std::memcpy(&colour, &bank->texture.rgba[(32 + row * 4 + c) * 4], 4);
            for (std::size_t i = c; i < map->rgba.size(); i += 4) out[c] += double(map->rgba[i]) * map->rgba[i] * colour;
            out[c] /= double(map->rgba.size());
        }
        return out;
    };
    const auto combed = build(hair), painted = build(hair + "stamp_png\tTexture_Hair\t00000c4c03e38817\t0.0000\t1.0000\t50.0000\t0.0000\t1\tlocal-png:half.png\t1\n");
    for (const std::uint32_t row : {16u, 17u}) {
        const auto was = lit(combed, row), is = lit(painted, row);
        for (std::size_t c = 0; c < 3; ++c) check(was[c] > 0 && std::abs(is[c] / was[c] - 1) < .15, "hair keeps its colour and its highlight round a picture");
    }
    const auto cut = sources->db->models.find(0xbab72a34fa64163bull);
    const auto hair_bytes = cut != sources->db->models.end() ? sources->read(assets::cas_model_path(cut->second)) : std::nullopt;
    check(hair_bytes && assets::item_texture_frame(assets::read_cas_part_geometry(*hair_bytes, "Hair")).at[1] < .3f, "hair's picture starts at its front, not its back"); // (its back is at .7)
    // a moving picture: the top's map is a painted video, each frame over the whole map; and on the grip, still there after newer painters
    assets::StreamedCasGraphic frames;
    frames.frames = {std::make_shared<const assets::SkateTexture>(picture), std::make_shared<const assets::SkateTexture>(picture)};
    frames.frame_ms = 40;
    assets::set_streamed_cas_graphic("itemframes.gif", frames);
    const auto painter = [&](const CasLiveSkater::Built& b, const char* slot) { const auto* t = base(b, slot); return t && assets::is_cas_painted_video(t->name) ? assets::cas_video_painter(t->name) : nullptr; };
    const std::string moving = plain + "stamp_png\tTexture_OuterTorso\t0000129b03e38817\t64\t64\t0\t0\t0\tnet-png:itemframes.gif\t1\n" +
                               "stamp_png\tGripGraphic\t0\t0\t0\t0\t1\t0\tnet-png:itemframes.gif\t1\n";
    const auto plays = build(moving);
    const auto top = painter(plays, "OuterTorso"), grip = painter(plays, "SkateBoard");
    const auto frame = top ? top->paint(picture) : assets::SkateTexture{};
    check(top && grip && halves(&frame), "a moving picture plays, each frame over the whole map");
    if (top) for (int i = 0; i < 20; ++i) assets::set_cas_video_painter("cas-painted:filler-" + std::to_string(i), top);
    const auto again = build(moving);
    check(painter(again, "OuterTorso") && painter(again, "SkateBoard"), "they still play after many newer ones");
    // a face tattoo moved: painted again in place, or on a whole new skater when the part shapes were dropped meanwhile (the second run)
    const auto tattoo = [&](const char* turn) {
        const auto b = build(plain + "stamp_png\tTattooFace\t0000000000000001\t" + turn + "\t1\t0\t0\t0\tlocal-png:half.png\t1\n");
        if (b.repaint) for (const auto& patch : *b.repaint) if (patch.kind == 18 && patch.image) return patch.image->rgba;
        for (const auto& m : b.maps) if (m.kind == 18) return m.texture.rgba;
        return std::vector<std::uint8_t>{};
    };
    const auto upright = tattoo("0"), turned = tattoo("1");
    check(!upright.empty() && !turned.empty() && upright != turned, "a face tattoo turned");
    // ==== look limits ==== a look past what Edit Skater can make is held to the limits, and a skater is still built
    std::string wild = plain + "scalar\tmorphs.fat\t1000000\nscalar\tmorphs.thin\tnan\ntint\tPants\t1e30,nan,-5\t0,0,2\n";
    for (int i = 0; i < 300; ++i) {
        const auto n = std::to_string(i);
        wild += "select\tPants\td92b14a037b78985\t2c7f3817001719cd\nselect\tMadeUp" + n + "\td92b14a037b78985\t2c7f3817001719cd\nselect\tAccessory_" + n + "\t1\t1\n" + graphic;
    }
    const auto look = CasLiveSkater::parse(wild);
    std::set<std::string> slots;
    for (const auto& p : look.parts) slots.insert(p.slot);
    check(look.parts.size() == CasLiveSkater::parts_most && slots.size() == look.parts.size() && slots.contains("Accessory_1") && !slots.contains("Accessory_0") && !slots.contains("MadeUp0"),
          "a part a slot, the game's own slots, not more than the most");
    check(look.tattoos.at("SkateBoard").size() + 1 == assets::item_pictures_most, "not more graphics on a part than Edit Skater puts there");
    const std::array<float, 3> most{8.f, 0.f, 0.f}, blue{0.f, 0.f, 2.f};
    check(look.morphs.fat == 2.f && look.morphs.thin == -1.f && look.tints.at("Pants")[0] == most && look.tints.at("Pants")[1] == blue, "its shape and colours within bounds");
    const auto crowded = build(wild);
    check(crowded.model.vertices.size() == before.model.vertices.size() && charts(crowded) == 2, "and its skater is built");
    check(CasLiveSkater::surface(before.model) > 1 && CasLiveSkater::surface(before.model) < 5, "a skater's surface in square metres");
    fs::current_path(home);
    fs::remove_all(dir, ec);
    std::cout << (failures ? "FAILED\n" : "ALL PASSED\n");
    return failures ? 1 : 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
