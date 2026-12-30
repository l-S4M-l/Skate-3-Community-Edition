// SPDX-License-Identifier: GPL-3.0-only
// ==== old city maps ==== Skate 1's and Skate 2's own city maps and markers, and Skate It's pictures, for the Challenge Map, the Online
// Challenge Map and Party Play's, read from the player's own games: which picture a world has, how its places stand on
// it (MissionHost::add_old_map) and the places of the online / Party Play rows (add_old_place). Read once per process, given to each
// scene's host. The pictures and the markers themselves are read when they are first shown (PauseMenuHost::map_photo).
#pragma once
#include "../../viewer/examples/mission_host.hpp"
#include "skate1_free_skate.hpp"
#include "skate1_party_play.hpp"
#include "skate2_online_places.hpp"
#include "skate3/assets/skate_it_world.hpp"

#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace old_city_maps {

using Host = skate3::viewer::host::MissionHost;

// Skate 1's marker of a Locations row (`place`: the locator in lower case). Its map had one for the stations, the shops and these three;
// HOST: the other named spots, which had none, take its blue waypoint ring ("" = the cursor alone).
inline std::string skate1_icon(std::string_view group, std::string_view place) {
    static constexpr const char* kPlainSpot = "skate1:mini_icon_waypoint";
    if (group == "Subway Stations") return "skate1:mini_icon_trainstation";
    if (group == "Skate Shops") return place == "old_town_punkshop_spawn" ? "skate1:mini_icon_shop_thrash" : "skate1:mini_icon_shop_smag";
    return place == "z_megapark" ? "skate1:mini_icon_megapark" : place == "z_planb" ? "skate1:mini_icon_planb" : place == "z_xgames" ? "skate1:mini_icon_chal_xgames" : kPlainSpot;
}
// Skate 2's: the texture its fe_map_icons record names; none: its teleport ring.
inline std::string skate2_icon(const std::string& name) { return "skate2:" + (name.empty() ? std::string("mini_teleport") : name); }

// The indoor sets that stand outside their city: the sign over the door inside, then the one over its door in the city (the signs' locators
// of the games' own walk-in teleporters, skate1_doors / skate2_doors). A list, as the records do not say which side is which: the stadium's
// "_out" and the training facility's "_in" are the ones in the city, and a record's exit is on its sign's side or on the other.
struct Way { const char *inside, *city; };
inline constexpr Way kSkate1Ways[]{{"PlanB_Exit_Global_Locator", "PlanB_Entrance_Global_Locator"}, {"Xgames_Exit_Global_Locator", "Xgames_Entrance_Global_Locator"}};
inline constexpr Way kSkate2Ways[]{{"c_2b_01_teleport_stadium_in_locator02", "c_2b_02_teleport_stadium_out_locator02"},
                                   {"m_08_01_teleport_trainingfacility_out_locator02", "m_08_01_teleport_trainingfacility_in_locator02"}};
template <class Find> std::vector<std::array<float, 4>> doors(std::span<const Way> ways, const Find& find) { // (Host::OldMap::doors)
    std::vector<std::array<float, 4>> out;
    for (const auto& way : ways)
        if (const auto inside = find(way.inside), city = find(way.city); inside && city) out.push_back({(*inside)[0], (*inside)[1], (*city)[0], (*city)[1]});
    return out;
}

// San Vanelona's and each DLC world's that has one.
inline void add_skate2(Host& host, const std::shared_ptr<const skate3::missions::Skate2Database>& db,
                       const std::vector<skate3::assets::Skate2Location>& locations) {
    static std::vector<std::pair<std::string, Host::OldMap>> maps;
    if (maps.empty() && db) {
        const auto find = [&](std::string name) -> std::optional<std::array<float, 2>> {
            if (const auto* l = skate3::assets::find_skate2_location(locations, name)) return std::array{l->transform[12], l->transform[14]};
            for (auto& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            const auto& global = skate2_places::catalog(db).global_locators;
            if (const auto it = global.find(name); it != global.end()) return std::array{it->second.rows[3][0], it->second.rows[3][2]};
            return std::nullopt;
        };
        if (auto map = skate3::missions::skate2_map(*db, "BAM"))
            maps.push_back({std::string(skate3::assets::kSkate2WorldStem), {"skate2\\" + map->picture, map->place, doors(kSkate2Ways, find)}});
        for (const auto& w : skate3::assets::skate2_dlc_worlds())
            if (auto map = skate3::missions::skate2_map(*db, w.stream)) maps.push_back({w.stream, {"skate2\\" + map->picture, map->place, {}}});
    }
    for (const auto& [world, map] : maps) host.add_old_map(world, map);
}

inline void add_skate1(Host& host, const std::vector<skate3::assets::Skate2Location>& locations) {
    host.add_old_map(std::string(skate3::assets::kSkate1WorldStem),
                     {"skate1\\mainmap", skate3::assets::kSkate1MapPlace, doors(kSkate1Ways, [&](const char* name) -> std::optional<std::array<float, 2>> {
                          const auto* l = skate3::assets::find_skate2_location(locations, name);
                          return l ? std::optional(std::array{l->transform[12], l->transform[14]}) : std::nullopt;
                      })});
}

// ==== skate it maps ==== Skate It's two pictures (assets::read_skate_it_map): each level is one point of its view's, under its stream's and its
// map's name; the list "Skate It" itself has the postcard, without a point.
inline void add_skate_it(Host& host) {
    host.add_old_map("Skate It", {"skateit\\city", {0.f, -1.f, 0.f, -1.f}, {}});
    const auto add = [&](const char* texture, std::span<const skate3::assets::SkateItMapPlace> places) {
        for (const auto& p : places)
            for (const auto name : {p.stream, p.stream.substr(5)}) host.add_old_map(std::string(name), {texture, {0.f, p.x, 0.f, p.y}, {}});
    };
    add("skateit\\city", skate3::assets::kSkateItCity);
    add("skateit\\world", skate3::assets::kSkateItWorld);
}

// The online and Party Play places, when one of those maps opens (their lists have been read by then).
inline void add_places(Host& host, const std::shared_ptr<const skate3::missions::Skate2Database>& db) {
    if (skate3::assets::skate2_world_available())
        for (const auto& p : skate2_places::catalog(db).places) host.add_old_place("skate2_" + p.name, {p.world, p.transform, skate2_icon(p.icon)});
    const std::string san_van(skate3::assets::kSkate1WorldStem);
    for (const auto& p : online_play::skate1_free_skates())
        host.add_old_place(p.name, {san_van, p.transform, skate1_icon("Spots", std::string_view(p.name).substr(online_play::skate1_free_prefix.size()))});
    for (const auto& battle : party_play::skate1::battles()) {
        if (!party_play::skate1::available(battle)) continue;
        std::array<float, 16> at{};
        for (std::size_t k = 0; k < 3; ++k) at[12 + k] = battle.observer->position[k];
        // INFERRED: which of its S.K.A.T.E. markers (the game has one a sponsor's colour; blue is the one without)
        host.add_old_place(std::string(party_play::skate1::prefix) + battle.id, {san_van, at, battle.skate ? "skate1:mini_icon_chal_skate_nopath" : "skate1:mini_icon_spot"});
    }
}

} // namespace old_city_maps
