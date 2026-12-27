// SPDX-License-Identifier: GPL-3.0-only
// ==== Leaderboards: demos ==== a run of SKATE.RECORDS and its demo as the PB book's rival (record_demo.hpp): its session, its ticks, its file.
#include "record_demo.hpp"

#include <iostream>
#include <optional>
#include <string>

using skate3::replay::demo::File;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::cout << "FAILED: " << what << '\n'; ++failures; }
}

// Three runs, from ticks 100, 500 and 900, whose score bars end on 50, 7,790 and 20; the clip shows ticks 500 to 1200.
static File demo(const std::string& spot) {
    File f;
    f.header.map = "DLC_Plaza.skate";
    if (!spot.empty()) f.header.set("spot", spot);
    f.header.clip = {500, 1200};
    for (const auto& [at, score] : {std::pair{100u, "50"}, std::pair{500u, "7,790"}, std::pair{900u, "20"}}) {
        f.notes.push_back({at - 1u, "hud_count", "0"});
        f.notes.push_back({at, "hud_timer", "t|10|1|0"});
        f.notes.push_back({at, "hold", "0"});
        f.notes.push_back({at + 150u, "hud_dpo", std::string("1|") + score + "|7,790|ID_COMMON_SCORE|0|1"});
        f.notes.push_back({at + 300u, "hud_timer", "-"});
        f.notes.push_back({at + 310u, "hold", "1"});
    }
    f.notes.push_back({1150, "hold", "0"}); // (let go with no timer: no run)
    return f;
}
static std::string why(const File& f) {
    try { (void)record_demo::rival(f, "x.s3demo", "No Escape", "Bob", 1); } catch (const std::exception& e) { return e.what(); }
    return {};
}

int main() {
    const auto f = demo("online|cc_s2c_no_escape|Session Spot|No Escape|");
    const auto r = record_demo::rival(f, "a/No Escape.s3demo", "No Escape", "Bob", 7791);
    check(r.session.key == "online|cc_s2c_no_escape|DLC_Plaza" && r.session.title == "No Escape" && r.session.type == "Session Spot" && r.session.map == "DLC_Plaza.skate", "the challenge it was on");
    check(r.run.player == "Bob" && r.run.value == 7791 && r.run.demo == "a/No Escape.s3demo", "whose run it is");
    check(r.run.demo_from == 500 && r.run.demo_to == 900, "the run with that score, though another came after it (the bar cuts a fraction)");
    check(record_demo::run_ticks(f, 123456) == std::pair<std::int64_t, std::int64_t>{900, 1200}, "no such score: the clip's last run");
    check(record_demo::run_ticks(f, 50) == std::pair<std::int64_t, std::int64_t>{900, 1200}, "a run before the clip is not shown by it");
    auto bare = f;
    bare.notes.clear();
    check(record_demo::run_ticks(bare, 7791) == std::pair<std::int64_t, std::int64_t>{500, 1200}, "no round events: the clip");

    const auto up = record_demo::rival(demo("party|1up_univ_01|1-Up|Aletown 1-Up|"), "x", "Aletown 1-Up (Round 3)", "Mia", 5);
    check(up.session.key == "party|1up_univ_01|DLC_Plaza|round 3" && up.session.title == "Aletown 1-Up Round 3", "a 1-Up's round is its own session");
    auto older = demo("party|1up_univ_01|1-Up|Aletown 1-Up|"); // ==== skate 1 / 2 physics ====
    older.header.set("physics_set", "skate2");
    const auto on_skate2 = record_demo::rival(older, "x", "Aletown 1-Up (Round 3)", "Mia", 5);
    check(on_skate2.session.key == up.session.key + "|skate2 physics" && on_skate2.session.title == "Aletown 1-Up Round 3 (Skate 2 physics)", "a run on Skate 2 physics is never compared with Skate 3 runs");
    older.header.set("physics_set", "skate9");
    check(!why(older).empty(), "physics this version does not know: nothing to compare");
    check(!why(demo("")).empty() && !why(demo("career")).empty() && !why(demo("party||x|y|")).empty() && why(f).empty(), "a demo of free skate or the career is on no challenge");

    check(record_demo::file_name("Observe This! (Round 1)", 7791, "Bob", 1468) == "Observe This! (Round 1) 7791 Bob #1468.s3demo", "its file");
    check(record_demo::file_name("..\\..\\a/b:c", 1, "\xc3\xa9<x>\n|", 2) == "....abc 1 x #2.s3demo", "the site's words cannot name another folder");
    std::cout << (failures ? "record_demo FAILED\n" : "record_demo ok\n");
    return failures ? 1 : 0;
}
