#pragma once
// Skate 1's flicks (research/SKATE1_PHYSICS.md, "Tricks"). The recogniser is Skate 3's step for step (824BFE10, 824C00A0, 824C02F8); the shapes
// in three of the files and 24 of the 270 table rows are not.
#include "skate3/anim/input/gesture.hpp"

#include <functional>
#include <stdexcept>
#include <string>

namespace skate3::anim::input::skate1 {

// The files of its data/state in load order: no finger flips and no steps on foot. `read` gives a file's text from the player's own copy.
inline GestureInput load_gestures(const std::function<std::string(std::string_view)>& read, std::array<std::uint8_t, 2> maximum_misses) {
    std::vector<std::pair<unsigned, std::vector<GesturePattern>>> recognizers;
    for (const auto& [stick, file] : {std::pair<unsigned, std::string_view>{1u, "skater.pat"}, {1u, "skater90.pat"}, {1u, "skaterN90.pat"},
                                      {1u, "skater_air.pat"}, {0u, "skaterls.pat"}})
        try {
            recognizers.emplace_back(stick, parse_gesture_patterns(read(file)));
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument(std::string(file) + ": " + error.what());
        }
    return GestureInput(std::move(recognizers), maximum_misses);
}

// The row of `group` whose trick a flick gets (table 8302AB58): out of a nose or tail slide an ordinary 360 flick turns the board half as far.
// The flicks drawn for those slides ("90_360Flip") are whole ones in both games.
inline std::string_view trick_row(GestureGroup group, std::string_view gesture) {
    const bool nose = group == GestureGroup::Nose90 || group == GestureGroup::NoseN90;
    if (!nose && group != GestureGroup::Tail90 && group != GestureGroup::TailN90) return gesture;
    static constexpr std::array<std::array<std::string_view, 2>, 12> rows{{
        {"360PopShuvit", "PopShuvit"}, {"FS360PopShuvit", "FSPopShuvit"}, {"360Flip", "VarialKickflip"},
        {"Laserflip", "VarialHeelflip"}, {"360Hardflip", "Hardflip"}, {"360InwardHeelflip", "InwardHeelflip"},
        {"N_360PopShuvit", "N_PopShuvit"}, {"N_FS360PopShuvit", "N_FSPopShuvit"}, {"N_360Flip", "N_VarialKickflip"},
        {"N_Laserflip", "N_VarialHeelflip"}, {"N_360Hardflip", "N_Hardflip"}, {"N_360InwardHeelflip", "N_InwardHeelflip"}}};
    for (std::size_t i = nose ? 6 : 0; i < (nose ? 12u : 6u); ++i)
        if (rows[i][0] == gesture) return rows[i][1];
    return gesture;
}

} // namespace skate3::anim::input::skate1
