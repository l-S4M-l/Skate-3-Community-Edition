// SPDX-License-Identifier: GPL-3.0-only
// ==== online ==== Another player's board (CasLiveSkater::board_for_puppet) has the stock board's mesh whatever deck they picked, as their
// own game draws it, with the picked deck's maps: on its own mesh a marquee deck's picture was skewed, a Skate 1 deck's turned end for end.
// Usage: skate3_puppet_board_tests <game data folder (big/, content/)> <repo root>. Skate 1 / 2 decks too with SKATE1_DATA / SKATE2_DATA.
#include "skate3/io/long_path.hpp"
#include "cas_live_skater.hpp"
#include "marquee_skater.hpp"
#include <cstring>
#include <iostream>
#include <set>

using skate3::viewer::host::CasLiveSkater;
namespace assets = skate3::assets;

int main(int argc, char** argv) try {
    if (argc < 3) { std::cerr << "usage: skate3_puppet_board_tests <game data> <repo root>\n"; return 2; }
    int failures = 0, checks = 0;
    const auto check = [&](bool ok, const std::string& what) { ++checks; if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; } };
    CasLiveSkater live;
    const std::filesystem::path data = argv[1];
    if (!live.open(data / "content/createacharacter.big", data, std::filesystem::path(argv[2]) / "private")) { std::cerr << "FAIL no Create-A-Skater data\n"; return 1; }
    const auto hex = [](std::uint64_t v) { char b[17]; std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(v)); return std::string(b); };
    // the default recipe's board (SavedRecipeFallbackMale), and the same with another deck
    const auto board = [&](std::uint64_t deck, std::uint64_t material) {
        return live.board_for_puppet(CasLiveSkater::parse("select\tSkateBoard\t" + hex(deck) + '\t' + hex(material) +
            "\nselect\tSkateTruck\tc6f01c93097b7fb5\t000048e603e38817\nselect\tSkateWheel\t87d0fa0ea0366b23\t00004acc03e38817\nmale\t1\n"));
    };
    const auto model = [](const CasLiveSkater::PuppetBoard& b) { return skate3::viewer::host::marquee_board_model(b.parts.parts, b.parts.albedo, {1.f, 1.f, 1.f, 1.f}); };
    const auto stock_parts = board(0xa841a65d5c4dd593ull, 0x000044e603e38817ull);
    const auto stock = model(stock_parts);
    std::set<std::string> tried;
    for (const auto& [id, m] : live.db()->models) {
        if (m.slot != "SkateBoard" || m.material_loops.empty() || m.material_loops.front().empty()) continue;
        const auto source = assets::foreign_model_source(id);
        if (source == assets::CosmeticSource::custom || !tried.insert(std::to_string(static_cast<int>(source)) + (source == assets::CosmeticSource::marquee ? "" : m.name)).second) continue;
        const auto theirs = board(id, m.material_loops.front().front());
        const auto built = model(theirs);
        check(built.vertices.size() == stock.vertices.size() && built.indices == stock.indices &&
                  std::equal(built.vertices.begin(), built.vertices.end(), stock.vertices.begin(), [](const auto& a, const auto& b) {
                      return !std::memcmp(a.position, b.position, sizeof a.position) && !std::memcmp(a.uv, b.uv, sizeof a.uv) && !std::memcmp(a.lightmap_uv, b.lightmap_uv, sizeof a.lightmap_uv); }),
              m.name + " (" + hex(id) + "): the stock board's mesh, " + std::to_string(built.vertices.size()) + " of " + std::to_string(stock.vertices.size()) + " points");
        const auto deck_map = [](const CasLiveSkater::PuppetBoard& b) {
            for (const auto& map : b.maps) if (map.kind == 5 && map.material == "Retail_SkateBoard") return map.texture.rgba;
            return std::vector<std::uint8_t>{};
        };
        if (source != assets::CosmeticSource::skate3) check(!deck_map(theirs).empty() && deck_map(theirs) != deck_map(stock_parts), m.name + ": its own picture");
    }
    check(tried.size() >= 3, "Skate 3's two decks and a marquee one");
    // a pro's own board (main.cpp character_board) goes on the same instance: the stock board's seven bodies by name, board materials only,
    // each with a bank among the pro's own maps (DebugViewer::replace_extra_actors refuses the whole skater otherwise)
    const assets::BigArchive marquee(data / "content/marquee.big");
    for (const char* pro : {"benny_fairfax", "alex_chalmers", "deerman_of_darkwoods"}) {
        const auto built = skate3::viewer::host::build_marquee_skater(marquee, pro, *live.banks());
        if (built.board.empty()) { check(false, std::string(pro) + ": a board of his own"); continue; }
        const auto own = skate3::viewer::host::marquee_board_model(built.board, built.board_albedo, {1.f, 1.f, 1.f, 1.f});
        check(own.skin->joint_names == stock.skin->joint_names && own.rigid_bodies.size() == own.vertices.size(), std::string(pro) + ": the stock board's bodies");
        check(std::all_of(own.materials.begin(), own.materials.end(), [&](const auto& m) {
                  return m.name.starts_with("Retail_Skate") && std::any_of(built.maps.begin(), built.maps.end(), [&](const auto& x) { return x.kind == 4 && x.material == m.name; }); }),
              std::string(pro) + ": board materials with their banks");
    }
    std::cout << (failures ? "FAILED " : "PASS ") << checks << " puppet board checks, " << tried.size() << " deck meshes\n";
    return failures ? 1 : 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
