// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== online ==== Where an online place's play area (online_boundary.hpp) comes from: the game's own file of the place, also when the
// port's place has another name than the file. A place no game has a file for has no edge: none is made up, and none is lent from
// another kind of event there (user 2026-12-29: "i dont want you to make boundries for maps that dont have them").
// research/ONLINE.md "Edges on every competition map"; the check over every place: online_edges_tests.cpp.
#include "online_boundary.hpp"

#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/skate2_world.hpp"

#include <cctype>
#include <filesystem>
#include <utility>

namespace skate3::viewer::online_boundary {

// The files data/boundary/<name>.xml that can hold a place's area, the first present counts. Skate 3's miscload.big has Skate 1's own
// 92 files too, unchanged, under Skate 1's record names.
inline std::vector<std::string> file_names(std::string_view place) {
    place = place.substr(0, place.find('~')); // "<game>~manual" (party_play::kManualVariants) and "<game>~team" (online_teams) are played at <game>'s spot
    constexpr std::string_view free_skate = "skate1_free_", battle = "skate1_mp_";
    if (constexpr std::string_view party = "skate2_"; place.starts_with(party)) place.remove_prefix(party.size()); // Party Play's name of a Skate 2 online game
    if (place.starts_with(free_skate)) {
        // San Van's free skates are at the Z_ locators (skate1_free_skate.hpp), Skate 1's at its own records' locations: each place has the
        // free skate area of Skate 1's it lies in. Without one: the DIY park (its arrival is 3 m outside the DIY free skate's area) and the
        // Monument, in no free skate's area, and the Urban Res Top, another spot at the rim of the Megapark's.
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 19> areas{{
            {"z_artgallery", "dist_urbanres_freeskate"}, {"z_cathedral", "oldtown_freeskate_cityhall"}, {"z_cityhall", "oldtown_freeskate_cityhall"},
            {"z_community", "freeskate_suburbs_communitycenter"}, {"z_dyrdek", "freeskate_financial_matrix"},
            {"z_joel", "freeskate_regs_skatepark"}, {"z_library", "library_freeskate"}, {"z_matrix", "freeskate_financial_matrix"},
            {"z_megapark", "outskirts_megapark_freeskate"}, {"z_parkade", "freeskate_parkade"},
            {"z_pjmansion", "freeskate_suburbs_mansion"}, {"z_planb", "freeskate_planb"}, {"z_regs", "freeskate_regs_skatepark"},
            {"z_school", "elementaryschool_freeskate"}, {"z_skateplaza", "oldtown_freeskate_marketplace"}, {"z_slappys", "oldtown_freeskate_diy"},
            {"z_warehouse", "oldtown_freeskate_industrial_warehouse"},
            {"z_xgames", "freeskate_financial_xgames"}, {"z_zen", "zen_freeskate"}}};
        for (const auto& [spot, file] : areas)
            if (place.substr(free_skate.size()) == spot) return {std::string(file)};
        return {};
    }
    if (place.starts_with(battle)) { // Skate 1's local record, the file its online twin's: mp_fp_u1_ownspot01 -> ol_fp_u1_ownspot01
        const std::string record(place == "skate1_mp_fp_u1_ownspot_09" ? "fp_u1_ownspot09" : place.substr(battle.size())); // (research/SKATE1_COMPETITIVE_MAPS.md)
        return {"ol_" + record, record};
    }
    if (place == "1up_bbpk_01") return {"1up_bbx_01"}; // (its start locator goes by that name too: _1up_bbx_01)
    return {std::string(place)};
}

struct Area {
    std::optional<Polygon> polygon;
    std::string source; // the archive and file (the log's)
};

// The play area of an online place on the map loaded now (`map_stem`); no polygon = none. `game_big` = the game's data/big.
inline Area area_of(std::string_view place, std::string_view map_stem, const std::filesystem::path& game_big) {
    if (place.empty()) return {};
    const auto names = file_names(place);
    const auto in = [&](const std::filesystem::path& archive) -> Area {
        const assets::BigArchive big(archive);
        for (const auto& name : names)
            if (const auto* entry = big.find("data/boundary/" + name + ".xml")) {
                const auto bytes = big.read(*entry);
                if (auto polygon = parse(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())))
                    return {std::move(polygon), archive.filename().string() + " " + name};
            }
        return {};
    };
    // Skate 2's city: Skate 2's own file first. Both games have a freeskate_downtown_west, Skate 3's in its Downtown; the others are the same.
    if (assets::is_skate2_world(map_stem))
        if (const auto skate2 = assets::find_skate2_data()) try {
            if (auto area = in(*skate2 / "big" / "miscload.big"); area.polygon) return area;
        } catch (const std::exception&) {} // (a disc image that cannot be read: Skate 3's copy)
    if (auto area = in(game_big / "miscload.big"); area.polygon) return area;
    // a Skate 3 DLC world's place: in its pack (freeskate_dlc_maloof_nyc.xml in the Maloof pack ...)
    for (const auto& pack : assets::find_dlc_bigs()) try {
        if (auto area = in(pack); area.polygon) return area;
    } catch (const std::exception&) {} // (a pack that cannot be read has no play area to give)
    return {};
}

} // namespace skate3::viewer::online_boundary
