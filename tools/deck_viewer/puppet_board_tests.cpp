// SPDX-License-Identifier: GPL-3.0-only
// ==== online ==== Another player's board (CasLiveSkater::board_for_puppet) has the stock board's mesh whatever deck they picked, as their
// own game draws it, with the picked deck's maps: on its own mesh a marquee deck's picture was skewed, a Skate 1 deck's turned end for end.
// And every deck's graphic is where its own game has it (user 2027-01-01: "the skate 1 boards are upside down"): the same colour at the same
// spot of the underside, the nose's end at the nose.
// Usage: skate3_puppet_board_tests <game data folder (big/, content/)> <repo root>. Skate 1 / 2 decks too with SKATE1_DATA / SKATE2_DATA.
#include "skate3/io/long_path.hpp"
#include "cas_live_skater.hpp"
#include "marquee_skater.hpp"
#include <algorithm>
#include <array>
#include <cmath>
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
    // the map's place at a spot of the underside: the second lying face from the top (a truck's baseplate lies lower still)
    const auto under = [](const assets::SkaterModel& m, float x, float z) {
        std::vector<std::array<float, 3>> hits; // height, u, v
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
            const auto &a = m.vertices[m.indices[t]], &b = m.vertices[m.indices[t + 1]], &c = m.vertices[m.indices[t + 2]];
            const float d = (b.position[2] - c.position[2]) * (a.position[0] - c.position[0]) + (c.position[0] - b.position[0]) * (a.position[2] - c.position[2]);
            if (std::abs(d) < 1e-9f) continue;
            const float u = ((b.position[2] - c.position[2]) * (x - c.position[0]) + (c.position[0] - b.position[0]) * (z - c.position[2])) / d;
            const float v = ((c.position[2] - a.position[2]) * (x - c.position[0]) + (a.position[0] - c.position[0]) * (z - c.position[2])) / d, w = 1.f - u - v;
            if (u < 0.f || v < 0.f || w < 0.f) continue;
            hits.push_back({u * a.position[1] + v * b.position[1] + w * c.position[1], u * a.uv[0] + v * b.uv[0] + w * c.uv[0], u * a.uv[1] + v * b.uv[1] + w * c.uv[1]});
        }
        std::sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) { return a[0] > b[0]; });
        const auto it = std::find_if(hits.begin(), hits.end(), [&](const auto& h) { return h[0] < hits.front()[0] - 1e-3f; });
        return it == hits.end() ? std::array<float, 2>{-1.f, -1.f} : std::array<float, 2>{(*it)[1], (*it)[2]};
    };
    std::vector<std::array<float, 2>> spots;
    for (float z = -.33f; z < .34f; z += .03f) for (float x = -.075f; x < .08f; x += .03f) spots.push_back({x, z});
    const auto lay = [&](const assets::SkaterModel& m) { std::vector<std::array<float, 2>> at; for (const auto& s : spots) at.push_back(under(m, s[0], s[1])); return at; };
    const auto sources = assets::cas_sources();
    const auto stock_at = lay(stock_parts.parts.parts.front().model);
    // how far the built map is from the deck's own file at the same spots, and at the spots half a turn round
    const auto apart = [&](const assets::SkateTexture& built, const assets::SkateTexture& own, const std::vector<std::array<float, 2>>& own_at) {
        const auto colour = [](const assets::SkateTexture& t, const std::array<float, 2>& at, int c) { // (the mean of 5 x 5 texels: scratches)
            int sum = 0;
            for (int k = 0; k < 25; ++k) {
                const int px = std::clamp(static_cast<int>(at[0] * static_cast<float>(t.width)) + k % 5 - 2, 0, static_cast<int>(t.width) - 1);
                const int py = std::clamp(static_cast<int>(at[1] * static_cast<float>(t.height)) + k / 5 - 2, 0, static_cast<int>(t.height) - 1);
                sum += t.rgba[(static_cast<std::size_t>(py) * t.width + static_cast<std::size_t>(px)) * 4 + static_cast<std::size_t>(c)];
            }
            return sum / 25;
        };
        std::array<double, 2> out{};
        for (std::size_t i = 0; i < spots.size(); ++i)
            for (int c = 0; c < 3; ++c) {
                out[0] += std::abs(colour(built, stock_at[i], c) - colour(own, own_at[i], c));
                out[1] += std::abs(colour(built, stock_at[i], c) - colour(own, own_at[spots.size() - 1 - i], c));
            }
        return std::array<double, 2>{out[0] / static_cast<double>(spots.size() * 3), out[1] / static_cast<double>(spots.size() * 3)};
    };
    std::size_t placed = 0, told_apart = 0;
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
        // the graphic the right way round
        const auto bytes = sources->read(assets::cas_model_path(m));
        if (!bytes) { check(false, m.name + ": its part file"); continue; }
        const auto own_at = lay(assets::read_model_geometry(*bytes, m, m.slot, false).model);
        for (std::size_t k = 0; k < std::min<std::size_t>(m.material_loops.front().size(), 12); ++k) { // (one mesh, one layout: twelve of its pictures)
            const auto material = m.material_loops.front()[k];
            const auto& textures = live.db()->materials.at(material).textures;
            const auto diffuse = std::find_if(textures.begin(), textures.end(), [](const auto& t) { return t.first == "diffuse"; });
            const auto picture = diffuse == textures.end() ? std::nullopt : sources->read(assets::cas_texture_path(diffuse->second));
            if (!picture) continue;
            const auto made = board(id, material);
            const auto map = std::find_if(made.maps.begin(), made.maps.end(), [](const auto& x) { return x.kind == 5 && x.material == "Retail_SkateBoard"; });
            if (map == made.maps.end()) { check(false, m.name + ": a deck map"); continue; }
            const auto d = apart(map->texture, assets::decode_cas_texture(*picture), own_at);
            ++placed;
            if (d[1] > 3. * d[0] && d[1] > 6.) ++told_apart;
            check(d[0] < 15. && d[0] <= d[1] + 1., m.name + " " + hex(material) + ": its graphic as its own game lays it (off by " + std::to_string(d[0]) + " of 255, turned round " + std::to_string(d[1]) + ")");
        }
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
    check(told_apart * 2 > placed, "most graphics tell their two ends apart");
    std::cout << (failures ? "FAILED " : "PASS ") << checks << " puppet board checks, " << tried.size() << " deck meshes, " << placed << " graphics in place (" << told_apart << " with two different ends)\n";
    return failures ? 1 : 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
