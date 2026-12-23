// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== skate 1 / 2 physics ==== HOST: which game's physics a skater runs on (research/PHYSICS_THREE_GAMES.md).
// Chosen for a whole run (a map load), never in the middle of a tick. skate3 is the stock game: every hook tests for the other
// two first, so a skate3 run is the same run bit for bit. The numbers go into demo headers and online messages: never renumber.
#include <cstdint>
#include <optional>
#include <string_view>

namespace skate3 {

enum class PhysicsSet : std::uint8_t { skate3 = 0, skate2 = 1, skate1 = 2 };

inline constexpr std::string_view to_text(PhysicsSet set) {
    return set == PhysicsSet::skate2 ? "skate2" : set == PhysicsSet::skate1 ? "skate1" : "skate3";
}
// Nothing for a name this build does not know (a newer demo, a typo): the caller says so instead of playing another game's physics.
inline constexpr std::optional<PhysicsSet> physics_set_from_text(std::string_view text) {
    if (text == "skate3") return PhysicsSet::skate3;
    if (text == "skate2") return PhysicsSet::skate2;
    if (text == "skate1") return PhysicsSet::skate1;
    return std::nullopt;
}

} // namespace skate3
