#pragma once
// HOST (TU3 has no free-skate spectating): LB + B (assets/hotkeys.hpp) in an online game's free skate starts watching a player and moves on.
#include <cstdint>
#include <set>

namespace skate3::online {

// The player to watch after `current` (0: none yet), in user id order, wrapping; 0: nobody can be watched. `current`
// need not be in the set (he left).
inline std::uint64_t next_watch(const std::set<std::uint64_t>& watchable, std::uint64_t current) {
    if (watchable.empty()) return 0;
    const auto at = watchable.upper_bound(current);
    return at == watchable.end() ? *watchable.begin() : *at;
}

} // namespace skate3::online
