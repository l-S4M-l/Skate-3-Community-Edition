// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "skate3/assets/park_world_data.hpp"
#include "skate3/assets/walk_in_door.hpp"
#include "skate3/assets/world_district.hpp"

namespace skate3::assets {

struct Skate1BattleVolume {
    std::string name;  // authored editor path, including the district
    std::uint64_t id{};
    std::optional<ArenaTriggerVolume> shape;
    std::string scene_path;
};

// A Spot Battle, or one of the S.K.A.T.E. games (`skate`).
struct Skate1SpotBattle {
    std::string id;
    // ==== Skate 1 S.K.A.T.E. ==== a local S.K.A.T.E. game: time_limit is its UserAttemptTimeOut, observer its SkateWaitingLocation,
    // scoring_boundaries its SpotVolumes (every one entered by a try), trigger_boundaries its ScoringBoundary (the area), no rounds
    bool skate{};
    std::string title_key;
    std::string location_key, location_name; // Party Play uses LocationID rather than the activity's Title.
    std::string flythrough;
    bool online{};
    std::optional<float> time_limit;
    std::optional<std::int32_t> rounds;
    std::optional<std::int32_t> point_requirement;
    std::string attempt_locator, observer_locator;
    std::optional<DistrictStart> attempt, observer;
    std::vector<std::string> indicator_locators;
    std::vector<ParkLocation> world_locations; // exact matrices for the attempt, observer and indicators
    std::vector<Skate1BattleVolume> scoring_boundaries, trigger_boundaries, spot_volumes;
    // The separate Challenge Map outline, in the file's own map coordinates.
    // These points are not the world-space scoring or trigger volumes.
    std::vector<std::array<float, 2>> map_outline;
};

// The Spot Battles, then the S.K.A.T.E. games.
std::vector<Skate1SpotBattle> load_skate1_spot_battles(const std::filesystem::path& data_dir);
std::vector<ParkLocation> skate1_world_locations(const std::filesystem::path& data_dir);
struct Skate1FreeSkateStart {
    std::string id, title;
    ParkLocation location;
};
std::vector<Skate1FreeSkateStart> skate1_free_skate_starts(const std::filesystem::path& data_dir);
// Skate 1's walk-in teleporters: the challenges records with a TeleporterTrigger (Plan B, the X Games arena and its lifts, the Matrix
// lift, Danny Way's ambulance). The skater arrives on his board (AI.RepositionAI, the records' script).
std::vector<WalkInDoor> skate1_doors(const std::filesystem::path& data_dir);
} // namespace skate3::assets
