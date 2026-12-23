// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== skate 1 / 2 physics ==== Which game's physics a run gets, and what to say when it cannot (research/PHYSICS_SET_OPTION.md).
// The rules only: main.cpp hands in what this PC has.
#include "skate3/physics_set.hpp"
#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace physics_choice {

using skate3::PhysicsSet;

// The sets whose physics are in this build. Each of the other two is switched on here once its physics are in, nowhere else.
inline constexpr bool in_this_build(PhysicsSet set) { return set == PhysicsSet::skate3; }

inline std::string name(PhysicsSet set) { return set == PhysicsSet::skate2 ? "Skate 2" : set == PhysicsSet::skate1 ? "Skate 1" : "Skate 3"; }

// What this game can run on this PC, by PhysicsSet's numbers: the physics are in the build, and the player's own copy is found.
struct Here {
    std::array<bool, 3> built{true, in_this_build(PhysicsSet::skate2), in_this_build(PhysicsSet::skate1)};
    std::array<bool, 3> files{true, false, false};
    std::array<std::string, 3> trouble{}; // a copy that is found but cannot be used: why (physics_data::problem)
    bool can_run(PhysicsSet set) const { const auto i = static_cast<std::size_t>(set); return i < built.size() && built[i] && files[i] && trouble[i].empty(); }
    std::string missing(PhysicsSet set) const { // empty: nothing
        const auto i = static_cast<std::size_t>(set);
        return !built[i] ? name(set) + " physics are not in this version yet"
             : !files[i] ? name(set) + " physics need your " + name(set) + " game files (the launcher's settings)"
             : trouble[i].ends_with('.') ? trouble[i].substr(0, trouble[i].size() - 1) : trouble[i]; // (the callers put the full stop)
    }
    // The Physics row: the next set that can run (direction -1 / +1; Skate 3 always can), and the line about the ones that cannot.
    PhysicsSet step(PhysicsSet now, int direction) const {
        int i = static_cast<int>(now);
        do i = (i + direction + 3) % 3; while (!can_run(static_cast<PhysicsSet>(i)));
        return static_cast<PhysicsSet>(i);
    }
    std::string menu_note(PhysicsSet now) const { // now: the set the row shows
        const auto two = missing(PhysicsSet::skate2), one = missing(PhysicsSet::skate1);
        if (now != PhysicsSet::skate3) { // the older games have one set of numbers, no physics_mode (PHYSICS_THREE_GAMES_DATA.md section 2)
            const auto rest = two + one; // (the shown set can run, so one of them at most is missing)
            return "Easy, Normal and Hardcore skate the same on " + name(now) + " physics" + (rest.empty() ? rest : ". " + rest);
        }
        if (two.empty() || one.empty()) return two + one;
        if (!built[1] && !built[2]) return "Skate 2 and Skate 1 physics are not in this version yet";
        if (built[1] && built[2] && !files[1] && !files[2]) return "Skate 2 and Skate 1 physics need your own game files (the launcher's settings)";
        return two + ". " + one;
    }
};

// What a map load runs on: a played demo or TAS run its own set, Party Play always Skate 3's, an online game the session's, else the
// player's choice; Skate 3's when this game cannot run it.
struct Load {
    std::optional<PhysicsSet> file;
    bool party = false;
    std::optional<PhysicsSet> session;
    PhysicsSet own = PhysicsSet::skate3;
};
inline PhysicsSet for_load(const Load& load, const Here& here) {
    const auto want = load.file ? *load.file : load.party ? PhysicsSet::skate3 : load.session ? *load.session : load.own;
    return here.can_run(want) ? want : PhysicsSet::skate3;
}

// Why the run of a demo or TAS file cannot be skated again here, from its "physics_set" line (none: a Skate 3 run); empty: it can.
inline std::string file_problem(const std::string* line, const Here& here) {
    if (!line) return {};
    const auto set = skate3::physics_set_from_text(*line);
    if (!set) return "It was skated on physics this version of the game does not know (a newer version's).";
    const auto why = here.missing(*set);
    return why.empty() ? why : "It was skated on " + name(*set) + " physics. " + why + ".";
}

// Another set's runs are sessions of their own in the PB book: never ranked with, or in the place of, a Skate 3 run.
inline std::string record_key(std::string key, PhysicsSet set) { return set == PhysicsSet::skate3 ? key : key + "|" + std::string(to_text(set)) + " physics"; }
inline std::string record_title(std::string title, PhysicsSet set) { return set == PhysicsSet::skate3 ? title : title + " (" + name(set) + " physics)"; }

} // namespace physics_choice
