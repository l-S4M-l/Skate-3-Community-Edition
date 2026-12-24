// SPDX-License-Identifier: GPL-3.0-only
// ==== item textures ==== item_texture.hpp: the record's text, the paint (stretched over the UV square, gloss kept, clear parts the item in
// its colour), a real file's size, and with the game's data (argument 1) the line a worn item's picture gives the skater's text.
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/item_texture.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>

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
    s.record.colours[cac::item_texture_slot] = item_textures_text({{tee.model, tee.material, "local-png:gone.png"}});
    check(s.profile_text(true).find("Texture_") == std::string::npos, "a deleted picture: the item as it is");
}
} // namespace
int main(int argc, char** argv) {
    text();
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
