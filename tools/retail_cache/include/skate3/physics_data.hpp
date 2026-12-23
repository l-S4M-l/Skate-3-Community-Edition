// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== HOST: the tuning numbers of a PhysicsSet, read at run time from the player's own Skate 1 / Skate 2
// copy (SKATE1_DATA / SKATE2_DATA, as the older worlds and clothes do), through the readers Skate 3's numbers already use.
// What was compared and why each number goes where it goes: research/PHYSICS_THREE_GAMES_DATA.md. Nothing is typed in: a number
// here comes from the player's files, or is a plain 0 / 1 / "never" where the older game's code has no such term, factor or test.
#pragma once
#include "skate3/physics_set.hpp"
#include "skate3/retail_cache.hpp"

#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <memory>
#include <span>
#include <string>

namespace skate3::assets { class AttribDatabase; }

namespace skate3::physics_data {

struct PhysicsData {
    // Skate 3's records holding the set's numbers: hand it to anim::StockCollections and every reader stays as it is.
    std::shared_ptr<const assets::AttribDatabase> values;
    // The older game's own records under their own names, for logic Skate 3's readers have no place for. Null for skate3.
    std::shared_ptr<const assets::AttribDatabase> own;
};

// "" when the set can be played, else one sentence for the player (no copy found, a damaged one, another game's). Never throws.
std::string problem(PhysicsSet set);

// skate3: exactly assets::load_attrib_database(db_big). Throws std::runtime_error with problem()'s sentence.
PhysicsData load(PhysicsSet set, const std::filesystem::path& db_big);

// retail_cache::ensure for a set. skate3: the same call, folder and bytes. The others: the stock folder's paths with the skater,
// board and camera profile taken from a folder of their own next to it (<root>-skate2, <root>-skate1).
retail_cache::Paths ensure(PhysicsSet set, const std::filesystem::path& game_big_dir, const std::filesystem::path& root, std::ostream& log);

// What happens to a Skate 3 value the older game has no value for. load() throws when one is in no row: nothing is ever guessed.
enum class Take : std::uint8_t {
    keep,         // Skate 3's stays: the older game never gets there, nobody reads it, or it is not known yet ("OPEN")
    zero,         // no such term in the older code: 0, false, a curve of zeros
    one,          // no such factor, or a check that always runs: 1, true, a curve of ones
    never,        // no such test: a limit nothing reaches
    from,         // another field of the older game: "class/record.field" (a single number fills a whole curve)
    mode_default, // the player's own Skate 3 physics_mode/default, which holds the older games' numbers
    hook_damping, // Skate 1 works it out from the spring (physicsskeletondrives.cpp)
    landing_curve // Skate 1 / 2 build it from five numbers and a graph (physicswipeout.cpp CheckForBadLandingWipeout)
};
struct Decision {
    bool skate2{}, skate1{};
    const char* cls{};   // Skate 3 class
    const char* field{}; // a field; "*" every field of a class the older game lacks; "+" every record it lacks
    Take take{};
    const char* source{}; // Take::from
    const char* why{};
};
std::span<const Decision> decisions();

} // namespace skate3::physics_data
