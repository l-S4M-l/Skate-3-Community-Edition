// SPDX-License-Identifier: GPL-3.0-only
// ==== Better Party Play ==== "Press A to Start" in a 1-Up, on the game's own host (party_play_host.hpp) with the retail graph from the
// player's db.big: the ready screen comes before EVERY run, the ones after a round reset (LB + D-pad Up) too (research/PARTY_PLAY.md
// section 30), the switches a re-run demo pins (party_play_flags.hpp), and every turn's placement. No viewer, no rendering, no game
// data written.
//   skate3_party_host_tests <db.big>
#define SKATE3_HAS_MISSIONS 1
#include "challenge_packs_online.hpp"
#include "party_play_flags.hpp"
#include "party_play_host.hpp"

#include <initializer_list>
#include <iostream>

namespace pp = party_play;
namespace tw = party_play::tweaks;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::cout << (ok ? "PASS " : "FAIL ") << what << '\n';
    if (!ok) ++failures;
}

struct Game {
    pp::Host host;
    std::array<float, 3> at{};
    int placed = 0; // how often he was put on a spot
    Game() {
        host.better = true;
        host.cutscenes = false;
        host.min_players = 1;
        host.teleport = [this](const pp::Matrix& m, bool) { at = {m[12], m[13], m[14]}; ++placed; return true; };
    }
    void tick() {
        pp::Tick t;
        t.position = at;
        t.valid = true;
        host.tick(t);
        host.log.clear();
    }
    // Ticks until the ready screen is up ("ready") or a run plays without one ("run"); "" when neither comes.
    std::string next(int limit = 6000) {
        const bool playing = tw::in_play(host.runtime());
        bool left = !playing; // a run going on: its end first
        for (int i = 0; i < limit; ++i) {
            tick();
            if (host.ready_held()) return "ready";
            if (!tw::in_play(host.runtime())) left = true;
            else if (left) return "run";
        }
        return {};
    }
    std::string screen() { return std::to_string(host.context().results.press_a_round) + "/" + std::to_string(host.context().results.press_a_player); }
    // main.cpp's answer to A; false: the screen does not take it yet
    bool press_a() {
        if (!host.ready_takes_a()) return false;
        host.context().results.dialog.clear();
        host.post("hudcomplete");
        return true;
    }
    void answer() { while (!press_a()) tick(); }
    int ticks_to_run(int limit = 600) {
        for (int i = 1; i <= limit; ++i) { tick(); if (tw::in_play(host.runtime())) return i; }
        return -1;
    }
    bool reset() { // main.cpp's LB + D-pad Up in a 1-Up
        if (!tw::retry_turn(host.runtime(), host.context())) return false;
        host.begin_fast_reset();
        return true;
    }
};
// The ready screen comes next, for round 1 and the player on show; `player` (1-based) when it has to be that one (0: the graph draws
// the first runner by lot).
void expect_screen(Game& g, int player, const std::string& what) {
    const auto got = g.next();
    check(got == "ready" && g.screen() == "1/" + std::to_string(player ? player : g.host.shown() + 1) && (!player || g.host.shown() + 1 == player), what + (got == "ready" ? "(round / player " + g.screen() + ")" : "(none: \"" + got + "\")"));
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const std::filesystem::path db = argv[1];
    { // the pins of a re-run demo: by the file's age, and only for its own load
        const auto pins = [](const std::map<std::string, std::string>& header) {
            std::vector<std::string> text{"game", "retail", "map"};
            for (auto& flag : pp::demo_party_flags([&](const std::string& name) { const auto it = header.find(name); return it == header.end() ? nullptr : &it->second; }))
                text.insert(text.end(), {"--party-flag", flag});
            std::vector<const char*> args;
            for (const auto& t : text) args.push_back(t.c_str());
            return pp::party_pins(static_cast<int>(args.size()), args.data());
        };
        using Pins = std::map<std::string, bool>;
        const std::map<std::string, std::string> old{{"party_countdown", "0"}, {"party_press_a", "1"}};
        auto middle = old, now = old;
        middle["party_ready_1up"] = now["party_ready_1up"] = now["party_ready_1up_reset"] = "1";
        check(pins(old) == Pins{{"countdown", false}, {"press_a", true}, {"ready_1up", false}, {"ready_1up_reset", false}}, "a demo from before 2026-12-08: no 1-Up screens");
        check(pins(middle) == Pins{{"countdown", false}, {"press_a", true}, {"ready_1up", true}, {"ready_1up_reset", false}}, "a demo from before 2026-12-25: none after a reset");
        check(pins(now) == Pins{{"countdown", false}, {"press_a", true}, {"ready_1up", true}, {"ready_1up_reset", true}}, "a demo of today: all of them");
        auto theirs = now;
        theirs["party_cutscenes"] = "1";
        theirs["party_barrier_break"] = "0";
        check(pins(theirs).at("cutscenes") && !pins(theirs).at("barrier_break"), "the recording's cutscenes and barrier break, not this player's");
        const char* own[] = {"game", "retail", "map", "--party-play", "1up_univ_01:player"};
        check(pp::party_pins(5, own).empty(), "the player's own game after it: no pins");
    }
    { // every turn puts him on its start, once, also when he never left it: he can have turned round there, and the next turn began that way
        Game g;
        const auto runs = [&](const std::string& what) {
            const bool run = g.next() == "run";
            check(run && g.placed == 1, what + " (" + std::to_string(g.placed) + ")");
            g.placed = 0;
        };
        if (!g.host.start(db, {}, db.parent_path().parent_path() / "content", "1up_univ_01", {"player"})) check(false, "1up_univ_01 starts: " + g.host.error);
        else {
            runs("the first run: put on the start once");
            runs("the next one, he stood still all run: put there again");
            check(g.reset(), "a round reset");
            runs("after it: once, not again as the run starts");
        }
    }
    { // ghost seconds: a pack's Session Spot, manual map and revert map end with the timer, or 2 s after it, the last run too
        namespace cp = skate3::viewer::challenge_packs;
        for (const std::string type : {"session_spot", "manual_spot", "spot_battle", "1up"}) {
            std::array<std::vector<int>, 2> runs;
            std::array<std::string, 2> keys;
            for (const bool ghost : {false, true}) {
                std::vector<std::string> problems;
                cp::Pack pack;
                pack.challenges = cp::parse(R"({"format": 1, "groups": [{"challenges": [{"id": "g", "world": "DIST_University", "time_limit": 5, "type": ")" + type +
                                                R"(", "start": {"position": [0, 0, 0]})" + (ghost ? R"(, "ghost_seconds": true)" : "") + "}]}]}", "P", problems);
                keys[ghost] = cp::online_rules(pack, pack.challenges.at(0));
                if (type == "1up") continue;
                Game g;
                g.host.customs = {cp::custom_of(pack.challenges[0])};
                if (!g.host.start(db, {}, db.parent_path().parent_path() / "content", "cc_g", {"player"})) { check(false, type + " starts: " + g.host.error); break; }
                int in_run = 0;
                for (int i = 0; i < 20000 && !g.host.finished(); ++i) {
                    g.tick();
                    if (g.host.context().results.dialog == "press_a") g.press_a();
                    if (tw::in_play(g.host.runtime())) ++in_run;
                    else if (in_run) runs[ghost].push_back(std::exchange(in_run, 0));
                }
            }
            check((keys[0] == keys[1]) == (type == "1up"), type + ": players with and without ghost seconds " + (type == "1up" ? "meet (it has none)" : "do not meet online"));
            if (type == "1up") continue;
            std::string said;
            bool right = runs[0].size() >= 2 && runs[0].size() == runs[1].size();
            for (const int ghost : {0, 1})
                for (const int run : runs[ghost]) {
                    right = right && std::abs(run - (ghost ? 420 : 300)) <= 3;
                    said += (ghost ? " +" : " ") + std::to_string(run);
                }
            check(right, type + ": a 5 s turn without / with ghost seconds," + said + " updates");
        }
    }
    for (const int players : {1, 2}) {
        Game g;
        g.host.ready_1up = true;
        const std::vector<std::string> pros = players == 1 ? std::vector<std::string>{"player"} : std::vector<std::string>{"player", "mike_carroll"};
        if (!g.host.start(db, {}, db.parent_path().parent_path() / "content", "1up_univ_01", pros)) {
            check(false, "1up_univ_01 starts: " + g.host.error);
            continue;
        }
        for (const bool countdown : {false, true}) {
            const std::string tag = std::to_string(players) + " player(s), 3-2-1 " + (countdown ? "on" : "off") + ": ";
            g.host.countdown = countdown;
            g.host.ready_1up = true;
            g.host.restart();
            expect_screen(g, 0, tag + "the ready screen before the first run ");
            const int first = g.host.shown() + 1;
            // the user's own A, a push: 0, 21, 24, 25, 30 and 37 updates after the screen came up (their demos): it stays up
            bool stays = true;
            for (int i = 0; i < 45; ++i) { // (0.75 s; not tweaks::kReadyGuardUpdates: a shorter guard has to fail here)
                if (i == 0 || i == 21 || i == 24 || i == 25 || i == 30 || i == 37) stays = stays && !g.press_a() && g.host.ready_held();
                g.tick();
            }
            check(stays && g.host.ready_held(), tag + "a push does not close the first screen");
            check(g.host.ready_takes_a(), tag + "the next A does, 0.75 s after it came up");
            for (int i = 0; i < 1200; ++i) g.tick();
            check(g.host.ready_held() && g.host.runtime().state() == "countdown", tag + "the run waits for A");
            g.answer();
            const int counted = g.ticks_to_run();
            check(counted > 0 && (countdown ? counted >= 150 : counted <= 60), tag + "A starts the run (" + std::to_string(counted) + " updates)");
            // the reported fault (user 2026-12-25): after LB + D-pad Up the run started without the screen, unlike every other game
            for (const auto& [into, wait] : {std::pair{30, 100}, std::pair{5, 1200}}) { // A soon (the reset still on), and after its own limit
                for (int i = 0; i < into; ++i) g.tick();
                check(g.reset(), tag + "round reset " + std::to_string(into) + " updates into the run");
                expect_screen(g, first, tag + "the ready screen after the round reset ");
                check(g.host.ready_takes_a(), tag + "after a reset A counts at once");
                for (int i = 0; i < wait; ++i) g.tick();
                check(g.host.ready_held() && g.host.fast_resetting(), tag + "the reset run waits for A, its setup too");
                g.answer();
                const int again = g.ticks_to_run();
                check(again > 0 && (countdown ? again >= 150 : again <= 75), tag + "A starts the reset run (" + std::to_string(again) + " updates)");
                g.tick();
                check(!g.host.fast_resetting(), tag + "the reset is over once the run plays");
            }
            expect_screen(g, players == 1 ? 1 : 3 - first, tag + "the ready screen before the next run ");
            // the pause menu's Restart Challenge (main.cpp's "restart" row), in the middle of a run
            g.answer();
            check(g.ticks_to_run() > 0, tag + "the next run plays");
            g.host.reset_round_plan();
            g.host.post("restartchallenge");
            expect_screen(g, 0, tag + "the ready screen after Restart Challenge ");
            // a demo recorded before 2026-12-25: no screen after a reset (its file has no A there), the next run's as ever
            g.host.ready_1up_reset = false;
            g.answer();
            check(g.ticks_to_run() > 0 && g.reset() && g.next() == "run" && g.next() == "ready", tag + "an older demo's resets stay without the screen");
            g.host.ready_1up_reset = true;
            // switched Off and On again while the party runs (the pause menu): from the next run on
            g.answer();
            check(g.ticks_to_run() > 0, tag + "a run plays");
            g.host.ready_1up = false;
            check(g.reset() && g.next() == "run", tag + "switched off in a run: the next one starts without the screen");
            check(g.reset() && !g.host.ready_held(), tag + "a reset with it off");
            while (g.host.runtime().state() != "countdown") g.tick();
            g.host.ready_1up = true;
            check(g.next() == "run", tag + "switched on in a countdown: that run is not stopped");
            check(g.next() == "ready", tag + "and the next one has the screen again");
            // the switch Off: no screen, after a reset neither
            g.host.ready_1up = false;
            g.host.restart();
            check(g.next() == "run" && g.reset() && g.next() == "run", tag + "Press A to Start off: no ready screen");
        }
    }
    std::cout << (failures ? "FAILURES " + std::to_string(failures) : std::string("ALL PASSED")) << '\n';
    return failures ? 1 : 0;
}
