// SPDX-License-Identifier: GPL-3.0-only
// ==== demo score ==== Validate's score check (demo_score.hpp): a real run passes, an edited score does not.
#include "demo_score.hpp"

#include <iostream>

using demo_hud::Note;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::cout << "FAILED: " << what << '\n'; ++failures; }
}

// A run of 400 ticks: a combo of 439 landed at tick 100, one of 66 at tick 200 (the bar: 439, then 505).
static online_hud::Record at(std::uint64_t tick) {
    online_hud::Record r;
    if (tick >= 100) { r.finished_score = 439; r.finished_tricks = 2; r.counts[online_hud::sequence_completed] = 1; }
    if (tick >= 200) { r.finished_score = 66; r.finished_tricks = 1; r.counts[online_hud::sequence_completed] = 2; }
    if (tick >= 150 && tick < 200) r.hud_score = 66;
    return r;
}
static std::vector<Note> recorded() {
    std::vector<Note> notes{{0, "hud_dpo", "1|0|61 pts|#S4M|0|1"}};
    demo_hud::Recorder recorder;
    for (std::uint64_t t = 0; t < 400; ++t) {
        if (t == 101) notes.push_back({t, "hud_dpo", "1|439|61 pts|#S4M|0|1"});
        if (t == 205) notes.push_back({t, "hud_dpo", "1|505|61 pts|#S4M|0|1"});
        recorder.trick(at(t), [&](std::string kind, std::string value) { notes.push_back({t, std::move(kind), std::move(value)}); });
    }
    return notes;
}
static demo_hud::ScoreCheck run(const std::vector<Note>& notes, std::uint64_t counts_from = 0, std::uint64_t first = 0) {
    demo_hud::ScoreCheck c;
    for (std::uint64_t t = first; t < 400; ++t) {
        auto now = at(t);
        now.counts[online_hud::sequence_completed] += 7; // (the counters run on from wherever the re-run began)
        if (first > 100 && t < 200) now.finished_score = now.finished_tricks = 0; // (nor does it know a combo from before that)
        c.tick(notes, t, t >= counts_from, now);
    }
    return c;
}
static std::vector<Note> with(std::vector<Note> notes, const std::string& kind, const std::string& from, const std::string& to) {
    for (auto& n : notes)
        if (const auto found = n.value.find(from); n.kind == kind && found != std::string::npos) n.value.replace(found, from.size(), to);
    return notes;
}

int main() {
    const auto notes = recorded();
    const auto good = run(notes);
    check(good.problem().empty() && good.verdict() == ", score 505 as recorded", "a real run's score");
    check(run(notes, 90, 60).verdict() == ", score 505 as recorded", "the same from a teleport");
    check(run(notes, 150, 120).problem().empty(), "from a teleport with a combo landed before it");
    const auto late = run(notes, 150);
    check(late.problem().empty() && late.verdict().find("439 of it from before the run") != std::string::npos, "a clip that begins with a score on the bar says so");

    const auto bar = run(with(notes, "hud_dpo", "505", "905"));
    check(bar.problem_tick() == 205 && bar.problem().find("439 to 905") != std::string::npos, "an edited score bar");
    check(run(with(notes, "hud_trick", "8=42", "8=43")).problem_tick() == 150, "an edited combo score");
    auto stripped = notes;
    std::erase_if(stripped, [](const Note& n) { return n.kind == "hud_trick"; });
    check(!run(stripped).problem().empty(), "a score bar with the combos taken out");

    // online, another player's turn: the bar is theirs while this skater is held; the same steps in a turn of one's own are not
    std::vector<Note> theirs{{0, "online", "1"}, {0, "hold", "1"}, {0, "hud_dpo", "1|0|0|ID_COMMON_SCORE|0|1"}, {300, "hud_dpo", "1|9,000|9,000|ID_COMMON_SCORE|0|1"}};
    check(run(theirs).problem().empty(), "another player's turn online");
    theirs[1].value = "0";
    check(!run(theirs).problem().empty(), "the same bar in the player's own turn");

    check(run({}).problem().empty() && run({}).verdict() == ", no score in the file", "an older file keeps no score");
    const auto timed = with(with(notes, "hud_dpo", "439", "0:12.34"), "hud_dpo", "505", "12.5 m");
    check(run(timed).problem().empty(), "a time or a distance on the bar is not a score");

    std::cout << (failures ? "demo score: failures\n" : "demo score: all passed\n");
    return failures ? 1 : 0;
}
