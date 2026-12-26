// SPDX-License-Identifier: GPL-3.0-only
// ==== online ==== The online free skate locations (online_play.hpp `districts`) and their rows on the Online Challenge Map:
//   skate3_online_places_tests [<game data folder>]
// Skate School and Skate 1's San Van are in the list under keys of this port's own, the places shared with the Skate 2 port keep the
// retail keys (but Skate 3's freeskate_downtown_west, a San Vanelona name too, has one of this port's own). With the game data: Skate School's free skate is in the retail catalogue with a start in its own world. With the
// player's Skate 1 (env SKATE1_DATA): each of its free skate locations is offered, and has a title.
#include "online_boundary.hpp"
#include "online_play.hpp"
#include "skate1_party_play.hpp"
#include "../../viewer/examples/mission_host.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/challenge/retail_catalog.hpp"

#include <iostream>
#include <set>

namespace op = online_play;
using namespace skate3;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    if (!ok) ++failures, std::cerr << "FAIL: " << what << '\n';
}
} // namespace

int main(int argc, char** argv) try {
    std::set<std::uint64_t> keys;
    std::size_t places = 0, skate1 = 0;
    viewer::host::MissionHost::OnlineMap online;
    online.connected = true;
    op::each_location([&](const op::District& district, std::string_view name) {
        const auto key = op::free_skate_key(district, name, &assets::attrib_hash64);
        const bool own_map = district.map_stem == "skateschool" || district.map_stem == "sanvanelonaskate1";
        const bool own = own_map || name == district.whole // ==== whole-map free skates ==== this port's own places
                         || op::shares_san_vanelona_name(district, name);
        check(district.own_key == own_map, std::string(name) + ": only the places the Skate 2 port lacks have a key of this port's own");
        if (name == district.whole) {
            check(op::whole_district(name) == &district && op::whole_anchor(name) != std::string(name), std::string(name) + ": a whole map's place, its players at a place of the map");
            check(!op::free_skate_title(name).empty(), std::string(name) + ": its title");
        }
        check((key == assets::attrib_hash64(name)) == !own, std::string(name) + ": its key");
        check(keys.insert(key).second, std::string(name) + ": a key of its own");
        check(!op::world_of(district.map_stem).empty(), std::string(district.map_stem) + ": its world");
        ++places;
        if (name == district.whole) online.whole.push_back({std::string(name), op::world_of(district.map_stem), op::free_skate_title(name)});
        else if (name.starts_with(op::skate1_free_prefix)) {
            ++skate1;
            check(!op::free_skate_title(name).empty(), std::string(name) + ": its title");
        } else online.free_skate.push_back({std::string(name), op::world_of(district.map_stem)});
    });
    check(keys.contains(assets::attrib_hash64("skate3-native/freeskate_sksc_hub")), "Skate School is offered online");
    { // Skate 3's Downtown NorthWest and a San Vanelona place are both "freeskate_downtown_west": the Skate 3 one has a key of this
      // port's own, San Vanelona's is the Skate 2 port's (checked without the Skate 2 world too: each_location lists San Vanelona only
      // with it)
        const op::District* downtown = nullptr;
        const op::District* san_vanelona = nullptr;
        for (const op::District& district : op::districts) {
            if (district.map_stem == "downtown") downtown = &district;
            if (district.map_stem == "sanvanelona") san_vanelona = &district;
        }
        check(downtown && san_vanelona && op::shares_san_vanelona_name(*downtown, "freeskate_downtown_west") &&
                  op::free_skate_key(*downtown, "freeskate_downtown_west", &assets::attrib_hash64) == assets::attrib_hash64("skate3-native/freeskate_downtown_west") &&
                  op::free_skate_key(*san_vanelona, "freeskate_downtown_west", &assets::attrib_hash64) == assets::attrib_hash64("freeskate_downtown_west"),
              "Downtown NorthWest and San Vanelona's freeskate_downtown_west have keys of their own");
        check(downtown && op::free_skate_key(*downtown, "freeskate_downtown_central", &assets::attrib_hash64) == assets::attrib_hash64("freeskate_downtown_central"),
              "Downtown's other places keep the retail keys");
    }
    check(skate1 == op::skate1_free_skates().size(), "every Skate 1 free skate location is offered (" + std::to_string(skate1) + " of " + std::to_string(op::skate1_free_skates().size()) + ")");
    for (const auto& p : op::skate1_free_skates()) std::cout << "Skate 1: " << p.name << " = " << p.title << " (" << p.transform[12] << ", " << p.transform[13] << ", " << p.transform[14] << ")\n";
    online.skate1_free = {{"skate1_free_z_zen", "Zen"}, {"skate1_free_z_library", "Library"}};
    std::string stem(assets::kSkate1WorldStem);
    for (char& c : stem) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    check(op::world_of(stem) == assets::kSkate1WorldStem, "San Van's map is Skate 1's world");
    { // ==== custom map free skates ==== a custom map's whole-map free skate: listed after the others, a key of this port's own with
      // the map's gameplay hash (two copies of a map that differ meet apart), its map the .blend's stem (no world: travel finds the
      // .blend), its title the map's; gone once the maps are set again without it
        op::set_custom_free_skates({{"custom_free_exampleplaza", "Example Plaza", "exampleplaza", "/map=0123456789abcdef"},
                                    {"custom_free_other", "Other", "other", "/map=fedcba9876543210"}});
        std::vector<std::pair<std::string, std::uint64_t>> custom;
        op::each_location([&](const op::District& district, std::string_view name) {
            if (name.starts_with(op::custom_free_prefix)) custom.push_back({std::string(district.map_stem), op::free_skate_key(district, name, &assets::attrib_hash64)});
        });
        check(custom.size() == 2 && custom[0].first == "exampleplaza" && custom[1].first == "other", "each custom map's free skate is offered on its map");
        check(!custom.empty() && custom[0].second == assets::attrib_hash64("skate3-native/custom_free_exampleplaza/map=0123456789abcdef"), "a custom map free skate's key holds the map's hash");
        check(op::world_of("exampleplaza").empty(), "a custom map has no world (travel finds its .blend)");
        check(op::free_skate_title("custom_free_exampleplaza") == "Example Plaza", "a custom map free skate's title is the map's");
        op::set_custom_free_skates({});
        std::size_t left = 0;
        op::each_location([&](const op::District&, std::string_view name) { left += name.starts_with(op::custom_free_prefix); });
        check(left == 0 && !op::custom_free_skate("custom_free_exampleplaza"), "no custom map free skates once the maps are gone");
    }
    { // ==== skate it world ==== each Skate It level's one free skate: on its map, a key of this port's own, the level's title, its world
        op::set_skate_it_free_skates({{"skateit_free_sk8it_paris", "Paris", "sk8it_paris", {}}, {"skateit_free_sk8it_london", "London", "sk8it_london", {}}});
        std::vector<std::pair<std::string, std::uint64_t>> levels;
        op::each_location([&](const op::District& district, std::string_view name) {
            if (name.starts_with(op::skate_it_free_prefix)) levels.push_back({std::string(district.map_stem), op::free_skate_key(district, name, &assets::attrib_hash64)});
        });
        check(levels.size() == 2 && levels[0].first == "sk8it_paris" && levels[0].second == assets::attrib_hash64("skate3-native/skateit_free_sk8it_paris"),
              "each Skate It level is one free skate, on its map, a key of this port's own");
        check(op::free_skate_title("skateit_free_sk8it_london") == "London" && op::world_of("sk8it_paris") == "DIST_Sk8it_Paris" &&
                  op::world_of("sk8it_london") == "DIST_sk8it_London", "a Skate It free skate: the level's title, its world (travel finds the level)");
        op::set_skate_it_free_skates({});
    }
    { // ==== custom challenges online ==== a challenge pack's world no other online place has (a Skate 3 DLC park): travel finds it
        op::pack_worlds() = {{"agpark", "DIST_AGPark", "ID_DISTRICT_AGPARK"}};
        check(op::world_of("agpark") == "DIST_AGPark" && op::pack_world("agpark") && !op::pack_world("university"), "a pack's DLC park is a world online");
        op::pack_worlds().clear();
        check(op::world_of("agpark").empty(), "no pack world once the packs are gone");
    }
    { // ==== skate 3 dlc free skates ==== TU3's DLC worlds' free skate places: offered on their world's map, keys of this port's own, the
      // world's title, travel finds the world; two places of one world are one district
        op::set_skate3_dlc_free_skates({{"freeskate_dlc_maloof", "maloofmoneycup", "DIST_MaloofMoneyCup", "Maloof Money Cup"},
                                        {"freeskate_dlc_zenplaza_full", "zenplazapark_full", "DIST_ZenPlazaPark_Full", "Zen Plaza"},
                                        {"freeskate_dlc_zenplaza_more", "zenplazapark_full", "DIST_ZenPlazaPark_Full", "Zen Plaza"}});
        std::vector<std::pair<std::string, std::uint64_t>> dlc;
        op::each_location([&](const op::District& district, std::string_view name) {
            if (op::skate3_dlc_free_skate(name)) dlc.push_back({std::string(district.map_stem), op::free_skate_key(district, name, &assets::attrib_hash64)});
        });
        check(dlc.size() == 3 && dlc[0].first == "maloofmoneycup" && dlc[1].first == "zenplazapark_full" && dlc[2].first == "zenplazapark_full" && op::skate3_dlc_districts().size() == 2,
              "each Skate 3 DLC free skate is offered on its world's map");
        check(!dlc.empty() && dlc[0].second == assets::attrib_hash64("skate3-native/freeskate_dlc_maloof"), "a Skate 3 DLC free skate has a key of this port's own");
        check(op::world_of("maloofmoneycup") == "DIST_MaloofMoneyCup" && op::free_skate_title("freeskate_dlc_maloof") == "Maloof Money Cup", "a DLC world's travel and title");
        op::set_skate3_dlc_free_skates({});
        check(op::world_of("maloofmoneycup").empty() && !op::skate3_dlc_free_skate("freeskate_dlc_maloof"), "no Skate 3 DLC free skates once they are gone");
    }

    { // ==== Skate 1 S.K.A.T.E. ==== a Skate 1 game over the retail S.K.A.T.E. record: its own place, none of the retail one's left
        using V = missions::ChallengeValue;
        struct Retail final : missions::ChallengeDataProvider {
            std::optional<V> field(std::string_view name) const override {
                auto event = V::table().set("Type", V::number(5));
                event.set("Param1", V::string("skate_indu_02"));
                auto events = V::table();
                events.items.push_back(std::move(event));
                events.set("Count", V::number(1));
                if (name == "IntroPresentationEvents") return events;
                if (name == "VisualIndicators") {
                    auto marker = V::table().set("Locator", V::string("skate_indu_02_vi_01"));
                    marker.kind = V::Kind::Opaque;
                    marker.raw.resize(80);
                    auto markers = V::table();
                    markers.items.push_back(std::move(marker));
                    return markers;
                }
                if (name == "ScoringBoundary" || name == "TurnBasedStartVolume" || name == "ChallengeBoundary") return V::string("0123456789abcdef");
                if (name == "ABDListItemLimit") return V::number(5);
                return std::nullopt;
            }
        };
        assets::Skate1SpotBattle game;
        game.id = "mp_skate_test";
        game.skate = true;
        game.location_name = "PJ'S MANSION";
        game.flythrough = "OL_skate_test";
        game.time_limit = 12.f;
        game.attempt_locator = "turn";
        game.indicator_locators = {"arrow"};
        game.observer_locator = "wait";
        game.attempt = game.observer = assets::DistrictStart{{10.f, 2.f, 30.f}, 0.f, "turn", ""};
        game.scoring_boundaries = {{"spot", 0x11, assets::ArenaTriggerVolume{}, ""}, {"spot1", 0x12, assets::ArenaTriggerVolume{}, ""}};
        game.trigger_boundaries = {{"area", 0x13, std::nullopt, ""}}; // not on the disc, as the Library's
        namespace s1 = party_play::skate1;
        check(s1::available(game), "a Skate 1 S.K.A.T.E. game plays without its area box");
        const s1::SpotData data(std::make_shared<Retail>(), game);
        const auto text = [&](const char* f) { const auto v = data.field(f); return v ? v->s : std::string("(none)"); };
        const std::string none = missions::challenge_volume_id(0);
        check(text("ScoringBoundary") == none && text("ChallengeBoundary") == none, "no boundary of the retail place is left");
        check(text("TurnBasedStartVolume") == missions::challenge_volume_id(s1::kStartVolume), "its start box");
        check(text("Title") == "#PJ's Mansion", "its title: " + text("Title"));
        const auto spots = data.field("SpotVolumes"), intro = data.field("IntroPresentationEvents"), limit = data.field("TimeLimit");
        check(spots && spots->items.size() == 2 && spots->items[1].s == missions::challenge_volume_id(0x12), "both of its spots");
        check(intro && intro->items.size() == 1 && intro->items[0].get("Param1")->s == "OL_skate_test", "its own fly-through");
        const auto markers = data.field("VisualIndicators");
        check(markers && markers->items.size() == 1 && markers->items[0].kind == V::Kind::Opaque && markers->items[0].raw.size() == 80 &&
                  markers->items[0].get("Locator")->s == "arrow", "its marker: the retail one's typed item at its own locator");
        check(limit && limit->n == 12. && data.field("ABDListItemLimit"), "its turn time, and the retail rules under it");
        const auto index = s1::spatial(game);
        const auto box = index.volumes.find(s1::kStartVolume);
        check(box != index.volumes.end() && box->second.rows[3] == game.attempt->position, "the start box is round the attempt locator");
    }

    if (argc < 2) { // the map's rows need the retail catalogue
        if (!failures) std::cout << "online_places_tests: the list passed (" << places << " locations); no game data given, the map not checked\n";
        return failures ? 1 : 0;
    }
    const std::filesystem::path data(argv[1]);
    std::vector<std::filesystem::path> packs; // the DLC packs, as the game reads them (none: the DLC rows are not checked)
    try { packs = assets::find_dlc_bigs(); } catch (const std::exception&) {}
    const assets::ChallengeDb db(data / "big" / "db.big", packs);
    challenge::RetailCatalogOptions options;
    options.game_data = data;
    options.dlc_bigs = packs;
    auto catalog = challenge::build_retail_catalog(db, options);
    const bool dlc_catalogued = catalog.find("ots_artg_01_ol") != nullptr;
    const auto* school_start = catalog.find("freeskate_sksc_hub");
    check(school_start && school_start->start && school_start->district == "DIST_SkateSchool", "Skate School's free skate has a start in its world");
    // a walk-in teleport lands on its exit's spawn slot: by the exit's own point these four dropped the skater under the school
    for (const char* id : {"tele_sksc_01", "tele_sksc_02", "tele_sksc_03", "tele_sksc_04"}) {
        const auto* lift = catalog.find(id);
        check(lift && lift->teleport && lift->teleport->transform[13] > 0.f && lift->teleport->transform[12] < -20.f, std::string(id) + " leads back to the top");
    }
    // its play area (miscload.big data/boundary) holds the world's challenge starts; the "Back to the top"
    // teleporters at the bottom of its runs lie at the edge, in the retail data
    const assets::BigArchive misc(data / "big" / "miscload.big");
    const auto* entry = misc.find("data/boundary/freeskate_sksc_hub.xml");
    check(entry != nullptr, "Skate School's play area");
    if (entry) {
        const auto bytes = misc.read(*entry);
        viewer::online_boundary::Boundaries area;
        if (auto polygon = viewer::online_boundary::parse(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()))) area.polygons.push_back(std::move(*polygon));
        std::size_t starts = 0;
        for (const auto& m : catalog.missions)
            if (m.district == "DIST_SkateSchool" && m.start && !m.id.starts_with("tele_")) {
                ++starts;
                check(area.is_position_ok((*m.start)[12], (*m.start)[14], -1.f), m.id + " starts inside Skate School's play area (" + std::to_string((*m.start)[12]) + ", " + std::to_string((*m.start)[14]) + ")");
            }
        check(starts > 5 && !area.polygons.empty(), "Skate School's starts");
    }
    viewer::host::MissionHost host(std::move(catalog), {}, "", "DIST_University", true, true);
    // ==== custom challenges online ==== the packs' games in the Spot Battle list, a group a header (Session Spots under the group's own
    // header), sorted by title; the Game filter by their world
    online.types = {{"spot", "ID_MAP_FILTER_CHALLENGETYPES_SPOTBATTLE", "ID_MAP_HELPER_OL_COMP_SPOTBATTLE", {}, op::net::challenge::OWN_THE_SPOT}};
    online.packs = {{"cc_b", "Bravo", "Pack: Skate 3 Spots", op::net::challenge::OWN_THE_SPOT, 3, true},
                    {"cc_a", "Alpha", "Pack: Skate 3 Spots", op::net::challenge::OWN_THE_SPOT, 3, true},
                    {"cc_c", "Charlie", "Pack: Skate 2 Spots", op::net::challenge::OWN_THE_SPOT, 2, true}};
    const auto pack_rows = [&](const assets::ChallengeMapModel& model) {
        std::vector<std::u16string> out; // header lines as "# <text>", rows as their text with their id
        for (const auto& category : model.listings.at(1).items)
            if (category.text == u"ID_MAP_FILTER_CHALLENGETYPES_SPOTBATTLE")
                for (const auto& row : category.children)
                    if (row.header) out.push_back(u"# " + row.text);
                    else if (row.mission_id.starts_with("online:cc_")) out.push_back(row.text);
        return out;
    };
    for (const int game : {0, 2}) {
        host.online_game_filter = game;
        assets::ChallengeMapModel model;
        host.populate_online_map(model, online);
        const auto rows = pack_rows(model);
        const auto at = [&](const std::u16string& v) { return std::find(rows.begin(), rows.end(), v) - rows.begin(); };
        const auto n = static_cast<std::ptrdiff_t>(rows.size());
        if (game == 0)
            check(at(u"# Pack: Skate 3 Spots") + 2 < n && rows[at(u"# Pack: Skate 3 Spots") + 1] == u"Alpha" && rows[at(u"# Pack: Skate 3 Spots") + 2] == u"Bravo" &&
                      at(u"# Pack: Skate 2 Spots") + 1 < n && rows[at(u"# Pack: Skate 2 Spots") + 1] == u"Charlie",
                  "the packs' Session Spots are listed under their groups, sorted");
        else check(at(u"Charlie") < n && at(u"Alpha") == n && at(u"# Pack: Skate 3 Spots") == n, "the Game filter's Skate 2 lists only the Skate 2 pack games");
    }
    { // (user 2026-12-19) the Game filter's Custom Challenges (the packs but Smokey's) and Smokey's Challenges, offered only with such games
        assets::ChallengeMapModel model;
        host.online_game_filter = 0;
        host.populate_online_map(model, online);
        check(std::find(host.online_filter_games_.begin(), host.online_filter_games_.end(), 5) != host.online_filter_games_.end() &&
                  std::find(host.online_filter_games_.begin(), host.online_filter_games_.end(), 6) == host.online_filter_games_.end(),
              "Custom Challenges offered, Smokey's Challenges not without its pack");
        online.packs.push_back({"cc_s", "Smokey One", "Smokey's Challenges: Skate 2 Custom Spots", op::net::challenge::OWN_THE_SPOT, 2, true});
        for (const int game : {5, 6}) {
            host.online_game_filter = game;
            host.populate_online_map(model, online);
            const auto rows = pack_rows(model);
            const auto has = [&](const std::u16string& v) { return std::find(rows.begin(), rows.end(), v) != rows.end(); };
            if (game == 5) check(has(u"Alpha") && has(u"Charlie") && !has(u"Smokey One"), "the Game filter's Custom Challenges lists the packs but Smokey's");
            else check(has(u"Smokey One") && !has(u"Alpha") && !has(u"Charlie"), "the Game filter's Smokey's Challenges lists only Smokey's");
        }
        host.online_game_filter = 2;
        host.populate_online_map(model, online);
        check([&] { const auto r = pack_rows(model); return std::count(r.begin(), r.end(), std::u16string(u"Smokey One")); }() == 1, "a Smokey's game is in its world's game too");
    }
    { // ==== skate it world ==== the Game filter's Skate It (game 7): the Skate It pack's games alone, in no other game's list
        assets::ChallengeMapModel model;
        online.packs.push_back({"cc_skateit_paris_besttrick01", "Flying High", "Skate It: Best Trick", op::net::challenge::OWN_THE_SPOT, 7, true});
        host.online_game_filter = 0;
        host.populate_online_map(model, online);
        check(std::find(host.online_filter_games_.begin(), host.online_filter_games_.end(), 7) != host.online_filter_games_.end(), "Skate It offered with its pack's games");
        for (const int game : {7, 5, 3}) {
            host.online_game_filter = game;
            host.populate_online_map(model, online);
            const auto rows = pack_rows(model);
            const auto has = [&](const std::u16string& v) { return std::find(rows.begin(), rows.end(), v) != rows.end(); };
            if (game == 7) check(has(u"Flying High") && !has(u"Alpha") && !has(u"Smokey One"), "the Game filter's Skate It lists only the Skate It games");
            else check(!has(u"Flying High"), game == 5 ? "Custom Challenges does not list Skate It's games" : "Skate 3 does not list Skate It's games");
        }
    }
    host.online_game_filter = 0;
    online.packs.clear();
    { // ==== Skate 1 S.K.A.T.E. ==== San Van's part of each type's own list, and that type's Select Random
        auto map = online;
        map.types = {online.types[0], {"skate", "ID_MAP_FILTER_CHALLENGETYPES_SKATE", "ID_MAP_HELPER_OL_COMP_SKATE", {}, op::net::challenge::SKATE}};
        map.skate1 = {{"skate1_spot", "Are You Nuts?", op::net::challenge::OWN_THE_SPOT}, {"skate1_mp_skate", "Parkade", op::net::challenge::SKATE}};
        assets::ChallengeMapModel model;
        host.populate_online_map(model, map);
        const auto listed = [&](std::u16string_view type) {
            std::string out;
            for (const auto& category : model.listings.at(1).items)
                if (category.text == type)
                    for (const auto& row : category.children) if (row.mission_id.starts_with("online:skate1_")) out += row.mission_id + ";";
            return out;
        };
        check(listed(u"ID_MAP_FILTER_CHALLENGETYPES_SPOTBATTLE") == "online:skate1_spot;" && listed(u"ID_MAP_FILTER_CHALLENGETYPES_SKATE") == "online:skate1_mp_skate;",
              "Skate 1's Spot Battles and S.K.A.T.E. games are each in their own type's list");
        const auto& random = host.online_random_places_["skate"];
        check(random.size() == 1 && random[0].name == "skate1_mp_skate" && random[0].kind.empty() && random[0].game == "Skate 1", "S.K.A.T.E.'s Select Random has Skate 1's games");
    }
    // ==== skate 3 dlc ==== (user 2026-12-16: "skate 3 dlc maps are not on online") a DLC pack's online game (The Art Gallery's first
    // Spot Battle) is a row of its type's list beside the base game's, when the catalogue read the pack
    online.types[0].challenges = {"ots_artg_01_ol", "ots_univ_01_ol"};
    {
        assets::ChallengeMapModel model;
        host.populate_online_map(model, online);
        bool artg = false, univ = false;
        for (const auto& category : model.listings.at(1).items)
            for (const auto& row : category.children) {
                artg = artg || row.mission_id == "online:ots_artg_01_ol";
                univ = univ || row.mission_id == "online:ots_univ_01_ol";
            }
        check(univ, "a base game's Spot Battle is a row");
        if (dlc_catalogued) check(artg, "a Skate 3 DLC pack's Spot Battle is a row beside the base game's");
        else std::cout << "online_places_tests: no DLC pack found, the DLC Spot Battle row not checked\n";
    }
    online.types.clear();
    // ==== skate 3 dlc free skates ==== the DLC worlds' places: each world a list of its own (as the Challenge Map's Locations), no
    // "Skate 3 DLC" list (user 2026-12-12); worlds the Challenge Map does not list by their places' titles
    online.skate3_dlc_free = {{"freeskate_dlc_zenplaza_empty", "Zen Plaza - Empty", "DIST_ZenPlazaPark", "dist_zenplazapark_empty"},
                              {"freeskate_dlc_maloof", "Maloof Money Cup", "DIST_MaloofMoneyCup", "dist_maloofmoneycup"}};
    online.skate_it_free = {{"skateit_free_sk8it_paris", "Paris"}, {"skateit_free_sk8it_barcelona", "Barcelona"}}; // ==== skate it world ====
    {
        assets::ChallengeMapModel model;
        for (const int game : {0, 7, 3}) {
            host.online_game_filter = game;
            host.populate_online_map(model, online);
            const assets::ChallengeMapModel::Item* skate_it = nullptr;
            for (const auto& row : model.listings.at(0).items) if (row.text == u"Skate It") skate_it = &row;
            if (game == 3) check(!skate_it, "the Game filter's Skate 3 has no Skate It free skates");
            else check(skate_it && skate_it->children.size() == 2 && skate_it->children[0].text == u"Barcelona" &&
                           skate_it->children[1].mission_id == "online:free:skateit_free_sk8it_paris",
                       "the Freeskate tab lists the Skate It levels, one row each, by title");
        }
        host.online_game_filter = 0;
    }
    for (const bool in_session : {false, true}) {
        online.in_session = in_session;
        online.host = in_session;
        assets::ChallengeMapModel model;
        host.populate_online_map(model, online);
        bool school = false, san_van = false, wrapper = false;
        std::size_t maloof = 0, zen = 0, at = 0;
        for (const auto& row : model.listings.at(0).items) {
            ++at;
            if (row.mission_id == "online:free:freeskate_sksc_hub") school = row.text == u"Skate School" && row.selectable && row.can_travel && row.options.size() == (in_session ? 1u : 2u);
            if (row.text == u"San Van") { // with the player's Skate 1, the whole map's row first
                const std::size_t first = skate1 ? 1 : 0;
                san_van = row.children.size() == first + 2 && row.children[first].text == u"Library" && row.children[first].mission_id == "online:free:skate1_free_z_library" &&
                          row.children[first + 1].text == u"Zen" && (!first || row.children[0].mission_id == "online:free:whole_sanvanelonaskate1");
            }
            if (row.text == u"Skate 3 DLC") wrapper = true;
            if (row.text == u"Maloof Money Cup" && row.children.size() == 1 && row.children[0].mission_id == "online:free:freeskate_dlc_maloof") maloof = at;
            if (row.text == u"Zen Plaza - Empty" && row.children.size() == 1 && row.children[0].text == u"Zen Plaza - Empty" &&
                row.children[0].options.size() == (in_session ? 1u : 2u)) zen = at;
        }
        check(school, "the Freeskate tab has a Skate School row to pick");
        check(san_van, "the Freeskate tab has Skate 1's San Van, sorted");
        check(!wrapper, "the Freeskate tab has no Skate 3 DLC list");
        check(maloof && zen && maloof < zen, "each Skate 3 DLC world is a list of its own, sorted by title");
    }
    { // On a 0.3.8 server the games 0.3.9 began to share are this port's own again; everything else stays as it is.
        namespace nc = op::net::challenge;
        const auto game = [](const char* name, std::uint64_t key, std::uint8_t net_type, int game_type, bool skate2, bool skate2_own = false) {
            op::ChallengeInfo c{name, key, net_type};
            c.game_type = game_type, c.skate2 = skate2, c.skate2_own = skate2_own;
            return c;
        };
        const std::vector<op::ChallengeInfo> own{game("revert", 1, nc::OWN_THE_SPOT, 0, false), game("manual", 2, nc::OWN_THE_SPOT, 0, false), game("battle", 3, nc::HALL_OF_MEAT, 0, false),
                                                 game("race", 4, nc::DEATH_RACE, 0, false), game("one_up", 5, nc::ONE_UP, 0, false)};
        const std::vector<op::ChallengeInfo> now{game("revert", 11, nc::OWN_THE_SPOT, 53, true), game("manual", 12, nc::OWN_THE_SPOT, 53, true), game("battle", 13, nc::HALL_OF_MEAT, 33, true),
                                                 game("spot", 16, nc::HALL_OF_MEAT, 31, true), game("race", 14, nc::DEATH_RACE, 19, true), game("one_up", 5, nc::ONE_UP, 0, false),
                                                 game("s2_race", 17, nc::DEATH_RACE, 19, false, true), game("s2_skate", 18, nc::SKATE, 4, false, true)};
        std::vector<std::uint64_t> before;
        for (const auto& c : op::challenges_before_039(now, own, {"revert"})) before.push_back(c.key);
        check(before == std::vector<std::uint64_t>{1, 12, 3, 16, 4, 5, 18}, "a 0.3.8 server's challenges");
    }
    if (!failures) std::cout << "online_places_tests: all passed (" << places << " locations, " << skate1 << " of Skate 1)\n";
    return failures ? 1 : 0;
} catch (const std::exception& error) {
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
}
