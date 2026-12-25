// SPDX-License-Identifier: GPL-3.0-only
// ==== Better Party Play ==== "Press A to Start" in a 1-Up, on the game's own host (party_play_host.hpp) with the retail graph from the
// player's db.big: the ready screen comes before EVERY run, the ones after a round reset (LB + D-pad Up) too (research/PARTY_PLAY.md
// section 30). No viewer, no rendering, no game data written.
//   skate3_party_host_tests <db.big>
#define SKATE3_HAS_MISSIONS 1
#include "party_play_host.hpp"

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
    Game() {
        host.better = true;
        host.cutscenes = false;
        host.min_players = 1;
        host.teleport = [this](const pp::Matrix& m, bool) { at = {m[12], m[13], m[14]}; return true; };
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
    void press_a() { host.context().results.dialog.clear(); host.post("hudcomplete"); } // main.cpp's answer to A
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
            for (int i = 0; i < 1200; ++i) g.tick();
            check(g.host.ready_held() && g.host.runtime().state() == "countdown", tag + "the run waits for A");
            g.press_a();
            const int counted = g.ticks_to_run();
            check(counted > 0 && (countdown ? counted >= 150 : counted <= 60), tag + "A starts the run (" + std::to_string(counted) + " updates)");
            // the reported fault (user 2026-12-25): after LB + D-pad Up the run started without the screen, unlike every other game
            for (const int into : {30, 5}) {
                for (int i = 0; i < into; ++i) g.tick();
                check(g.reset(), tag + "round reset " + std::to_string(into) + " updates into the run");
                expect_screen(g, first, tag + "the ready screen after the round reset ");
                for (int i = 0; i < 1200; ++i) g.tick(); // longer than the reset's own time limit
                check(g.host.ready_held(), tag + "the reset run waits for A");
                g.press_a();
                const int again = g.ticks_to_run();
                check(again > 0 && (countdown ? again >= 150 : again <= 75), tag + "A starts the reset run (" + std::to_string(again) + " updates)");
                g.tick();
                check(!g.host.fast_resetting(), tag + "the reset is over once the run plays");
            }
            expect_screen(g, players == 1 ? 1 : 3 - first, tag + "the ready screen before the next run ");
            // the pause menu's Restart Challenge (main.cpp's "restart" row), in the middle of a run
            g.press_a();
            check(g.ticks_to_run() > 0, tag + "the next run plays");
            g.host.reset_round_plan();
            g.host.post("restartchallenge");
            expect_screen(g, 0, tag + "the ready screen after Restart Challenge ");
            // a demo recorded before 2026-12-25: no screen after a reset (its file has no A there), the next run's as ever
            g.host.ready_1up_reset = false;
            g.press_a();
            check(g.ticks_to_run() > 0 && g.reset() && g.next() == "run" && g.next() == "ready", tag + "an older demo's resets stay without the screen");
            g.host.ready_1up_reset = true;
            // the switch Off: no screen, after a reset neither
            g.host.ready_1up = false;
            g.host.restart();
            check(g.next() == "run" && g.reset() && g.next() == "run", tag + "Press A to Start off: no ready screen");
        }
    }
    std::cout << (failures ? "FAILURES " + std::to_string(failures) : std::string("ALL PASSED")) << '\n';
    return failures ? 1 : 0;
}
