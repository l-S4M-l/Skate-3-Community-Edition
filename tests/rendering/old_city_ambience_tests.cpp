// SPDX-License-Identifier: GPL-3.0-only
// ==== old city ambience ==== The sound of Skate 1's and Skate 2's San Vanelona (viewer/src/world_ambience_assets.hpp): a bed without a
// centre channel; then, with the player's Skate 1 / Skate 2 (SKATE1_DATA / SKATE2_DATA; each skipped without it), the painter's ambience layer
// of the city, the zone and bed at places of the game's own location table, and the start of every bed decoded. No sound is played.
//   skate3_old_city_ambience_tests [places]     `places`: the bed at every location, for a look
#include "../../viewer/src/ambience_pcm.hpp"
#include "../../viewer/src/world_ambience_assets.hpp"
#include "skate3/assets/rx2_world.hpp"
#include <cstdio>
#include <map>
#include <set>
#include <string>
using namespace skate3::viewer::audio;
namespace assets = skate3::assets;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) { if (!ok) ++failures, std::fprintf(stderr, "FAIL: %s\n", what.c_str()); }

struct Place { const char* locator; const char* bed; };

void check_city(const std::string& game, const assets::Skate1ColourLayer& painted, const std::filesystem::path& data, bool skate1,
                const std::vector<assets::Skate2Location>& locations, std::span<const Place> places, bool list) {
    const auto city = load_old_city_ambience(painted, data, skate1);
    std::printf("%s: %zu painted tiles, %zu zones\n", game.c_str(), city.regions.tiles.size(), city.zones.size());
    const auto bed_at = [&](const assets::Skate2Location& l) {
        const auto zone = city.zones.find(city.regions.key(l.transform[12], l.transform[14]).value_or(0));
        return zone == city.zones.end() ? std::string() : zone->second.stem;
    };
    if (list) for (const auto& l : locations) std::printf("  %-28s %s (%g, %g)\n", bed_at(l).c_str(), l.name.c_str(), l.transform[12], l.transform[14]);
    for (const auto& p : places) {
        const auto* l = assets::find_skate2_location(locations, p.locator);
        check(l && bed_at(*l) == p.bed, game + ": " + p.locator + " has " + (l ? bed_at(*l) : "no location") + ", not " + p.bed);
    }
    const assets::BigArchive heads(data / "audio" / "ambienceresident.big"), bodies(data / "audio" / "ambience.big");
    std::set<std::string> beds;
    for (const auto& [key, zone] : city.zones) if (beds.insert(zone.stem).second) {
        const auto *head = heads.find(zone.stem + ".snr"), *body = bodies.find(zone.stem + ".sns");
        check(head && body, game + ": " + zone.stem + " is in both archives");
        if (!head || !body) continue;
        std::string why;
        AmbiencePcm pcm;
        std::size_t channels = 0, done = 0;
        const std::size_t wanted = beds.size() == 1 ? SIZE_MAX : 48000 * 20; // (the first bed in full, 20 s of the others: one decoder plays them all)
        decode_eaac_runs(heads.read(*head), std::make_shared<const std::vector<std::uint8_t>>(bodies.read(*body)),
                         [&](const EaacPcm& format) { channels = format.channels; pcm = AmbiencePcm::open(format); },
                         [&](const auto& run, std::size_t n) { pcm.append(run, n); return (done += n) < wanted; }, &why);
        check(channels == (skate1 ? 4u : 5u) && pcm.has(wanted), game + ": " + zone.stem + " decodes " + why);
        if (!channels) continue;
        done = std::min(done, pcm.frames());
        std::array<double, 5> level{};
        for (std::size_t i = 0; i < done * 5; ++i) level[i % 5] += std::abs(static_cast<double>(pcm.data[i]));
        for (auto& v : level) v /= static_cast<double>(done);
        std::printf("  %-28s %6.1f s  L %.0f C %.0f R %.0f Ls %.0f Rs %.0f\n", zone.stem.c_str(), static_cast<double>(pcm.frames()) / 48000., level[0], level[1], level[2], level[3], level[4]);
        check(pcm.looped && pcm.frames() > 48000 * 10 && level[0] > 1. && level[2] > 1. && level[3] > 1. && level[4] > 1. && (level[1] > 1.) == !skate1,
              game + ": " + zone.stem + " loops and is heard on every channel it has");
    }
}
} // namespace

int main(int argc, char** argv) try {
    const bool list = argc > 1 && std::string_view(argv[1]) == "places";
    auto four = AmbiencePcm::open({4, 48000, 2, true, 0, {}});
    std::vector<std::vector<float>> planes{{1, 5}, {2, 6}, {3, 7}, {4, 8}};
    std::vector<std::span<float>> run;
    for (auto& plane : planes) { for (auto& v : plane) v /= 32768.f; run.emplace_back(plane); }
    four.append(run, 2);
    check(four.data == std::vector<std::int16_t>{1, 0, 2, 3, 4, 5, 0, 6, 7, 8} && four.frames() == 2 && four.looped, "a 4-channel bed: FL FR SL SR with a silent centre");

    if (const auto data = assets::find_skate1_data()) {
        assets::Skate1ColourLayer painted(assets::kOldCityAmbienceLayer);
        assets::visit_skate1_world(*data, [&](const assets::AtocRecord& record, std::span<const std::uint8_t> bytes) {
            if (record.asset_type == assets::kAtocSimulation) painted.add_arena(bytes);
        });
        static constexpr Place places[]{{"Z_Library", "05_Quad_Downtown"}, {"Z_Cathedral", "09_Quad_Industrial"}, {"Z_ArtGallery", "04_Quad_Rez2"},
                                        {"Z_UrbanResTop", "03_Quad_Rez1"}, {"Z_School", "02_Quad_Sub2"}, {"Z_MegaPark", "01_Quad_Sub1"},
                                        {"Z_PlanB", "18_Quad_PlanB"}, {"Z_XGames", "19_Quad_XGames"}};
        check_city("Skate 1", painted, *data, true, assets::read_skate1_locations(*data), places, list);
    } else std::puts("no Skate 1 data: its city is not checked");
    if (const auto data = assets::find_skate2_data()) {
        assets::Skate1ColourLayer painted(assets::kOldCityAmbienceLayer);
        assets::WorldArchive world(assets::skate2_world_location(*data));
        world.for_each_asset("Sim", 0, [&](const assets::StreamAsset& asset) { painted.add_arena(asset.data); }, false);
        static constexpr Place places[]{{"F_WF_Waterfront", "16_wf_main2_amb"}, {"A_RobsPark", "11_wf_main1_amb"}, {"F_WF_ShipPool", "10_wf_shore_amb"},
                                        {"F_DT_Library", "08_dt_main_amb"}, {"F_SH_Soho", "06_soho_amb"}, {"F_OT_Cathedral", "07_oldtown_amb"},
                                        {"F_PJ_Projects", "04_projects_main_amb"}, {"F_PJ_Slappys", "05_back_alley_petes_amb"}, {"F_UR_CommunityPool", "03_urban_rez_amb"},
                                        {"F_SVM_Dam", "02_svm_north_amb"}, {"c_2b_01_teleport_stadium_in_locator01", "12_interior_arena_amb"}};
        check_city("Skate 2", painted, *data, false, assets::read_skate2_locations(world), places, list);
    } else std::puts("no Skate 2 data: its city is not checked");

    std::puts(failures ? "old city ambience: FAILED" : "old city ambience ok");
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
