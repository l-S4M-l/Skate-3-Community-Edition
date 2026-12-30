// SPDX-License-Identifier: GPL-3.0-only
// ==== old city maps ==== Skate 1's and Skate 2's own city maps on the Challenge Map, the Online Challenge Map and Party Play's
// (old_city_maps.hpp): which picture and markers the rows have, a marker's place, an indoor
// place's (its door), a category's icons; Skate 3's rows as they were. With the player's Skate 1 / Skate 2 (env SKATE1_DATA / SKATE2_DATA,
// or where the game looks for them; Skate It: SKATE_IT_DATA): the pictures, every marker's texture and seven known places of each city.
#include "old_city_maps.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/rx2_ui_textures.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <set>

using namespace skate3;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    if (!ok) ++failures, std::cerr << "FAIL: " << what << '\n';
}
using Item = assets::ChallengeMapModel::Item;
using MapView = assets::ChallengeMapModel::MapView;
std::array<float, 16> at(float x, float z) { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 0, z, 1}; }
bool on(const MapView& view, float u, float v, float within = .5f) { // the marker is at this point of the 512 x 512 picture
    return view.offset && std::abs((*view.offset)[0] + 217.5f - u) <= within && std::abs((*view.offset)[1] + 238.54f - v) <= within;
}
std::string where(const MapView& view) {
    return view.offset ? view.texture + " " + std::to_string((*view.offset)[0] + 217.5f) + ", " + std::to_string((*view.offset)[1] + 238.54f) : view.texture + " no marker";
}
struct Known { const char* name; float x, z, u, v; };
void known_places(const old_city_maps::Host& host, std::string_view world, std::initializer_list<Known> places) {
    for (const auto& p : places) {
        const auto spot = at(p.x, p.z);
        const auto view = host.map_view(std::string(world), &spot);
        check(on(view, p.u, p.v), std::string(world) + " " + p.name + ": " + where(view));
    }
}
const Item* row_of(const std::vector<Item>& items, std::string_view id) {
    for (const auto& item : items) {
        if (item.mission_id == id) return &item;
        if (const auto* found = row_of(item.children, id)) return found;
    }
    return nullptr;
}
const Item* row_of(const assets::ChallengeMapModel& model, std::string_view id) {
    for (const auto& tab : model.listings) if (const auto* found = row_of(tab.items, id)) return found;
    return nullptr;
}
} // namespace

int main() try {
    using Host = old_city_maps::Host;
    const std::string skate1(assets::kSkate1WorldStem), skate2(assets::kSkate2WorldStem);
    missions::Catalog catalog;
    catalog.format_version = 21;
    catalog.career_start = {{"Actions.ActivateAction", "none"}};
    auto& mission = catalog.missions.emplace_back(); // (a host needs one)
    mission.id = mission.title = "a_challenge"; mission.district = "DIST_University";
    mission.start.emplace();
    Host host(std::move(catalog), {}, "", "DIST_University", true, true);

    // ---- a marker's place, with made-up maps
    // (a set round (5000, 0), its door in the city at (100, 50))
    host.add_old_map("Old_City", {"old\\city", {.1f, 256.f, .1f, 256.f}, {{5000.f, 0.f, 100.f, 50.f}}});
    const auto view = [&](const std::string& world, float x, float z) { const auto spot = at(x, z); return host.map_view(world, &spot); };
    check(on(view("old_city", 1000.f, -1000.f), 356.f, 156.f) && view("OLD_CITY", 0.f, 0.f).texture == "old\\city", "a place on its city's map, the world in any case");
    check(on(view("old_city", 5100.f, 100.f), 266.f, 261.f), "an indoor place: at its door in the city");
    check(!view("old_city", 9000.f, 0.f).offset && view("old_city", 9000.f, 0.f).texture == "old\\city", "a place off the map without a door: the map, no marker");
    check(!host.map_view("old_city", nullptr).offset && host.map_view("old_city", nullptr).texture == "old\\city", "a world without a place: the map, no marker");
    check(view("DIST_University", 0.f, 0.f).texture.empty() && !host.old_city("DIST_University"), "another world is not an old city");

    // ---- Skate 1's transform (its places as BAM.loc has them): the picture's points, read off the drawn landmarks
    host.add_old_map(skate1, {"skate1\\mainmap", assets::kSkate1MapPlace, {}});
    known_places(host, skate1, {{"Library", 106, 720, 233.4f, 421.3f}, {"Cathedral", 1266, 520, 390.f, 394.3f}, {"Mega Park", -140, -972, 200.2f, 192.9f},
                                {"PJ Mansion", -1124, -1792, 67.3f, 82.2f}, {"Zen", 72, 271, 228.8f, 360.7f}, {"DIY Skate Park", 1401, 1203, 408.2f, 486.5f}, {"School", -87, -1644, 207.3f, 102.1f}});
    host.add_old_map(skate2, {"skate2\\map512", {.1f, 256.f, .1f, 256.f}, {}});
    check(old_city_maps::skate1_icon("Subway Stations", "suburbs_subway1003_spawn") == "skate1:mini_icon_trainstation" &&
              old_city_maps::skate1_icon("Skate Shops", "old_town_punkshop_spawn") == "skate1:mini_icon_shop_thrash" &&
              old_city_maps::skate1_icon("Skate Shops", "financial_skateshop1001_spawn") == "skate1:mini_icon_shop_smag",
          "Skate 1's stations and shops have their own markers");

    // ---- the Challenge Map's rows
    missions::MapDistrict old2, old1, retail;
    old2.world = skate2; old2.title = "New San Van";
    missions::MapLocation spot;
    spot.id = "fe:skate2_a"; spot.title = "A"; spot.transform = at(100.f, 0.f); spot.section = "Landmarks"; spot.map_icon = "skate2:mini_landmark";
    old2.locations.push_back(spot);
    spot.id = "fe:skate2_title"; spot.title = "Title"; spot.transform = at(-9000.f, 0.f); spot.map_icon.clear();
    old2.locations.push_back(spot);
    old1.world = skate1; old1.title = "San Van";
    spot.id = "fe:skate1_b"; spot.title = "B"; spot.transform = at(106.f, 720.f); spot.section = "Spots"; spot.map_icon = old_city_maps::skate1_icon("Spots", "z_library");
    old1.locations.push_back(spot);
    retail.world = "DIST_University"; retail.title = "University";
    spot.id = "fe:univ"; spot.title = "U"; spot.section.clear(); spot.map_icon.clear();
    retail.locations.push_back(spot);
    for (const auto& d : {retail, old2, old1}) host.add_map_district(d);
    assets::ChallengeMapModel model;
    host.populate_map(model);
    const auto *a = row_of(model, "fe:skate2_a"), *title = row_of(model, "fe:skate2_title"), *b = row_of(model, "fe:skate1_b"), *u = row_of(model, "fe:univ");
    check(a && a->map.texture == "skate2\\map512" && on(a->map, 266.f, 256.f) && a->map_icon == "skate2:mini_landmark", "a teleport of Skate 2's: its map, place and marker");
    check(title && title->map.texture == "skate2\\map512" && !title->map.offset && title->map_icon == "teleport", "Skate 2's title screen: its map without a marker");
    check(b && b->map.texture == "skate1\\mainmap" && on(b->map, 233.4f, 421.3f) && b->map_icon == "skate1:mini_icon_waypoint", "a spot of Skate 1's");
    check(u && u->map.texture.empty() && u->map_icon == "teleport", "Skate 3's rows are as they were");
    const Item *new_san_van = nullptr, *university = nullptr;
    for (const auto& tab : model.listings) for (const auto& item : tab.items) {
        if (item.text == u"New San Van") new_san_van = &item;
        if (item.text == u"University") university = &item;
        if (&item == &tab.items.front() && item.header && item.text == u"Spots") check(item.map.texture == "skate1\\mainmap", "Skate 1's tab opens on its map");
    }
    check(new_san_van && new_san_van->map.texture == "skate2\\map512" && !new_san_van->map.offset, "Skate 2's tab opens on its map");
    check(university && university->map.texture.empty(), "a district of Skate 3's keeps the city map");

    // ---- the icons drawn: a category of an old city shows its places', Skate 3's none; a list only those of the map that is up
    if (new_san_van && university && a && b && u) {
        assets::ChallengeMapModel shown;
        const assets::AptTextureBinding any{1, 32, 32};
        std::vector<std::string> asked;
        const assets::ChallengeMapScreen screen(std::make_shared<assets::AptMovieContext>(), shown, nullptr,
            [&](std::string_view name) -> const assets::AptTextureBinding* { asked.emplace_back(name); return &any; });
        const auto icons = [&](std::vector<Item> items, int selected) {
            shown.items = std::move(items); shown.selected = selected; asked.clear();
            return screen.map_icons(789.5f, 359.04f);
        };
        const auto city = icons({*new_san_van, *university}, 0);
        check(city.size() == 1 && asked == std::vector<std::string>{"map_icon:skate2:mini_landmark"} && std::abs(city[0].x - 838.f) < .01f && std::abs(city[0].y - 376.5f) < .01f,
              "New San Van highlighted: its places' icons (572 + 266, 120.5 + 256)");
        check(icons({*new_san_van, *university}, 1).empty(), "a district of Skate 3's highlighted: no icons");
        check(icons({*a, *b}, 0).size() == 1 && asked[0] == "map_icon:skate2:mini_landmark" && icons({*a, *b}, 1).size() == 1 && asked[0] == "map_icon:skate1:mini_icon_waypoint",
              "a list of both cities: the icons of the highlighted row's map");
    }

    // ---- a world of a Skate 2 pack, with made-up records: its own map, whichever of its locations has it
    {
        const std::vector<missions::Skate2MapRecord> records{{"BAM", "city", {100, -100, 100, -100, 512, 512}}, // (`default`)
            {"Invalid World", "blank", {1, 1, 1, 1, 1, 1}},                                                    // (`dlc_default`)
            {"DLC_Invented", "blank", {1, 1, 1, 1, 1, 1}}, {"DLC_Invented", "City", {100, -100, 100, -100, 512, 512}}, {"DLC_Invented", "", {9, 0, 9, 0, 9, 9}},
            {"DLC_Invented", "Invented_512", {3000, 1000, 500, -500, 512, 512}},
            {"DLC_Without", "blank", {1, 1, 1, 1, 1, 1}}, {"DLC_Of_The_City", "city", {100, -100, 100, -100, 512, 512}}};
        for (const char* name : {"DLC_Invented", "dlc_invented", "DLC_INVENTED"}) {
            const auto map = missions::skate2_map(records, name);
            check(map && map->picture == "Invented_512", std::string(name) + ": the picture of its own");
            if (!map) continue;
            host.add_old_map(name, {"skate2\\" + map->picture, map->place, {}});
            check(on(view("Dlc_Invented", 2500.f, -250.f), 384.f, 128.f) && on(view("Dlc_Invented", 2000.f, 0.f), 256.f, 256.f), std::string(name) + ": its places by its own numbers: " + where(view("Dlc_Invented", 2500.f, -250.f)));
        }
        check(!missions::skate2_map(records, "DLC_Without"), "a world whose locations have dlc_default's numbers: no map");
        check(!missions::skate2_map(records, "DLC_Of_The_City"), "a world whose locations have only San Vanelona's: no map, not the city's");
        check(!missions::skate2_map(records, "DLC_Unknown") && !missions::skate2_map({}, "DLC_Invented"), "no record: no map");
        const auto city = missions::skate2_map(records, "bam");
        check(city && city->picture == "city", "San Vanelona's is default's");
        const std::vector<missions::Skate2MapRecord> pack{records.front(), {"DLC_School", "school", {100, -100, 100, -100, 512, 512}}};
        const auto school = missions::skate2_map(pack, "dlc_school");
        check(school && school->picture == "school" && school->place[0] == 1.0435f, "a pack's world that was measured: its own picture, the measured place");
    }
    { // a picture that is not there: the city map stays, without markers (on a movie of one empty frame)
        auto asset = std::make_shared<assets::AptAsset>();
        asset->characters.emplace_back(assets::AptCharacter{}).value().kind = assets::AptCharacter::Kind::animation;
        asset->characters[0]->frames.resize(1);
        auto movie = std::make_shared<assets::AptMovieContext>();
        movie->asset = asset;
        movie->geometry = std::make_shared<assets::AptGeometry>();
        for (const bool there : {true, false}) {
            assets::ChallengeMapModel shown;
            const assets::AptTextureBinding any{1, 512, 512};
            assets::ChallengeMapScreen screen(movie, shown, nullptr, [&](std::string_view name) { return there || !name.ends_with("Invented_512") ? &any : nullptr; });
            Item row;
            row.mission_id = "place"; row.text = u"Place"; row.map = view("DLC_Invented", 2500.f, -250.f); row.map_icon = "teleport";
            shown.items = {row}; shown.selected = 0;
            screen.open();
            const bool told = std::find(screen.events().begin(), screen.events().end(), "ScreenManager.SetScreenState 34") != screen.events().end();
            check(shown.map_texture == (there ? "skate2\\Invented_512" : "") && told == there && screen.map_icons(789.5f, 359.04f).size() == (there ? 1u : 0u),
                  there ? "a pack's picture is shown with its marker" : "a picture that is not there: the city map without markers");
        }
    }

    // ---- the online map's rows
    host.add_old_place("skate2_race", {skate2, at(100.f, 0.f), "skate2:mini_deathrace"});
    host.add_old_place("skate2_freeskate_x", {skate2, at(200.f, 0.f), "skate2:mini_demo"});
    host.add_old_place("skate2_pack_spot", {"DLC_Invented", at(2500.f, -250.f), "skate2:mini_skate"}); // (the made-up pack's world above)
    host.add_old_place("skate2_freeskate_pack", {"DLC_Invented", at(2000.f, 0.f), "skate2:mini_demo"});
    host.add_old_place("skate1_spot", {skate1, at(106.f, 720.f), "skate1:mini_icon_spot"});
    host.add_old_place("skate1_free_z_zen", {skate1, at(72.f, 271.f), "skate1:mini_icon_waypoint"});
    Host::OnlineMap online, team;
    online.connected = online.skate2_available = true;
    online.types = {{"spot", "SPOT", "", {}, 0}, {"race", "RACE", "", {}, 6}};
    online.skate2 = {{"race", "Race", "SoHo", 6, ""}, {"freeskate_x", "X", "SoHo", 8, ""}, {"unknown", "Unknown", "SoHo", 6, ""},
                     {"pack_spot", "Pack Spot", "Invented", 0, "DLC_Invented"}, {"freeskate_pack", "Pack Free", "Invented", 8, "DLC_Invented"}};
    online.packs = {{"cc_x", "Pack", "Pack", 0, 2, false, "sanvanelona", {100.f, 0.f, 0.f}}};
    online.skate1 = {{"skate1_spot", "Spot", 0}};
    online.skate1_free = {{"skate1_free_z_zen", "Zen"}};
    online.whole = {{"whole_sanvanelona", skate2, "All of New San Van"}, {"whole_university", "DIST_University", "All of University"}, {"whole_invented", "DLC_Invented", "All of Invented"}};
    online.sessions = {{"join:1", "one", "", "freeskate_x", "sanvanelona"}, {"join:2", "two", "", "skate1_spot", "sanvanelonaskate1"}, {"join:3", "three", "", "whole_sanvanelona", "sanvanelona"},
                       {"join:4", "four", "", "freeskate_x", "university"}, {"join:5", "five", "", "race~team", "sanvanelona"}, {"join:6", "six", "", "cc_x", "sanvanelona"},
                       {"join:7", "seven", "", "cc_not_here", "sanvanelona"}, {"join:8", "eight", "", "pack_spot", "dlc_invented"}};
    team.types = {{"spot~team", "SPOT", "", {}, 0}};
    team.skate1 = {{"skate1_spot~team", "Spot", 0}};
    host.populate_online_map(model, online, team);
    const auto online_row = [&](const char* id, const char* texture, bool marker, const char* icon) {
        const auto* row = row_of(model, std::string("online:") + id);
        check(row && row->map.texture == texture && row->map.offset.has_value() == marker && (!marker || row->map_icon == icon), std::string("online ") + id + ": " + (row ? where(row->map) + " " + row->map_icon : "no row"));
    };
    online_row("race", "skate2\\map512", true, "skate2:mini_deathrace");
    online_row("free:freeskate_x", "skate2\\map512", true, "skate2:mini_demo");
    online_row("unknown", "skate2\\map512", false, "");
    online_row("skate1_spot", "skate1\\mainmap", true, "skate1:mini_icon_spot");
    online_row("skate1_spot~team", "skate1\\mainmap", true, "skate1:mini_icon_spot");
    online_row("free:skate1_free_z_zen", "skate1\\mainmap", true, "skate1:mini_icon_waypoint");
    online_row("free:whole_sanvanelona", "skate2\\map512", false, "");
    online_row("quick:race", "", false, "");
    online_row("join:1", "skate2\\map512", true, "skate2:mini_demo");
    online_row("join:2", "skate1\\mainmap", true, "skate1:mini_icon_spot");
    online_row("join:3", "skate2\\map512", false, "");
    online_row("join:4", "", false, ""); // (a name both games have: the session's world decides)
    online_row("join:5", "skate2\\map512", true, "skate2:mini_deathrace");
    online_row("join:6", "skate2\\map512", true, ""); // (a challenge pack's game: the cursor alone)
    online_row("join:7", "skate2\\map512", false, ""); // (one of a pack this game does not have)
    online_row("cc_x", "skate2\\map512", true, "");
    // a Skate 2 pack's world: its own map, each place's marker
    online_row("pack_spot", "skate2\\Invented_512", true, "skate2:mini_skate");
    online_row("free:freeskate_pack", "skate2\\Invented_512", true, "skate2:mini_demo");
    online_row("free:whole_invented", "skate2\\Invented_512", false, "");
    online_row("join:8", "skate2\\Invented_512", true, "skate2:mini_skate");
    if (const auto* row = row_of(model, "online:pack_spot")) check(on(row->map, 384.f, 128.f), "a pack world's row: its place on that map: " + where(row->map));
    std::size_t categories = 0;
    for (const auto& tab : model.listings) for (const auto& item : tab.items) if (item.text == u"New San Van" || item.text == u"San Van" || item.text == u"Invented") ++categories, check(!item.map.texture.empty(), "an old city's free skates open on its map");
    check(categories == 3, "both cities and the pack's world have free skates");
    host.online_game_filter = 1; // the Game filter: the options over one old game's places are on its map as well, no marker
    host.populate_online_map(model, online, team);
    for (const char* id : {"solo", "filter", "quick:spot", "quick:spot~team"}) online_row(id, "skate1\\mainmap", false, "");
    host.online_game_filter = 2;
    host.populate_online_map(model, online, team);
    for (const char* id : {"solo", "quick:race"}) online_row(id, "skate2\\map512", false, "");
    host.online_game_filter = 0;

    { // ---- Skate It's pictures, with a made-up movie: a card with one cut-out, under a paper and a strip that are left out
        using assets::AptCharacter, assets::AptControl;
        const auto put = [](std::int32_t depth, std::uint32_t id, assets::AptMatrix at, const char* name = nullptr) {
            AptControl c;
            c.kind = AptControl::Kind::place;
            c.placement.flags = 2 | 4, c.placement.depth = depth, c.placement.character_id = id, c.placement.matrix = at;
            if (name) c.placement.name = name;
            return c;
        };
        const auto label = [](const char* text) { AptControl c; c.kind = AptControl::Kind::label; c.label = text; return c; };
        const auto clip = [](assets::AptAsset& movie, std::uint32_t id, std::vector<assets::AptFrame> frames) { auto& c = movie.characters[id].emplace(); c.kind = AptCharacter::Kind::sprite; c.frames = std::move(frames); };
        const auto painted = [](std::uint32_t w, std::uint32_t h, std::array<std::uint8_t, 3> colour, std::uint32_t clear) { // the first `clear` columns are transparent
            assets::SkateTexture t;
            t.width = w, t.height = h;
            for (std::uint32_t k = 0; k < w * h; ++k) t.rgba.insert(t.rgba.end(), {colour[0], colour[1], colour[2], static_cast<std::uint8_t>(k % w < clear ? 0 : 255)});
            return t;
        };
        const std::map<std::int32_t, assets::SkateTexture> textures{{1, painted(200, 100, {200, 0, 0}, 0)}, {2, painted(20, 20, {0, 200, 0}, 10)}, {3, painted(40, 40, {0, 0, 200}, 0)}};
        const auto texture = [&](std::int32_t id) { const auto it = textures.find(id); return it == textures.end() ? nullptr : &it->second; };
        assets::AptGeometry shapes;
        assets::AptAsset movie;
        movie.characters.resize(143);
        for (const auto& [id, number, w, h] : {std::tuple{35, 1, 200.f, 100.f}, std::tuple{50, 2, 20.f, 20.f}, std::tuple{51, 3, 400.f, 400.f}, std::tuple{52, 9, 20.f, 20.f}}) {
            movie.characters[static_cast<std::size_t>(id)].emplace().kind = AptCharacter::Kind::shape;
            assets::AptGeometryElement e;
            e.kind = assets::AptGeometryElement::Kind::texture_clamped, e.texture_id = number;
            e.positions = {{0.f, 0.f}, {w, 0.f}, {w, h}, {0.f, 0.f}, {w, h}, {0.f, h}};
            shapes.shapes.push_back({id, {e}});
        }
        clip(movie, 36, {{{put(1, 35, {})}}});
        clip(movie, 60, {{{put(1, 61, {}), put(5, 51, {})}}});
        clip(movie, 61, {{{put(1, 50, {})}}});
        clip(movie, 62, {{{put(1, 62, {}), put(2, 9999, {})}}}); // holds itself, and nothing
        clip(movie, 63, {{{put(1, 52, {})}}});                    // a picture that is not there
        clip(movie, 142, {{{put(1, 16, {}), put(2, 51, {}), put(3, 36, {1.f, 0.f, 0.f, 1.f, 10.f, 24.f}), put(4, 60, {}, "mcControlView0")}},
                          {{label("main"), put(4, 60, {1.f, 0.f, 0.f, 1.f, 50.f, 20.f}, "mcControlView0"), put(6, 62, {}, "mcControlView1"), put(7, 63, {}, "mcControlView2"),
                            put(8, 60, {0.f, 0.f, 0.f, 0.f, 5.f, 5.f}, "mcControlView3"), put(9, 7777, {}, "mcControlView4"), put(10, 60, {1.f, 0.f, 0.f, 1.f, 90.f, 60.f}, "mcControlView9")}}});
        const auto map = assets::compose_skate_it_map(movie, shapes, texture, false);
        check(map && map->picture.width == 512 && map->picture.height == 512 && map->picture.rgba.size() == 512u * 512 * 4, "a made-up view's picture");
        if (map) {
            const auto pixel = [&](float x, float y) { const auto* c = map->picture.rgba.data() + (static_cast<std::size_t>(y) * 512 + static_cast<std::size_t>(x)) * 4; return std::array<int, 4>{c[0], c[1], c[2], c[3]}; };
            check(map->middles.size() == 2 && map->middles.contains(0) && map->middles.contains(9), "only a cut-out that is seen has a middle: " + std::to_string(map->middles.size()));
            // the card is seen from (10.5, 24.5) to (209.5, 123.5), the right half of the cut-out round (65, 30): 512 / 199 from the middle
            const auto at = map->middles.contains(0) ? map->middles.at(0) : std::array{0.f, 0.f};
            check(std::abs(at[0] - 140.2f) < .2f && std::abs(at[1] - 147.9f) < .2f, "the middle of what is seen of it: " + std::to_string(at[0]) + ", " + std::to_string(at[1]));
            check(pixel(at[0], at[1]) == std::array{0, 200, 0, 255} && pixel(at[0] - 26.f, at[1]) == std::array{200, 0, 0, 255} && pixel(256.f, 256.f) == std::array{200, 0, 0, 255} && pixel(5.f, 5.f) == std::array{0, 0, 0, 255},
                  "the cut-out on the card, the card through its clear half, black around");
        }
        check(!assets::compose_skate_it_map(movie, shapes, texture, true), "a movie without the world view: no map");
        check(!assets::compose_skate_it_map(movie, shapes, [](std::int32_t) { return static_cast<const assets::SkateTexture*>(nullptr); }, false), "no picture at all: no map");
        movie.characters[142]->frames[1].controls.erase(movie.characters[142]->frames[1].controls.begin());
        check(!assets::compose_skate_it_map(movie, shapes, texture, false) && !assets::compose_skate_it_map({}, {}, texture, false), "no resting frame, or no movie: no map");
        check(!assets::read_skate_it_map("no such folder", false), "no Skate It: no map");
    }
    { // ---- its rows: the level's own point wherever it is, the cursor alone, on every map
        old_city_maps::add_skate_it(host);
        const auto paris = [&](const MapView& v) { return v.texture == "skateit\\world" && on(v, 59.5f, 163.6f); };
        check(paris(view("DIST_Sk8it_Paris", -7000.f, 123.f)) && paris(host.map_view("dist_sk8it_paris", nullptr)) && paris(host.map_view("sk8it_paris", nullptr)), "a level of Skate It's: one point, with a place and without");
        check(host.map_view("Skate It", nullptr).texture == "skateit\\city" && !host.map_view("Skate It", nullptr).offset, "the list Skate It: the postcard, no marker");
        check(paris(host.party_place("cc_skateit_paris_x", "DIST_Sk8it_Paris", "1,2,3").map) && paris(host.party_place("cc_skateit_paris_x", "DIST_Sk8it_Paris", "").map), "a score attack in Party Play");
        missions::MapDistrict level;
        level.world = "DIST_Sk8it_Paris", level.title = "Paris", level.group = "Skate It";
        missions::MapLocation start;
        start.id = "fe:skateit_sk8it_paris", start.title = "Paris", start.transform = at(5.f, 6.f);
        level.locations.push_back(start);
        host.add_map_district(level);
        host.populate_map(model);
        const auto* row = row_of(model, "fe:skateit_sk8it_paris");
        check(row && paris(row->map) && row->map_icon.empty(), "its row on the Challenge Map: the cursor on it, no icon");
        Host::OnlineMap map;
        map.connected = true;
        map.types = {{"spot", "SPOT", "", {}, 0}};
        map.skate_it_free = {{"skateit_free_sk8it_paris", "Paris", "sk8it_paris"}};
        map.packs = {{"cc_skateit_paris_x", "X", "Skate It: Best Trick", 0, 3, false, "sk8it_paris"}};
        map.sessions = {{"join:1", "one", "", "skateit_free_sk8it_paris", "sk8it_paris"}, {"join:2", "two", "", "cc_skateit_paris_x", "sk8it_paris"}};
        host.populate_online_map(model, map);
        for (const char* id : {"online:free:skateit_free_sk8it_paris", "online:cc_skateit_paris_x", "online:join:1", "online:join:2"}) {
            const auto* found = row_of(model, id);
            check(found && paris(found->map) && found->map_icon.empty(), std::string(id) + ": " + (found ? where(found->map) + " " + found->map_icon : "no row"));
        }
        for (const auto& tab : model.listings) for (const auto& item : tab.items) if (item.text == u"Skate It") check(item.map.texture == "skateit\\city" && !item.map.offset, "its free skates open on the postcard");
    }

    // ---- the player's own games
    const auto sheet = [](std::span<const std::uint8_t> bytes) { // as PauseMenuHost::old_map_icon names them
        std::set<std::string> names;
        for (const auto& t : assets::decode_rx2_ui_textures(bytes, "minimap")) if (t.width == 32 && t.height == 32) {
            auto id = t.name.substr(t.name.find_last_of("/\\") + 1);
            for (auto& c : id) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            names.insert(id.substr(0, id.find('.')));
        }
        return names;
    };
    std::set<std::string> icons_used;
    const auto pictures = [&](const std::string& icon) { icons_used.insert(icon); };
    if (const auto data = assets::find_skate2_data(); data && assets::skate2_world_available()) {
        const auto db = std::make_shared<missions::Skate2Database>(*data / "db" / "db.big");
        assets::WorldArchive world(assets::skate2_world_location(*data));
        const auto locations = assets::read_skate2_locations(world);
        old_city_maps::add_skate2(host, db, locations);
        known_places(host, skate2, {{"Library", 106, 720, 171.2f, 377.4f}, {"Matrix", 457, 640, 223.9f, 365.4f}, {"City Hall", 1365, 233, 360.1f, 304.3f}, {"Cougar Mountain", 996, -1463, 304.7f, 49.9f},
                                    {"Slappy's", 1682, -535, 407.6f, 189.1f}, {"Stadium", 429, 1245, 219.7f, 456.1f}, {"SoHo", 685, -344, 258.1f, 217.8f}});
        // (the Indoors rows of the Locations tab; the apartment is a room above the Matrix, on the map itself)
        const std::pair<const char*, std::array<float, 2>> indoors[]{{"c_3b_02_teleport_stadium_out", {220.f, 457.5f}}, {"m_08_01_teleport_trainingfacility_out", {342.9f, 407.1f}}, {"teleport_dyrdek_apartment", {223.9f, 349.6f}}};
        for (const auto& door : missions::skate2_doors(*db))
            for (const auto& [id, point] : indoors)
                if (door.id == id) {
                    const auto* inside = assets::find_skate2_location(locations, door.exits[0].locator);
                    check(inside != nullptr, std::string(id) + ": where it leads");
                    if (!inside) continue;
                    const auto shown = host.map_view(skate2, &inside->transform);
                    std::cout << "indoors " << id << " (" << inside->transform[12] << ", " << inside->transform[14] << "): " << where(shown) << '\n';
                    check(on(shown, point[0], point[1], 1.f), std::string("Skate 2's ") + id + ": " + where(shown));
                }
        for (const auto& group : missions::skate2_teleport_groups(*db)) {
            check(!group.icon.empty(), group.title_id + ": its marker");
            pictures(old_city_maps::skate2_icon(group.icon));
            for (const auto& place : group.places)
                if (const auto* l = assets::find_skate2_location(locations, place.locator)) {
                    const auto shown = host.map_view(skate2, &l->transform);
                    std::cout << "teleport " << place.name << " (" << l->transform[12] << ", " << l->transform[14] << "): " << where(shown) << " " << group.icon << '\n';
                    check(shown.offset.has_value(), place.name + " is on Skate 2's map");
                }
        }
        old_city_maps::add_places(host, db);
        check(host.old_place_view("skate2_freeskate_soho", skate2).second == "skate2:mini_demo", "an online place has its own challenge's marker");
        std::size_t off = 0, all = 0;
        for (const auto& p : skate2_places::catalog(db).places) {
            if (!host.old_city(p.world)) continue; // a DLC world without a map
            const auto [shown, icon] = host.old_place_view("skate2_" + p.name, p.world);
            pictures(icon);
            ++all;
            if (!shown.offset) ++off, std::cout << "no marker: " << p.name << " (" << p.world << " " << p.transform[12] << ", " << p.transform[14] << ")\n";
        }
        std::cout << "Skate 2's online places: " << all << ", without a marker " << off << '\n';
        check(all > 100 && !off, "every online place of Skate 2's has a marker");
        const assets::BigArchive screens(*data / "fe" / "screens.big");
        const auto read = [&](const std::string& path) { const auto* e = screens.find("data/fe/source/images/" + path + ".rx2"); return e ? screens.read(*e) : std::vector<std::uint8_t>{}; };
        const auto map = assets::decode_rx2_ui_textures(read("map/map512"), "map512");
        check(!map.empty() && map[0].width == 512 && map[0].height == 512, "Skate 2's map picture");
        const auto names = sheet(read("icons/minimap"));
        for (const auto& icon : icons_used) check(names.contains(icon.substr(7)), "Skate 2's marker " + icon);
        if (!assets::find_skate2_dlc_world("DLC_MaloofMoneyCup")) std::cout << "SKIPPED no Maloof Money Cup pack of Skate 2's (SKATE2_DLC): its picture, transform and places\n";
        if (!assets::find_skate2_dlc_world("DLC_Rob_Fantasy_Plaza")) std::cout << "SKIPPED no Fantasy Plaza pack of Skate 2's: that Skate 3's leftover world of its name does not answer for it\n";
        for (const auto& w : assets::skate2_dlc_worlds()) {
            std::cout << "DLC world " << w.stream << ": " << (host.old_city(w.stream) ? host.map_view(w.stream, nullptr).texture : "no map of its own") << '\n';
            const auto somewhere = at(0.f, 0.f);
            if (!host.old_city(w.stream)) check(host.map_view(w.stream, &somewhere).texture.empty() && !host.map_view(w.stream, &somewhere).offset, w.stream + ": Skate 3's city map without a marker");
            // the free skate of each of the others, where it is on the drawn map (its place is the pack's own)
            const std::tuple<const char*, float, float> free_skates[]{{"DLC_School", 253.8f, 138.1f}, {"DLC_Parkade", 291.8f, 243.9f}, {"DLC_Community_Center", 292.9f, 207.3f}, {"DLC_Rob_Fantasy_Plaza", 247.4f, 207.3f}};
            for (const auto& [stream, across, down] : free_skates) {
                if (w.stream != stream) continue;
                const auto& places = skate2_places::catalog(db).places;
                const auto it = std::find_if(places.begin(), places.end(), [&](const auto& place) { return place.world == w.stream && place.net_type == 8; });
                check(it != places.end(), w.stream + ": its free skate");
                if (it != places.end()) check(on(host.map_view(w.stream, &it->transform), across, down), w.stream + "'s free skate: " + where(host.map_view(w.stream, &it->transform)));
            }
            if (w.stream != "DLC_MaloofMoneyCup") continue;
            known_places(host, w.stream, {{"the ramp's end", -2568, 2361, 264.f, 416.6f}, {"the origin", -2570, 2265, 260.7f, 257.9f}});
            const assets::BigArchive pack(w.pack);
            const auto* e = pack.find("data/fe/source/images/map/dlc_maloof_512.rx2");
            check(e && host.map_view(w.stream, nullptr).texture == "skate2\\dlc_maloof_512" && assets::decode_rx2_ui_textures(pack.read(*e), "maloof")[0].width == 512, "the Maloof Money Cup's map picture");
        }
    } else std::cout << "SKIPPED no Skate 2 data (SKATE2_DATA): its pictures, markers and places\n";
    if (const auto data = assets::find_skate1_data()) {
        const auto locations = assets::read_skate1_locations(*data);
        old_city_maps::add_skate1(host, locations);
        icons_used.clear();
        for (const auto& group : assets::skate1_teleport_groups(locations))
            for (const auto& place : group.places) {
                const auto* l = assets::find_skate2_location(locations, place.locator);
                const auto icon = old_city_maps::skate1_icon(group.title, place.name);
                const auto shown = host.map_view(skate1, l ? &l->transform : nullptr);
                pictures(icon);
                std::cout << "teleport " << place.name << " (" << (l ? l->transform[12] : 0.f) << ", " << (l ? l->transform[14] : 0.f) << "): " << where(shown) << " " << icon << '\n';
                check(shown.offset.has_value(), place.name + " is on Skate 1's map");
                if (place.name == "z_planb") check(on(shown, 362.f, 443.f, 1.f), "Plan B at its door: " + where(shown));
                if (place.name == "z_xgames") check(on(shown, 281.f, 476.f, 1.f), "X Games at its door: " + where(shown));
            }
        old_city_maps::add_places(host, nullptr);
        std::size_t games = 0;
        for (const auto& battle : party_play::skate1::battles()) {
            if (!party_play::skate1::available(battle)) continue;
            const auto [shown, icon] = host.old_place_view("skate1_" + battle.id, skate1);
            pictures(icon);
            ++games;
            check(icon == (battle.skate ? "skate1:mini_icon_chal_skate_nopath" : "skate1:mini_icon_spot"), "Skate 1's " + battle.id + ": its marker " + icon);
            check(shown.offset.has_value(), "Skate 1's " + battle.id + " is on its map");
        }
        check(games > 0, "Skate 1's own games");
        const auto map = assets::read_skate1_map(*data);
        check(map && map->width == 1024 && map->height == 1024, "Skate 1's map picture");
        const assets::BigArchive boot(*data / "big" / "miscboot.big");
        const auto* e = boot.find("data/maps/minimap.rx2");
        check(e != nullptr, "Skate 1's markers");
        const auto names = e ? sheet(boot.read(*e)) : std::set<std::string>{};
        for (const auto& icon : icons_used) check(names.contains(icon.substr(7)), "Skate 1's marker " + icon);
    } else std::cout << "SKIPPED no Skate 1 data (SKATE1_DATA): its picture, markers and places\n";

    if (const auto data = assets::find_skate_it_data()) {
        // the middles of the cut-outs / stickers, measured outside this code on the menu's pictures drawn by another program
        const std::set<std::string_view> world{"DIST_Sk8it_Barcelona", "DIST_sk8it_London", "DIST_Sk8it_Paris", "DIST_Sk8it_Rio", "DIST_Sk8it_Xgames", "DIST_Sk8it_Shanghai"};
        const std::map<std::string_view, std::array<float, 2>> known{
            {"DIST_Sk8it_Commcenter", {375.7f, 216.4f}}, {"DIST_Sk8it_DIY", {141.8f, 298.6f}}, {"DIST_Sk8it_Library", {116.9f, 365.4f}}, {"DIST_Sk8it_Matrix", {275.4f, 261.3f}},
            {"DIST_Sk8it_Megapark", {284.7f, 347.2f}}, {"DIST_Sk8it_PlanB", {84.3f, 241.9f}}, {"DIST_Sk8it_Schoolyard", {173.4f, 206.9f}}, {"DIST_Sk8it_Spillway", {412.3f, 300.9f}},
            {"DIST_Sk8it_Barcelona", {433.f, 351.2f}}, {"DIST_sk8it_London", {451.9f, 141.2f}}, {"DIST_Sk8it_Paris", {59.8f, 163.8f}}, {"DIST_Sk8it_Rio", {64.1f, 325.4f}},
            {"DIST_Sk8it_Xgames", {256.5f, 341.6f}}, {"DIST_Sk8it_Shanghai", {428.5f, 229.7f}}};
        for (const auto& w : assets::skate_it_world_table()) {
            const auto shown = host.map_view(std::string(w.stream), nullptr);
            std::cout << "Skate It " << w.stream << ": " << where(shown) << '\n';
            check(shown.texture == (world.contains(w.stream) ? "skateit\\world" : "skateit\\city") && on(shown, known.at(w.stream)[0], known.at(w.stream)[1], 1.f), std::string(w.stream) + ": " + where(shown));
            check(host.map_view(w.stem(), nullptr).offset == shown.offset, std::string(w.stream) + ": by its map's name");
        }
        for (const bool cities : {false, true}) {
            const auto began = std::chrono::steady_clock::now();
            const auto map = assets::read_skate_it_map(*data, cities);
            std::cout << "Skate It's " << (cities ? "world" : "city") << " picture: " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
            const std::span<const assets::SkateItMapPlace> places = cities ? std::span<const assets::SkateItMapPlace>(assets::kSkateItWorld) : assets::kSkateItCity;
            check(map && map->picture.width == 512 && map->picture.height == 512 && map->middles.size() == places.size() + (cities ? 1 : 0), "Skate It's picture and its cut-outs"); // (San Vanelona's sticker is no level)
            for (std::size_t n = 0; map && n < places.size(); ++n) {
                const auto at = map->middles.find(static_cast<int>(n));
                check(at != map->middles.end() && std::abs(at->second[0] - places[n].x) < .1f && std::abs(at->second[1] - places[n].y) < .1f, std::string(places[n].stream) + " is not on its cut-out");
            }
        }
        // which level a clip is: the menu script's kLevelIndexes (by the clip's number) in the numbered levels of startup.ini
        skate3::io::ifstream ini(*data / "startup.ini", std::ios::binary);
        const std::string levels(std::istreambuf_iterator<char>(ini), {});
        const auto numbered = [&](std::span<const assets::SkateItMapPlace> places, std::initializer_list<int> numbers) {
            for (std::size_t n = 0; n < places.size(); ++n) check(levels.find("// " + std::to_string(numbers.begin()[n]) + " = " + std::string(places[n].stream)) != std::string::npos, std::string(places[n].stream) + " is not the menu's level");
        };
        numbered(assets::kSkateItCity, {7, 8, 9, 11, 12, 14, 16, 17});
        numbered(assets::kSkateItWorld, {6, 10, 13, 20, 18, 19});
    } else std::cout << "SKIPPED no Skate It data (SKATE_IT_DATA): its pictures and the places on them\n";

    std::cout << (failures ? "old city maps: FAILED\n" : "old city maps ok\n");
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << '\n';
    return 1;
}
