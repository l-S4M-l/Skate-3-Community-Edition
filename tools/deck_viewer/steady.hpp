#pragma once
// SPDX-License-Identifier: GPL-3.0-only
// ==== steady ==== What other players send is drawn as it comes, and a view, a skater or a picture that goes to and fro many times a
// second would be a strobe light on this screen. Three flashes a second are held to be safe (WCAG 2.3.1); a flash is two turns.
#include <cmath>
#include <cstddef>
#include <deque>
#include <utility>
#include <vector>

class Steady {
public:
    // `most`: the turns a second that are shown; `parts`: how many of the numbers have to turn more often than that; `step`: less is no turn;
    // `jump`: more than this since the last frame is a turn whichever way it goes (a camera that cuts; INFINITY: what only flies off is none)
    explicit Steady(std::size_t most = 6, std::size_t parts = 1, float step = 1.f, float jump = 20.f) : most_(most), parts_(parts), step_(step), jump_(jump) {}
    // `at`: what is seen now, each number for itself (a turn: it goes back by more than a step, or jumps); `now`: seconds. False: not to be
    // shown now, from one turn too many within a second until two seconds after the last such second.
    bool operator()(const std::vector<float>& at, double now) {
        if (axes_.empty()) for (const float v : at) axes_.push_back({v, v});
        std::size_t flashing = 0;
        for (std::size_t k = 0; k < at.size(); ++k) {
            Axis& a = axes_[k];
            const float on = at[k] - a.tip;
            const bool jump = std::fabs(at[k] - std::exchange(a.last, at[k])) > jump_, turn = jump || on * a.way < -step_;
            if (turn || on * a.way > 0.f || (a.way == 0.f && std::fabs(on) > step_)) {
                a.tip = at[k];
                a.way = on < 0.f ? -1.f : 1.f;
            }
            if (turn) a.turns.push_back(now);
            if (a.turns.size() > most_) {
                if (now - a.turns.front() < 1.) a.until = now + 2.;
                a.turns.pop_front();
            }
            flashing += now < a.until;
        }
        return flashing < parts_;
    }

private:
    struct Axis {
        float tip, last, way = 0.f; // the furthest it has come the way it goes (1 or -1), and where it was a frame ago
        std::deque<double> turns;
        double until = -1.;
    };
    std::size_t most_, parts_;
    float step_, jump_;
    std::vector<Axis> axes_;
};
