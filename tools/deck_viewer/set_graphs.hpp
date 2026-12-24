// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== HOST: the animation graphs a skater of a PhysicsSet runs on (research/SKATE2_PHYSICS.md section 1).
#pragma once
#include "skate3/anim/skater_animation.hpp"
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/physics_set.hpp"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>

namespace skate3::viewer {

// skate3: StockGraphs::load(asset_root). skate2: its states on the board, read from the player's own Skate 2 copy. skate1: Skate 3's
// until its own are proven. Throws std::runtime_error with one sentence for the player when the copy is missing or damaged.
inline anim::StockGraphs load_set_graphs(PhysicsSet set, const std::filesystem::path& asset_root) {
    if (set != PhysicsSet::skate2) return anim::StockGraphs::load(asset_root);
    const auto data = assets::find_skate2_data();
    if (!data) throw std::runtime_error("Skate 2 physics needs your own copy of Skate 2. Set its folder or disc image in the settings.");
    try {
        const assets::Skate2Big misc(*data / "big" / "miscload.big");
        const auto read = [&](const char* name) {
            auto bytes = misc.read(name);
            if (!bytes) throw std::runtime_error(std::string("no ") + name);
            return std::move(*bytes);
        };
        return anim::StockGraphs::load(asset_root, read("data/state/ActionGraph_OnBoard.stategraph"), read("data/state/MotionGraph_OnBoard.stategraph"));
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("Your copy of Skate 2 is damaged or incomplete (") + e.what() + ").");
    }
}

} // namespace skate3::viewer
