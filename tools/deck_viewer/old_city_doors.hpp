// SPDX-License-Identifier: GPL-3.0-only
// ==== walk-in doors ==== Skate 1's and Skate 2's walk-in teleporters (the Plan B Warehouse, the X Games stadium and its ramp lift, the
// Matrix lift, the ambulance up to the Mega Park; Skate 2's stadium, its ramps, the training facility, Dyrdek's apartment, the Maloof
// ramp) in the loaded world: the game's records name them (assets::WalkInDoor), the world's own arenas hold their boxes and locators.
// MissionHost::set_doors runs them.
#pragma once
#include "../../viewer/examples/mission_host.hpp"
#include "skate3/assets/park_world_data.hpp"
#include "skate3/assets/walk_in_door.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace old_city_doors {

// `elsewhere`: the locators the world's arenas lack, by lower-case name (Skate 2's global locators). A door whose box or exits are not
// in this world is left out. The skater arrives at the exit locator's first spawn slot (cLocationManager::GetSpawnLocation).
inline std::vector<skate3::viewer::host::MissionHost::Door> bind(const std::vector<skate3::assets::WalkInDoor>& records,
        const skate3::assets::MissionSpatialIndex& places, const std::unordered_map<std::string, skate3::assets::ParkLocation>& elsewhere, bool on_board) {
    const auto locator = [&](std::string name) -> const skate3::assets::ParkLocation* {
        for (auto& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (const auto* list : {&places.locations, &elsewhere})
            if (const auto it = list->find(name); it != list->end()) return &it->second;
        return nullptr;
    };
    std::vector<skate3::viewer::host::MissionHost::Door> out;
    for (const auto& record : records) {
        const auto box = places.volumes.find(record.volume);
        if (box == places.volumes.end()) continue;
        skate3::viewer::host::MissionHost::Door door;
        door.id = record.id; door.prompt = record.prompt; door.title = record.title; door.question = record.question; door.on_board = on_board;
        door.box.id = record.volume; door.box.name = box->second.name; door.box.supported = true;
        for (std::size_t i = 0; i < 3; ++i) {
            door.box.center[i] = box->second.rows[3][i];
            door.box.half[i] = box->second.half_extent[i] + box->second.fatness;
            door.box.axes[i] = box->second.rows[i];
        }
        for (const auto& exit : record.exits)
            if (const auto* at = locator(exit.locator)) {
                const auto rows = skate3::assets::spawn_location(*at, 0);
                auto& to = door.exits.emplace_back();
                to.title = exit.title; to.at[15] = 1.f;
                for (std::size_t r = 0; r < 4; ++r) for (std::size_t c = 0; c < 3; ++c) to.at[4 * r + c] = rows[r][c];
            }
        if (door.exits.empty()) continue;
        if (const auto* sign = locator(record.sign)) door.sign = sign->rows[3];
        out.push_back(std::move(door));
    }
    return out;
}

} // namespace old_city_doors
