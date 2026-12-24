// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== HOST: the animation graphs a skater of a PhysicsSet runs on (research/SKATE2_PHYSICS.md section 1).
#pragma once
#include "skate3/anim/skater_animation.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/physics_set.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace skate3::viewer {

// The text of a file in data/state (graphs and flicks) of the player's own Skate 1; nothing when the copy has none.
inline anim::graph::ReadGraphText skate1_states() {
    const auto data = assets::find_skate1_data();
    if (!data) throw std::runtime_error("Skate 1 physics needs your own copy of Skate 1. Set its folder or disc image in the settings.");
    return [misc = std::make_shared<const assets::BigArchive>(*data / "big" / "miscload.big")](const std::string& name) -> std::optional<std::string> {
        const auto* entry = misc->find("data/state/" + name);
        if (!entry) return std::nullopt;
        const auto bytes = misc->read(*entry);
        return std::string(bytes.begin(), bytes.end());
    };
}

// skate3: StockGraphs::load(asset_root). skate2 and skate1: that game's states on the board, read from the player's own copy.
// Throws std::runtime_error with one sentence for the player when the copy is missing or damaged.
inline anim::StockGraphs load_set_graphs(PhysicsSet set, const std::filesystem::path& asset_root) {
    if (set == PhysicsSet::skate3) return anim::StockGraphs::load(asset_root);
    if (set == PhysicsSet::skate1) {
        const auto read = skate1_states();
        try {
            return anim::StockGraphs::load(asset_root, read);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string("Your copy of Skate 1 is damaged or incomplete (") + e.what() + ").");
        }
    }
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
