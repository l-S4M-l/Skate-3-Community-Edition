#pragma once
// SPDX-License-Identifier: GPL-3.0-only
// ==== round pace ==== What a round believes of the other players' games (online_challenge.hpp), so that one that sends what no true game
// does neither rushes nor splits it.
#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

// One player's facts, by run and tick: each comes after the one before it (a game skips ticks after a stall, never back), and after the one
// that says it waits at a sync point the next is of a later base (ticks count from the sync points so far << 20). Any other would be in time
// for a slow game and too late for a fast one. Every game gets them in the same order, so all of them leave out the same ones.
class FactsOrder {
public:
    bool next(std::uint32_t stint, std::uint32_t tick, bool syncing) {
        const std::pair at{stint, tick};
        if (newest_ && (at <= *newest_ || (waits_ && stint == newest_->first && tick >> 20 == newest_->second >> 20))) return false;
        newest_ = at;
        waits_ = syncing;
        return true;
    }

private:
    std::optional<std::pair<std::uint32_t, std::uint32_t>> newest_;
    bool waits_ = false; // the newest one said it waits at a sync point
};

// How many ticks a game that is behind the others may make up: what its own clock lost (a hitch, a freeze as the round starts, a slower
// clock) and five seconds the others may have begun before it, which come back at three ticks a second. So their word alone never runs a
// round faster than about Online Speed does (61.5 ticks a second).
class OwnPace {
public:
    void tick(double seconds) { // a tick of its own, this long after the one before it
        lost_ += seconds * 60. - 1.; // (below zero too: of a slow frame's ticks the first has all of its time)
        if (lost_ < kSpare) lost_ = std::clamp(lost_ + seconds * 3., -60., kSpare);
    }
    bool hurry() { return lost_ >= 1. && (--lost_, true); } // one more?

private:
    static constexpr double kSpare = 300.;
    double lost_ = kSpare;
};
