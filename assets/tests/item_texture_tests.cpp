// SPDX-License-Identifier: GPL-3.0-only
// ==== item textures ==== item_texture.hpp: the record's text, the paint (stretched over the UV square, gloss kept, clear parts the item in
// its colour), a real file's size, and with the game's data (argument 1) the line a worn item's picture gives the skater's text.
#include "skate3/assets/asset_export.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/griptape.hpp"
#include "skate3/assets/item_texture.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <limits>

namespace fs = std::filesystem;
using namespace skate3::assets;
namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s   %s\n", ok ? "ok" : "FAIL", what.c_str());
}
using Rgba = std::array<std::uint8_t, 4>;
template <class Colour> SkateTexture make(std::uint32_t w, std::uint32_t h, Colour colour) {
    SkateTexture t;
    t.width = w, t.height = h;
    for (std::uint32_t y = 0; y < h; ++y)
        for (std::uint32_t x = 0; x < w; ++x) { const Rgba c = colour(x, y); t.rgba.insert(t.rgba.end(), c.begin(), c.end()); }
    return t;
}
Rgba at(const SkateTexture& t, double u, double v) {
    const auto* p = &t.rgba[(std::size_t(v * t.height) * t.width + std::size_t(u * t.width)) * 4];
    return {p[0], p[1], p[2], p[3]};
}
bool near(const Rgba& a, const Rgba& b) {
    for (std::size_t k = 0; k < 4; ++k) if (std::abs(int(a[k]) - int(b[k])) > 2) return false;
    return true;
}
constexpr Rgba red{255, 0, 0, 255}, green{0, 255, 0, 255}, blue{0, 0, 255, 255}, clear{0, 0, 0, 0};

void text() {
    const std::vector<ItemTexture> two{{"00000c4c03e38817", "0000000000000abc", "local-png:my tee.png"}, {"1", "2", "local-png:spin.gif"}};
    check(parse_item_textures(item_textures_text(two)) == two, "the list's text reads back");
    check(parse_item_textures("1:2=local-png:../x.png|1:2=net-png:a.png|zz:2=local-png:a.png|12=local-png:a.png|=|1:2=local-png:a.exe||3:4=local-png:b.png") ==
              std::vector<ItemTexture>{{"3", "4", "local-png:b.png"}}, "what does not read is left out");
    std::vector<ItemTexture> many;
    for (std::size_t i = 0; i < item_textures_kept + 5; ++i) many.push_back({std::to_string(i), "1", "local-png:a.png"});
    const auto kept = parse_item_textures(item_textures_text(many));
    check(kept.size() == item_textures_kept && kept.front().model == "5", "the oldest go past the limit");
    const std::vector<ItemTexture> placed{{"1", "2", "local-png:a.png", ItemTexturePlacement{.5f, 2.f, -.25f, 1.f}}};
    check(parse_item_textures(item_textures_text(placed)) == placed, "a placed entry reads back");
    check(parse_item_textures("1:2:0,1,x,0=local-png:a.png").empty() && !parse_item_texture_placement("0"), "a broken placement is left out, 0 is none");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(checked_item_texture_placement({nan, 1e9f, nan, -1e9f}) == ItemTexturePlacement{0.f, 50.f, 0.f, -50.f}, "a placement is brought into its limits");
}
void hidden() {
    const std::string look = "select\tHat\t1\t2\nstamp\tHat\t3\t0\t1\t0\t0\t4\nstamp_png\tHat\t0\t0\t1\t0\t0\t4\tlocal-png:a.png\tr\nmale\t1\ncorrected\n";
    check(without_hidden_logos(look) == look, "Custom Logos on: a look's text as it is");
    set_custom_logos_shown(false);
    check(without_hidden_logos(look) == "select\tHat\t1\t2\nstamp\tHat\t3\t0\t1\t0\t0\t4\nmale\t1\ncorrected\n", "Custom Logos off: only the player's picture is left out, the game's graphic stays");
    check(without_hidden_logos("male\t1") == "male\t1" && without_hidden_logos("").empty() && without_hidden_logos("a\nstamp_png\tHat").compare("a\n") == 0, "a text without a last line break");
    set_custom_logos_shown(true);
}
void paint() {
    const auto map = make(32, 32, [](std::uint32_t x, std::uint32_t) { return Rgba{200, 100, 50, std::uint8_t(x < 16 ? 40 : 90)}; });
    // a 128 x 64 picture (red | blue over green | clear) in its 64 sheet: 60 x 30, two clear columns at the sides and 17 rows above and below
    const auto sheet = make(64, 64, [](std::uint32_t x, std::uint32_t y) {
        if (x < 2 || x >= 62 || y < 17 || y >= 47) return clear;
        return y < 32 ? (x < 32 ? red : blue) : (x < 32 ? green : clear);
    });
    const auto out = paint_item_texture(map, sheet, 128, 64, std::nullopt, false);
    check(out.width == 64 && out.height == 64, "the map takes the picture's detail");
    check(near(at(out, .01, .01), {255, 0, 0, 40}) && near(at(out, .99, .01), {0, 0, 255, 90}) && near(at(out, .01, .99), {0, 255, 0, 40}),
          "the picture covers the UV square to its corners, the map's gloss stays");
    check(near(at(out, .9, .9), {200, 100, 50, 90}), "its clear part shows the item");
    const std::array<float, 3> dye{.25f, 1.f, 0.f};
    check(near(at(paint_item_texture(map, sheet, 128, 64, dye, false), .9, .9), {100, 100, 0, 90}) &&
              near(at(paint_item_texture(map, sheet, 128, 64, dye, true), .9, .9), {50, 100, 0, 90}) &&
              near(at(paint_item_texture(map, sheet, 128, 64, dye, false), .1, .1), {255, 0, 0, 40}), "the item's colour is on the item, not on the picture");
    check(near(at(paint_item_texture(map, {}, 0, 0, dye, true), .5, .5), {50, 100, 0, 90}), "no picture: the item in its colour");
    check(near(at(paint_item_texture(map, {}, 0, 0, std::array<float, 3>{1.f, 4.f, 2.25f}, false), .5, .5), {200, 200, 75, 90}), "a colour brighter than white (the white preset)");
    const auto base = make(64, 64, [](std::uint32_t x, std::uint32_t) { return Rgba{200, 100, 50, std::uint8_t(x < 32 ? 40 : 90)}; });
    const auto picture = grip_picture(make(64, 64, [](std::uint32_t x, std::uint32_t) { return x < 32 ? red : blue; }));
    const auto put = [&](const ItemTexturePlacement& p) { return place_item_texture(base, picture, p, {{.5f, .5f}, {.5f, 0.f, 0.f, -.5f}}); };
    const auto is = [](const SkateTexture& t, double u, double v, const Rgba& c) { const auto got = at(t, u, v); return near(got, {c[0], c[1], c[2], got[3]}); };
    const Rgba own{200, 100, 50, 255};
    const auto start = put(item_texture_start);
    bool kept = start.rgba.size() == base.rgba.size();
    for (std::size_t i = 0; kept && i < start.rgba.size(); ++i) {
        const std::size_t x = i / 4 % 64, y = i / 4 / 64;
        if (i % 4 == 3 || x < 15 || x > 48 || y < 15 || y > 48) kept = start.rgba[i] == base.rgba[i];
    }
    check(kept && is(start, .35, .35, red) && is(start, .35, .65, red) && is(start, .65, .5, blue), "placed: in its box only, the map's alpha kept");
    const auto right = put({0.f, 1.f, .5f, 0.f}), up = put({0.f, 1.f, 0.f, .5f});
    check(is(right, .65, .5, red) && is(right, .85, .5, blue) && is(right, .35, .5, own), "moved right");
    check(is(up, .35, .25, red) && is(up, .35, .65, own), "moved up: to smaller v");
    const auto half = put({0.f, .5f, 0.f, 0.f}), turned = put({1.5707963f, 1.f, 0.f, 0.f});
    check(is(half, .44, .5, red) && is(half, .56, .5, blue) && is(half, .3, .5, own) && is(half, .5, .3, own), "half the size");
    check(is(turned, .5, .65, red) && is(turned, .5, .35, blue), "turned counter-clockwise: left goes down");
}
void session(const fs::path& game) {
    const auto big = game / "content" / "createacharacter.big";
    std::error_code ec;
    if (!fs::exists(big, ec) || !fs::exists(game / "big" / "db.big", ec)) { std::printf("INFO no game data: the skater's text is not checked\n"); return; }
    set_cas_createacharacter(big);
    CasSession s;
    s.sources = cas_sources();
    s.db_big = game / "big" / "db.big";
    s.record_path = fs::current_path() / "record.txt";
    if (!s.ensure_loaded()) { check(false, "a session"); return; }
    s.new_player(true);
    const auto& tee = s.parts.parts[static_cast<std::size_t>(s.record.installed[cac::outer_torso])];
    const auto line = "stamp_png\tTexture_OuterTorso\t" + tee.material + "\t96\t48\t0\t0\t0\tlocal-png:wide.png\t";
    check(s.profile_text(true).find("Texture_") == std::string::npos, "no picture: no line");
    s.record.colours[cac::item_texture_slot] = item_textures_text({{tee.model, tee.material, "local-png:wide.png"}, {"1", "2", "local-png:wide.png"}});
    const auto text = s.profile_text(true);
    check(text.find(line) != std::string::npos && text.find("Texture_") == text.rfind("Texture_"), "the worn item's picture and its size, only the worn one's");
    auto without = text;
    if (const auto at_line = text.find(line); at_line != std::string::npos) without.erase(at_line, text.find('\n', at_line) + 1 - at_line);
    set_custom_logos_shown(false);
    const auto off = s.profile_text(true);
    set_custom_logos_shown(true);
    check(off == without && off != text && s.profile_text(true) == text, "Custom Logos off: the same skater without the picture, and with it again once on");
    const ItemTexturePlacement moved{.5f, 2.f, -.25f, 1.f};
    s.record.colours[cac::item_texture_slot] = item_textures_text({{tee.model, tee.material, "local-png:wide.png", moved}});
    check(s.profile_text(true).find("stamp_png\tTexture_OuterTorso\t" + tee.material + "\t0.5000\t2.0000\t-0.2500\t1.0000\t1\tlocal-png:wide.png\t") != std::string::npos,
          "a placed picture: its placement in the line");
    // several on an item: a line each, the top one last
    s.record.colours[cac::item_texture_slot] = item_textures_text({{tee.model, tee.material, "local-png:wide.png", moved}, {"1", "2", "local-png:wide.png"}, {tee.model, tee.material, "local-png:wide.png"}});
    const auto several = s.profile_text(true);
    check(several.find("Texture_OuterTorso\t" + tee.material + "\t0.5000") < several.find("Texture_OuterTorso\t" + tee.material + "\t96") && several.find("Texture_OuterTorso\t" + tee.material + "\t96") != std::string::npos,
          "several pictures on an item, in their order");
    // the game's own graphics: a deck's others before its own one, kept by the readable record and by the text beside a save
    s.record.set_stamp(2, "own_graphic", "00000c4c03e38817");
    s.record.locations[3] = 0;
    s.record.tattoos.push_back({3, 0, {.5f, 1.f, 0.f, 0.f}, "other_graphic", "00000c4c03e38818"});
    s.record.tattoos.push_back({4, 0, {.5f, 1.f, 0.f, 0.f}, "hat_graphic", "00000c4c03e38819"});
    const auto board = s.profile_text(true);
    check(board.find("stamp\tSkateBoard\t00000c4c03e38818\t") < board.find("stamp\tSkateBoard\t00000c4c03e38817\t") && board.find("stamp\tSkateBoard\t00000c4c03e38817\t") != std::string::npos &&
              board.find("00000c4c03e38819") == std::string::npos, "a deck's graphics, its own one last; none for a hat without its own");
    s.record.save(s.record_path, s.parts);
    cac::Record stamped;
    check(stamped.load(s.record_path, s.parts) && stamped.tattoos == s.record.tattoos, "the readable record keeps an item's other graphics");
    s.record.tattoos.clear();
    s.record.remove_stamp(2);
    // the game itself wears other parts for some items (a worn shoe, deck and wheel, the cut under a hat): the picture goes with the item
    std::vector<ItemTexture> all;
    for (const int slot : {cac::hair, cac::feet, cac::skate_board, cac::skate_truck, cac::skate_wheel, cac::pants}) {
        const auto& p = s.parts.parts[static_cast<std::size_t>(s.record.installed[static_cast<std::size_t>(slot)])];
        all.push_back({p.model, p.material, "local-png:wide.png"});
    }
    s.record.colours[cac::item_texture_slot] = item_textures_text(all);
    for (const char* slot : {"Hair", "Feet", "SkateBoard", "SkateTruck", "SkateWheel", "Pants"})
        check(s.profile_text(true).find(std::string("stamp_png\tTexture_") + slot + '\t') != std::string::npos && s.profile_text(false).find(std::string("stamp_png\tTexture_") + slot + '\t') != std::string::npos,
              (std::string(slot) + ": in Edit Skater and in the game").c_str());
    const int deck = s.record.installed[cac::skate_board];
    for (const char* colour : {"#ff0000", "#0000ff"}) s.set_colour(11, colour);
    const auto presets = s.colours_for_zone(11);
    s.set_colour(11, presets.back().name);
    check(presets.size() > 1 && s.record.installed[cac::skate_board] != deck && s.profile_text(true).find("stamp_png\tTexture_SkateBoard\t") != std::string::npos, "the colour deck keeps it in another colour");
    s.record.colours[cac::item_texture_slot] = item_textures_text({{tee.model, tee.material, "local-png:wide.png"}, {"1", "2", "local-png:wide.png"}});
    check(text.find("colour\t27\t") == std::string::npos, "the list itself is not in the text (its length is limited online)");
    s.record.save(s.record_path, s.parts);
    cac::Record back;
    check(back.load(s.record_path, s.parts) && back.colours == s.record.colours, "the readable record keeps the list");
    { // Export Assets: the texture beside the .glb, and alone, is the game's without its alpha (the shine)
        const auto model = export_cas_asset(*s.sources, "0x" + tee.model + ":0x" + tee.material, AssetExportFormat::glb, "tee.glb");
        const auto alone = export_cas_asset(*s.sources, "0x" + tee.model + ":0x" + tee.material, AssetExportFormat::png, "alone");
        check(model.files == std::vector<fs::path>{"tee.glb", "tee_diffuse.png"} && alone.files == std::vector<fs::path>{"alone.png"}, "the files an export writes");
        std::uint64_t id = 0;
        for (const auto& [channel, texture] : s.sources->db->materials.at(alone.variant).textures) if (channel == "diffuse") id = texture;
        auto plain = decode_cas_texture(*s.sources->read(cas_texture_path(id)), "tee");
        const auto with_shine = plain.rgba;
        for (std::size_t i = 3; i < plain.rgba.size(); i += 4) plain.rgba[i] = 255;
        const auto beside = decode_image_file("tee_diffuse.png"), own = decode_image_file("alone.png");
        check(with_shine != plain.rgba && beside && own && beside->rgba == plain.rgba && own->rgba == plain.rgba, "its colour as it is, its shine gone");
    }
    s.record.colours[cac::item_texture_slot] = item_textures_text({{tee.model, tee.material, "local-png:gone.png"}});
    check(s.profile_text(true).find("Texture_") == std::string::npos, "a deleted picture: the item as it is");
}
} // namespace
int main(int argc, char** argv) {
    text();
    hidden();
    paint();
    // custom-graphics/ is in the working folder: a folder of this test's own
    const fs::path game = argc > 1 ? fs::absolute(argv[1]) : fs::path();
    const auto dir = fs::temp_directory_path() / "skate3_item_texture_tests", home = fs::current_path();
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    fs::current_path(dir);
    check(write_png_file("wide.png", make(96, 48, [](std::uint32_t x, std::uint32_t) { return x < 48 ? red : blue; })), "a picture");
    const auto reference = import_local_cas_graphic(dir / "wide.png");
    check(reference == "local-png:wide.png" && local_cas_graphic_size(*reference) == std::array<std::uint32_t, 2>{96, 48}, "its own size is read");
    check(!local_cas_graphic_size("local-png:none.png"), "no file, no size");
    if (reference)
        if (const auto sheet = load_local_cas_graphic(*reference)) {
            const auto out = paint_item_texture(make(16, 16, [](std::uint32_t, std::uint32_t) { return green; }), *sheet, 96, 48, std::nullopt, false);
            check(out.width == 128 && out.height == 64 && near(at(out, 0, 0), red) && near(at(out, .99, .99), blue) && near(at(out, .4, .5), red) && near(at(out, .6, .5), blue),
                  "the file's own sheet covers the map edge to edge");
        } else check(false, "its sheet");
    session(game);
    fs::current_path(home);
    fs::remove_all(dir, ec);
    std::printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
    return failures ? 1 : 0;
}
