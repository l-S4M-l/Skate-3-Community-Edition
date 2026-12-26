// SPDX-License-Identifier: GPL-3.0-only
// ==== old city emitters ==== The placed and the now-and-then sounds of Skate 1's and Skate 2's city (viewer/src/old_city_emitters.hpp) with
// the player's Skate 1 / Skate 2 (SKATE1_DATA / SKATE2_DATA; each skipped without it): the records at places of the game's own location table,
// a set of sounds for every painted area, and every bank played on the audio engine: heard, silent after its release, out of memory again.
// The engine's output is never opened: no sound is played.
//   skate3_old_city_emitters_tests [list]     `list`: every record with its nearest location, and every bank's level
#include "../../viewer/src/world_emitters.hpp"
#include "skate3/assets/rx2_world.hpp"
#include <cstdio>
#include <set>
using namespace skate3::viewer::audio;
namespace assets = skate3::assets;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) { if (!ok) ++failures, std::fprintf(stderr, "FAIL: %s\n", what.c_str()); }

struct Heard { const char* locator; const char* bank; }; // a placed sound that reaches a listener at the location
struct Area { const char* locator; const char* set; };
// Never heard in the old games either: their programs wait for another patch number than their row has (Freeway_Distant 155 for 154,
// Garbage_Dumps 196 for 195, arena_sports_1_right 119 for 120), or end on their first pass (car_alarm_dstant_suburb).
constexpr std::array<std::string_view, 1> kSkate1Silent{"Freeway_Distant"};
constexpr std::array<std::string_view, 3> kSkate2Silent{"Garbage_Dumps", "arena_sports_1_right", "car_alarm_dstant_suburb"};

void check_city(const std::string& game, const assets::Skate1ColourLayer& painted, const std::filesystem::path& data, bool skate1, std::size_t count,
                const std::vector<assets::Skate2Location>& locations, std::span<const Heard> heard, std::span<const Area> areas,
                std::span<const std::string_view> silent, bool list) {
    auto city = load_old_city_emitters(painted, data, skate1);
    std::printf("%s: %zu placed sounds, %zu painted tiles\n", game.c_str(), city.records.size(), city.regions.tiles.size());
    check(city.records.size() == count, game + ": " + std::to_string(count) + " placed sounds");
    std::map<std::string, std::int32_t> banks;
    for (const auto& r : city.records) {
        banks[r.bank] = r.patch;
        check(r.extent[0] > 0.f && r.extent[1] > 0.f && r.extent[2] > 0.f && r.core >= 0.f && r.core <= 1.f && r.volume >= 0.f && r.volume <= 1.f, game + ": a sensible " + r.bank);
        if (!list) continue;
        const auto distance = [&](const assets::Skate2Location& l) { return std::hypot(l.transform[12] - r.position[0], l.transform[13] - r.position[1], l.transform[14] - r.position[2]); };
        const auto nearest = std::ranges::min_element(locations, {}, distance);
        std::printf("  %-28s (%g, %g, %g) reach %g  %s %.0f m\n", r.bank.c_str(), r.position[0], r.position[1], r.position[2], r.extent[0], nearest->name.c_str(), distance(*nearest));
    }
    for (const auto& h : heard) {
        const auto* l = assets::find_skate2_location(locations, h.locator);
        check(l && std::ranges::any_of(city.records, [&](const EmitterRecord& r) { return r.bank == h.bank && emitter_reach(r, {l->transform[12], l->transform[13] + 1.5f, l->transform[14]}); }),
              game + ": " + h.bank + " is heard at " + h.locator);
    }
    for (const auto& a : areas) {
        const auto* l = assets::find_skate2_location(locations, a.locator);
        check(l && city.regions.key(l->transform[12], l->transform[14]) == assets::attrib_hash64(a.set), game + ": " + a.locator + " has the set " + a.set);
    }
    std::set<std::uint64_t> keys;
    for (const auto& tile : city.regions.tiles) for (const auto key : tile.keys) if (key) keys.insert(key);
    for (const auto key : keys) {
        const auto* set = city.db->find_collection(0x39A2DE0232912CE5ull, key);
        const auto sounds = set ? city.db->resolve_field(*set, 0x5CA06CA086D8F953ull) : std::nullopt;
        check(set != nullptr, game + ": every painted area has a set");
        if (!sounds || !sounds->value || !sounds->value->array) continue; // (a set may be empty: no such sounds there)
        for (const auto item : sounds->value->array->items) {
            const auto* row = city.db->find_collection(0xF0CEF367088EFFF8ull, (std::uint64_t(aems_detail::u32(item, 8)) << 32) | aems_detail::u32(item, 12));
            const auto bank = row ? city.db->resolve_field(*row, 0xBE88128A30BE926Eull) : std::nullopt;
            const auto patch = row ? city.db->resolve_field(*row, 0xC493ED34D1D32521ull) : std::nullopt;
            if (bank && bank->value && bank->value->is_text() && !bank->value->text().empty() && patch && patch->value)
                banks[std::filesystem::path(bank->value->text()).stem().string()] = patch->value->as_int32();
        }
    }

    auto& engine = rwac::AudioEngine::get();
    std::array<float, rwac::FRAME_SAMPLES * 2> block{};
    const auto render = [&](float seconds) { // the loudest sample of the time
        float peak = 0.f;
        for (int i = 0; i < static_cast<int>(seconds * rwac::SAMPLE_RATE / rwac::FRAME_SAMPLES); ++i) {
            { auto guard = engine.lock(); engine.render_stereo(block); }
            for (const float s : block) peak = std::max(peak, std::abs(s));
        }
        return peak;
    };
    std::size_t bytes = 0;
    for (const auto& [stem, patch] : banks) {
        while (city.banks->want(stem) == OldCityBanks::State::reading) Sleep(1);
        check(city.banks->want(stem) == OldCityBanks::State::ready, game + ": " + stem + ".abk is on the disc");
        if (city.banks->want(stem) != OldCityBanks::State::ready) continue;
        for (const auto& b : city.banks->aems().banks) if (b && b->name == stem + ".abk") bytes = std::max(bytes, b->file->size());
        float peak = 0.f;
        for (int post = 0; post < 12 && peak < 0.001f; ++post) { // (some programs toss a coin whether they play: the cinema, the stadium)
            AemsFlipPatch sound(city.banks->aems(), "c_emitter");
            std::array<std::int32_t, 28> w{};
            w[0] = w[1] = 32767; w[4] = 4096; w[5] = 25000; w[8] = patch;
            sound.post(w);
            for (int i = 0; i < 3 && peak < 0.001f; ++i) peak = std::max(peak, render(1.f));
            sound.release();
            render(0.1f);
        }
        for (int i = 0; i < 60 && city.banks->loaded(); ++i) { render(1.f); city.banks->keep_only({}); }
        const float after = render(0.1f);
        if (list) std::printf("  %-28s patch %3d peak %.3f\n", stem.c_str(), patch, peak);
        check((peak >= 0.001f) != (std::ranges::find(silent, stem) != silent.end()), game + ": " + stem + (peak >= 0.001f ? " is not silent" : " is heard"));
        check(city.banks->loaded() == 0 && after < 1e-4f, game + ": " + stem + " is silent and unloaded after its release");
    }
    { // a loop: silent while the game is paused, on again after it, and gone with the map
        const std::string hum = skate1 ? "transformer_small" : "transformer_small_1";
        while (city.banks->want(hum) == OldCityBanks::State::reading) Sleep(1);
        {
            AemsFlipPatch sound(city.banks->aems(), "c_emitter");
            std::array<std::int32_t, 28> w{};
            w[0] = w[1] = 32767; w[4] = 4096; w[5] = 25000; w[8] = banks.at(hum);
            sound.post(w);
            check(render(1.f) > 0.001f, game + ": " + hum + " hums");
            engine.set_world_open(false);
            render(0.2f);
            check(render(0.5f) == 0.f, game + ": a pause silences it");
            engine.set_world_open(true);
            check(render(0.5f) > 0.001f, game + ": it is back after the pause");
        }
        city.banks.reset(); // the map is left while its last tail still plays
        render(0.1f);
        check(render(0.5f) < 1e-4f, game + ": nothing is heard once the map is left");
    }
    std::printf("  %zu banks, the largest %zu KB\n", banks.size(), bytes / 1024);
}
} // namespace

int main(int argc, char** argv) try {
    const bool list = argc > 1 && std::string_view(argv[1]) == "list";
    if (const auto data = assets::find_skate1_data()) {
        assets::Skate1ColourLayer painted(assets::kOldCityEmitterLayer);
        assets::visit_skate1_world(*data, [&](const assets::AtocRecord& record, std::span<const std::uint8_t> bytes) {
            if (record.asset_type == assets::kAtocSimulation) painted.add_arena(bytes);
        });
        static constexpr Heard heard[]{{"suburbs_subway1001_spawn", "Subway_Trains"}, {"Financial_subway1001_spawn", "Subway_Trains"},
                                       {"Old_Town_subway1002_spawn", "Subway_Trains"}, {"Z_PJMansion", "trees_rustles"}};
        static constexpr Area areas[]{{"Z_MegaPark", "megapark"}, {"Z_Library", "entertainment"}};
        check_city("Skate 1", painted, *data, true, 119, assets::read_skate1_locations(*data), heard, areas, kSkate1Silent, list);
    } else std::puts("no Skate 1 data: its city is not checked");
    if (const auto data = assets::find_skate2_data()) {
        assets::Skate1ColourLayer painted(assets::kOldCityEmitterLayer);
        assets::WorldArchive world(assets::skate2_world_location(*data));
        world.for_each_asset("Sim", 0, [&](const assets::StreamAsset& asset) { painted.add_arena(asset.data); }, false);
        static constexpr Heard heard[]{{"F_OT_Cathedral", "church_bell_1"}, {"DT_16_SubMCZ_B_Cap_Locator", "clock_bell"}, {"locator71", "boat_noises_1"},
                                       {"F_WF_StadiumInterior", "arena_sports_1_left"}};
        static constexpr Area areas[]{{"F_WF_ShipPool", "e_wf_shore"}, {"F_SH_Soho", "t_ur_soho"}, {"F_OT_Cathedral", "e_old_town"}, {"F_PJ_Slappys", "e_back_alley_pete"}};
        check_city("Skate 2", painted, *data, false, 633, assets::read_skate2_locations(world), heard, areas, kSkate2Silent, list);
    } else std::puts("no Skate 2 data: its city is not checked");
    std::puts(failures ? "old city emitters: FAILED" : "old city emitters ok");
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
