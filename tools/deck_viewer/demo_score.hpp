// SPDX-License-Identifier: GPL-3.0-only
// ==== demo score ==== HOST (Community Edition; research/DEMO_FILES.md "Validate checks the score"). User, 2026-12-26: "Add it" (Validate
// checked the skating only: an unsealed demo with an edited score still said Verified).
//
// A demo keeps the score as the HUD showed it (demo_hud.hpp): nothing of it is in the checksums. Two checks over the run's ticks:
//   - the trick display's score words of every tick are the ones the re-run's own scoring makes;
//   - each step up of the score bar (hud_dpo: Session Spot, Spot Battle, 1-Up) is a combo landed just before it. That needs no round, so it
//     holds where none runs (from a teleport, an online demo). Every step of 57 real demos did: 1 to 7 ticks after the landing.
// Online the bar shows whoever's turn it is: a step while the round holds this skater is another player's and says nothing.
// shortcut: the leaderboard's rows and the centre messages are not compared; the verdict names the score, so one that says otherwise shows.
#pragma once

#include "demo_hud.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace demo_hud {

class ScoreCheck {
public:
    // Tick `tick` has run again and the scoring says `now`. `counts`: a tick of the run, not of what came before it.
    void tick(std::span<const Note> notes, std::uint64_t tick, bool counts, const online_hud::Record& now) {
        const auto feed = trick_.seek(1, notes, tick);
        for (const auto& s : feed.steps) {
            recorded_ = s.record;
            if (!feed.reset && s.events[online_hud::sequence_completed]) landed_.push_back({tick, s.record.finished_score});
        }
        if (counts && recorded_ && problem_.empty()) {
            const auto differs = [&](const char* what, long long demo, long long run) {
                if (problem_.empty() && demo != run) fail(tick, std::string("the demo has ") + text(demo) + " " + what + ", this run makes " + text(run));
            };
            differs("on the combo", recorded_->hud_score, now.hud_score);
            if (!landed_.empty()) { // (from a teleport the re-run does not know the one from before it)
                differs("for the finished combo", recorded_->finished_score, now.finished_score);
                differs("tricks in the finished combo", recorded_->finished_tricks, now.finished_tricks);
            }
            differs("on the line", recorded_->line_score, now.line_score);
            differs("line points", recorded_->line_points, now.line_points);
            checked_ = true;
        }
        for (; next_ < notes.size() && notes[next_].tick <= tick; ++next_) {
            const auto& n = notes[next_];
            if (n.kind == "hold") held_ = n.value == "1";
            else if (n.kind == "online") online_ = n.value == "1";
            else if (n.kind == "hud_dpo") bar(n, counts);
        }
    }
    const std::string& problem() const { return problem_; }
    std::uint64_t problem_tick() const { return problem_tick_; }
    // For the verdict: what was checked.
    std::string verdict() const {
        if (!checked_) return ", no score in the file";
        if (!score_) return ", trick scores as recorded";
        return ", score " + text(*score_) + " as recorded" + (*score_ > 0 && base_ > 0 ? " (" + text(base_) + " of it from before the run, not checked)" : "");
    }

    // The bar's score; nullopt: hidden, or no points (a time, a distance).
    static std::optional<long long> points(const std::string& value) {
        const auto fields = split(value);
        std::string digits;
        for (const char c : field(fields, 1)) {
            if (c >= '0' && c <= '9') digits += c;
            else if (c != ',') return std::nullopt;
        }
        if (digits.empty() || digits.size() > 15) return std::nullopt;
        return std::atoll(digits.c_str());
    }

private:
    static constexpr std::uint64_t window = 60; // ticks from a landing to the bar
    static std::string text(long long v) { return sa::HudLeaderboardScreen::format_number(v); }
    void fail(std::uint64_t tick, std::string why) {
        if (!problem_.empty()) return;
        problem_ = std::move(why);
        problem_tick_ = tick;
    }
    void bar(const Note& n, bool counts) {
        const auto v = points(n.value);
        if (!v) return;
        const auto before = std::exchange(bar_, *v);
        if (!counts || *v == 0) { base_ = *v; return; }
        if (*v <= before) return;
        const auto about = [](long long a, long long b) { return std::abs(a - b) <= 1; }; // (the bar cuts the fraction off its total)
        long long all = 0;
        bool added = false, best = false;
        for (auto l = landed_.rbegin(); l != landed_.rend() && l->first + window >= n.tick; ++l) {
            all += l->second;
            added = added || about(*v - before, l->second) || about(*v - before, all);
            best = best || about(*v, l->second);
        }
        if (added || best) {
            if (best) base_ = 0;
            score_ = std::max(score_.value_or(0), *v);
        } else if (!(online_ && held_))
            fail(n.tick, "the score bar goes from " + text(before) + " to " + text(*v) + " with no combo of " + text(*v - before) + " landed there");
    }

    TrickPlayer trick_;
    std::optional<online_hud::Record> recorded_;
    std::vector<std::pair<std::uint64_t, long long>> landed_;
    std::size_t next_ = 0;
    long long bar_ = 0, base_ = 0; // the bar now; what it had before the run and still has
    std::optional<long long> score_;
    std::string problem_;
    std::uint64_t problem_tick_ = 0;
    bool held_ = false, online_ = false, checked_ = false;
};

} // namespace demo_hud
