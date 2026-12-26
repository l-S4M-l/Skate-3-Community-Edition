// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace skate3::assets {

// A walk-in teleporter of Skate 1's or Skate 2's city, as that game's challenge database names it (skate1_doors in
// skate1_challenges.hpp, missions::skate2_doors): the trigger box, the texts and the places it leads to.
struct WalkInDoor {
    std::string id;                      // its challenges record (plan_b_entrance, teleport_dyrdek_apartment)
    std::string prompt, title, question; // text ids: the sign-up prompt, then the question's title and text
    std::uint64_t volume = 0;            // the trigger box's instance id
    std::string sign;                    // the locator of its floating sign; "" = that game draws none
    struct Exit { std::string title, locator; };
    std::vector<Exit> exits;             // more than one: the question lists them by title (Skate 2's stadium ramps)
};

} // namespace skate3::assets
