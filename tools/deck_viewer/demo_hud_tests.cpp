// SPDX-License-Identifier: GPL-3.0-only
// The replay's trick display (demo_hud.hpp): scrubbing shows what playing up to the same tick shows. The movie keeps its own list of
// the line's tricks and the last score it showed, so a stand-in keeps both: a trick event adds its name, the sequence's end clears the
// names, and the score's number stays (fading) as the bank takes the record's to 0.
#include "demo_hud.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)

struct Shown {
    std::vector<std::uint64_t> names; // oldest first, the newest may still be renamed by spins
    std::uint32_t score = 0;
    double clock = 0.0;
    void restart() { names.clear(); score = 0; clock = 0.0; }
    std::pair<std::vector<std::uint64_t>, std::uint32_t> state() const { return {names, score}; }
    void step(const online_hud::Step& s) {
        if (s.record.hud_score) score = s.record.hud_score;
        const auto named = s.record.trick_key * 100 + static_cast<std::uint64_t>(s.record.spins);
        if (s.events[online_hud::sequence_completed]) names.clear();
        if (s.events[online_hud::trick]) names.push_back(named);
        else if (!names.empty()) names.back() = named; // CurrentTrickModified
    }
};

void show(Shown& shown, const demo_hud::TrickPlayer::Feed& feed) {
    demo_hud::apply(feed, [&] { shown.restart(); }, [&](const online_hud::Step& s) { shown.step(s); },
                    [&](double seconds) { shown.clock += seconds; });
}

// A ride: nothing, then one line (a trick that is spun in the air, a long grind, a third trick), its end, a second line.
std::vector<online_hud::Record> ride() {
    std::vector<online_hud::Record> out;
    online_hud::Record r;
    for (std::uint64_t tick = 0; tick < 2000; ++tick) {
        if (tick == 100) ++r.counts[online_hud::sequence_begun], ++r.counts[online_hud::trick], r.trick_key = 1, r.hud_score = 100;
        if (tick == 130) r.spins = 1;
        if (tick == 200) ++r.counts[online_hud::trick], r.trick_key = 2, r.spins = 0;
        if (tick > 200 && tick < 900) ++r.hud_score; // the grind's score runs up every tick
        if (tick == 900) ++r.counts[online_hud::trick], r.trick_key = 3;
        if (tick == 950) r.hud_score = 77; // the landing's grade changes the score a while before the bank
        if (tick == 1000) ++r.counts[online_hud::sequence_completed], r.hud_score = 0, r.line_score = 900;
        if (tick == 1500) ++r.counts[online_hud::sequence_begun], ++r.counts[online_hud::trick], r.trick_key = 4, r.hud_score = 50;
        out.push_back(r);
    }
    return out;
}

} // namespace

int main() {
    const auto records = ride();
    std::vector<demo_hud::Note> notes;
    demo_hud::Recorder recorder;
    for (std::uint64_t tick = 0; tick < records.size(); ++tick)
        recorder.trick(records[tick], [&](std::string kind, std::string value) { notes.push_back({tick, std::move(kind), std::move(value)}); });

    // what playing forward shows at each tick
    std::vector<std::pair<std::vector<std::uint64_t>, std::uint32_t>> played;
    {
        demo_hud::TrickPlayer player;
        Shown shown;
        for (std::uint64_t tick = 0; tick < records.size(); ++tick) {
            show(shown, player.seek(1, notes, tick));
            played.push_back(shown.state());
        }
    }
    CHECK((played[950].first == std::vector<std::uint64_t>{101, 200, 300}));
    CHECK(played[1200].first.empty() && played[1200].second == 77);
    CHECK((played[1600].first == std::vector<std::uint64_t>{400}));

    // scrubbing back a few ticks at a time (the pad), then far jumps both ways: the same, with no name twice
    demo_hud::TrickPlayer player;
    Shown shown;
    std::size_t longest = 0;
    const auto at = [&](std::uint64_t tick) {
        const auto feed = player.seek(1, notes, tick);
        longest = std::max(longest, feed.steps.size());
        show(shown, feed);
        if (shown.state() != played[tick]) std::printf("tick %d\n", static_cast<int>(tick));
        CHECK(shown.state() == played[tick]);
    };
    for (int tick = 1999; tick >= 0; tick -= 6) at(static_cast<std::uint64_t>(tick));
    for (const std::uint64_t tick : {950u, 110u, 1999u, 205u, 1001u, 60u, 899u}) at(tick);
    CHECK(longest < 100); // the grind's running score is not fed again tick by tick

    // the movie's clock passes as the ticks did (a name is where playing would have put it, not at the start of its intro)
    at(1999);
    at(230);
    CHECK(std::abs(shown.clock - 230 / 60.0) < 1e-9); // from the record before the line began (tick 0)
    at(1999);
    CHECK(shown.clock <= 2 * 4.0); // the two long still stretches of the second line, 4 s each at most

    // back between two notes (nothing new to feed): the movie cannot run backwards, so it starts over and ends at this tick's clock
    at(1400);
    const auto back = player.seek(1, notes, 1300);
    CHECK(back.reset && !back.steps.empty());
    show(shown, back);
    demo_hud::TrickPlayer fresh;
    Shown from_fresh;
    show(from_fresh, fresh.seek(1, notes, 1300));
    CHECK(shown.state() == from_fresh.state() && std::abs(shown.clock - from_fresh.clock) < 1e-9);
    CHECK(!player.seek(1, notes, 1300).reset); // standing still feeds nothing

    // ==== TAS HUD ==== the same over a record per tick
    const auto record = [&](std::uint64_t t) -> const online_hud::Record* { return t && t <= records.size() ? &records[t - 1] : nullptr; };
    std::optional<std::uint64_t> fed;
    Shown tas;
    for (const std::uint64_t tick : {951u, 945u, 939u, 205u, 2000u, 961u}) {
        show(tas, demo_hud::trick_feed(record, tick, fed));
        CHECK(tas.state() == played[tick - 1]);
    }
    std::printf("demo_hud_tests: ok\n");
    return 0;
}
