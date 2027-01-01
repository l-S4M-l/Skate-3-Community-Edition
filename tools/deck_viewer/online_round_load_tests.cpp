// SPDX-License-Identifier: GPL-3.0-only
// ==== online load ==== An online round's data comes from what the game keeps (online_challenge.hpp Host::game_data): every load has to
// give what reading the files again gives, whatever ran before it. Each load path, each location and each volume, without rendering.
// And three games' round of a 1-Up that a player leaves (==== online turns kept ====).
//   skate3_online_round_load_tests <game data folder>      with the player's Skate 1 (SKATE1_DATA) one of its Spot Battles too
#include "party_play_host.hpp"
#include "online_challenge.hpp"
#include "skate1_party_play.hpp"
#include "skate3/assets/cas_sources.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <functional>
#include <iostream>

namespace fs = std::filesystem;
namespace sa = skate3::assets;
namespace sm = skate3::missions;
using online_challenge::Host;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::cout << (ok ? "PASS " : "FAIL ") << what << '\n';
    if (!ok) ++failures;
}

// The first location or volume the host has elsewhere than `want` (empty: all the same).
std::string difference(const Host& host, const sa::MissionSpatialIndex& want) {
    const sm::ChallengeGame& game = host;
    const auto same = [](const std::optional<std::array<float, 3>>& a, const sa::ParkRows& b) { return a && (*a)[0] == b[3][0] && (*a)[1] == b[3][1] && (*a)[2] == b[3][2]; };
    for (const auto& [name, location] : want.locations)
        if (!same(game.location_position(name), location.rows)) return "location " + name;
    for (const auto& [id, volume] : want.volumes) {
        char text[17];
        std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(id));
        if (!same(game.trigger_volume_centre(text), volume.rows)) return std::string("volume ") + text;
    }
    return want.locations.empty() || want.volumes.empty() ? "nothing to compare" : "";
}

// ==== online turns kept ==== a 1-Up of three games over their own facts, the second runner leaving in their run. `older` >= 0: that
// game does not say that it keeps the turns. The runners the games that stay saw, or what was wrong.
std::string leaver_turns(const std::function<bool(Host&)>& load, int older) {
    std::array<Host, 3> games;
    std::array<std::string, 3> order;
    std::array<std::uint64_t, 3> entry{};
    std::array<bool, 3> waits{};
    int left = -1;
    for (int i = 0; i < 3; ++i) {
        auto& game = games[static_cast<std::size_t>(i)];
        if (!load(game) || !game.begin({"A", "B", "C"}, i, 1234)) return "does not start: " + game.error;
    }
    const auto here = [&](std::size_t i) { return static_cast<int>(i) != left; };
    for (int tick = 0; tick < 60 * 60 * 5 && (left < 0 || order[left == 0 ? 1 : 0].size() < 5 || order[left == 2 ? 1 : 2].size() < 5); ++tick) {
        for (std::size_t i = 0; i < 3; ++i) {
            if (!here(i)) continue;
            auto& game = games[i];
            game.sim_tick({});
            if (game.take_sync_point()) waits[i] = true;
            for (auto& facts : game.take_outgoing()) {
                if (static_cast<int>(i) == older) facts.notes.votes.clear();
                for (std::size_t to = 0; to < 3; ++to)
                    if (to != i && here(to)) games[to].remote_facts(static_cast<int>(i), facts.tick, facts.stint, facts.notes, facts.data);
            }
        }
        bool all = true;
        for (std::size_t i = 0; i < 3; ++i) all = all && (!here(i) || waits[i]);
        for (std::size_t i = 0; all && i < 3; ++i) {
            if (here(i)) games[i].sync_released(static_cast<std::uint32_t>(tick));
            waits[i] = false;
        }
        for (std::size_t i = 0; i < 3; ++i) {
            auto& rt = games[i].runtime();
            if (!here(i) || rt.state() != "perform_run" || std::exchange(entry[i], rt.state_entries()) == rt.state_entries()) continue;
            const auto runner = rt.var("CurrentCompetitorIndex", 1);
            order[i] += runner ? std::to_string(static_cast<int>(runner->n)) : "?";
        }
        if (left < 0 && order[0].size() == 2) {
            left = order[0][1] - '1';
            for (std::size_t to = 0; to < 3; ++to)
                if (here(to)) games[to].player_left(left);
        }
    }
    const auto& a = order[left == 0 ? 1 : 0];
    const auto& b = order[left == 2 ? 1 : 2];
    return a == b ? a : "the games disagree: " + a + ", " + b;
}
} // namespace

int main(int argc, char** argv) try {
    if (argc < 2) return std::cerr << "usage: skate3_online_round_load_tests <game data folder>\n", 2;
    const fs::path data(argv[1]), db_big = data / "big" / "db.big", content = data / "content";
    std::vector<fs::path> packs;
    try { packs = sa::find_dlc_bigs(); } catch (const std::exception&) {}

    // ==== skate 1 / 2 physics ==== 53 Spot Battle, 9 Own the Spot, 32 1-Up, 51 Domination, 4 S.K.A.T.E.
    check(Host::scores_with_multiplier(53, true) && Host::scores_with_multiplier(9, true) && !Host::scores_with_multiplier(53, false) && !Host::scores_with_multiplier(9, false),
          "a Spot Battle has the multiplier on Skate 1's physics only");
    check(!Host::scores_with_multiplier(32, true) && !Host::scores_with_multiplier(51, true) && Host::scores_with_multiplier(4, true) && Host::scores_with_multiplier(4, false),
          "the other rounds score alike on every set");
    { // files that are not there: an error, and the next load reads the right ones
        Host host;
        check(!host.load(data / "none" / "db.big", packs, content, "ots_univ_04_ol") && !host.error.empty(), "no db.big: the load says so");
    }
    const auto read = [&](const std::string& challenge) { // what a round's load read from the files each time
        auto index = sa::load_mission_spatial_index(content, packs);
        sa::prefer_group_locations(index, content, challenge);
        sa::add_global_locators(index, content, packs);
        return index;
    };
    const auto round = [&](const std::string& challenge, const std::string& when) {
        Host host;
        const auto from = std::chrono::steady_clock::now();
        const bool loaded = host.load(db_big, packs, content, challenge);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
        check(loaded, challenge + " loads " + when + (loaded ? " (" + std::to_string(ms) + " ms)" : ": " + host.error));
        if (!loaded) return;
        const auto wrong = difference(host, read(challenge));
        check(wrong.empty(), challenge + " has its own places " + when + (wrong.empty() ? "" : ": " + wrong));
        check(host.begin({"A", "B"}, 0, 1234), challenge + " starts " + when);
    };
    round("ots_univ_04_ol", "first");
    const auto kept = Host::game_data(db_big, packs, content).get();
    round("ots_dwtn_10_ol", "after another");

    // a custom map's box moves the retail game's volumes and markers: in its own round only
    party_play::Host::Custom box;
    box.id = "test_box";
    box.area = box.start = box.wait = sa::ParkRows{{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {4321.f, 7.f, -1234.f}}};
    box.half = {5.f, 5.f, 5.f};
    for (const int type : {4, 53}) { // S.K.A.T.E., a Spot Battle
        box.type = type;
        const std::string what = "a custom box of type " + std::to_string(type);
        Host host;
        const bool loaded = host.load_custom(db_big, packs, content, box);
        check(loaded, what + " loads" + (loaded ? "" : ": " + host.error));
        const auto retail = party_play::Host::custom_template(*kept->db, box);
        if (!loaded || !retail) continue;
        auto want = sa::load_mission_spatial_index(content, packs);
        const auto self = party_play::Host::custom_data(kept->db->data(*retail), box);
        const auto placed = party_play::Host::place_custom(box, *self, retail->start_locator, want).first;
        const auto wrong = difference(host, want);
        check(!placed.empty() && wrong.empty(), what + " has its places" + (wrong.empty() ? "" : ": " + wrong));
        check(host.begin({"A", "B"}, 0, 1234), what + " starts");
        round("ots_univ_04_ol", "after " + what);
    }

    const auto one_up = [&](int older) { return leaver_turns([&](Host& host) { return host.load(db_big, packs, content, "1up_univ_01"); }, older); };
    const auto kept_turns = one_up(-1), own_turns = one_up(2);
    std::string want = kept_turns.substr(0, 2); // (the round's seed draws who starts)
    if (want.size() == 2) want += std::string(1, static_cast<char>('1' + '2' + '3' - want[0] - want[1]));
    if (want.size() == 3) want += {want[0], want[2]};
    check(want.size() == 5 && kept_turns == want, "a 1-Up's second runner leaves: the third goes next (" + kept_turns + ")");
    check(own_turns.size() >= 2 && want.starts_with(own_turns.substr(0, 2)) && own_turns != want, "with an older game in the round both play TU3's own turns (" + own_turns + ")");

    const auto& battles = party_play::skate1::battles();
    if (battles.empty()) std::cout << "no Skate 1 data: its battles not checked\n";
    else {
        const auto& battle = battles.front();
        Host host;
        const bool loaded = host.load_skate1(db_big, packs, std::string(party_play::skate1::prefix) + battle.id);
        check(loaded, "Skate 1's " + battle.id + " loads" + (loaded ? "" : ": " + host.error));
        if (loaded) {
            const auto wrong = difference(host, party_play::skate1::spatial(battle));
            check(wrong.empty(), "Skate 1's " + battle.id + " has its places" + (wrong.empty() ? "" : ": " + wrong));
            check(host.begin({"A", "B"}, 0, 1234), "Skate 1's " + battle.id + " starts");
        }
    }
    check(Host::game_data(db_big, packs, content).get() == kept, "the files were read once for all of them");
    if (!failures) std::cout << "ALL PASSED\n";
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL " << e.what() << '\n';
    return 1;
}
