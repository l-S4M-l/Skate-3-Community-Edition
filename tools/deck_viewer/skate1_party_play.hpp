// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "skate3/assets/skate1_challenges.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/party_play_setup.hpp"
#include "skate3/assets/pause_submenus.hpp"
#include "skate3/missions/challenge_data.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <stdexcept>

namespace party_play::skate1 {

inline constexpr std::string_view prefix = "skate1_";
inline bool available(const skate3::assets::Skate1SpotBattle& battle) {
    const auto resolved = [](const auto& volumes) {
        return !volumes.empty() && std::all_of(volumes.begin(), volumes.end(), [](const auto& v) { return v.shape.has_value(); });
    };
    // ==== Skate 1 S.K.A.T.E. ==== no rounds; the Library's and Central Plaza's areas (trigger_boundaries) are not on the disc
    if (battle.skate) return battle.attempt && battle.observer && battle.time_limit && *battle.time_limit > 0 && resolved(battle.scoring_boundaries);
    return !battle.online && battle.attempt && battle.observer && battle.time_limit && *battle.time_limit > 0 &&
           battle.rounds && *battle.rounds > 0 && resolved(battle.scoring_boundaries) &&
           resolved(battle.trigger_boundaries) && resolved(battle.spot_volumes);
}

// The Challenge Maps' row (the online map's San Van part and Party Play's; their San Van heading says the game): HOST, Skate 1's
// spot names are capitals ("ARE YOU NUTS?"), the rows are in Title Case ("#Are You Nuts?"). A name with a lower-case letter is kept.
inline std::string map_title(const skate3::assets::Skate1SpotBattle& battle) {
    std::string name = battle.location_name.empty() ? battle.location_key : battle.location_name;
    if (std::none_of(name.begin(), name.end(), [](char c) { return std::islower(static_cast<unsigned char>(c)) != 0; })) {
        bool word = true;
        for (char& c : name) {
            if (std::isalpha(static_cast<unsigned char>(c))) { if (!word) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); word = false; }
            else if (c == ' ' || c == '-' || c == '/') word = true;
        }
        if (name.starts_with("Pj'")) name[1] = 'J'; // PJ'S MANSION
    }
    return "#" + name;
}

// The challenge's Title field (the in-game banner and the leaderboard's heading): the map's row title, "#The Walrus". User
// 2026-12-10: "change all skate 1 challenges to not have the Skate 1 - at the start ... remove the allcaps thing ... THE WALRUS
// becomes The Walrus" (was "#Skate 1 - THE WALRUS").
inline std::string title(const skate3::assets::Skate1SpotBattle& battle) { return map_title(battle); }

inline const std::vector<skate3::assets::Skate1SpotBattle>& battles() {
    static const auto entries = [] {
        if (const auto data = skate3::assets::find_skate1_data()) {
            try { return skate3::assets::load_skate1_spot_battles(*data); }
            catch (const std::exception& e) { std::printf("PARTY_PLAY Skate 1 data unavailable: %s\n", e.what()); }
        }
        return std::vector<skate3::assets::Skate1SpotBattle>{};
    }();
    return entries;
}

// Each game in its type's list (party_play::locations: 0 Spot Battle, 1 S.K.A.T.E.).
inline void append_locations(std::array<std::vector<skate3::assets::PartyPlaySetupScreen::Location>, 4>& out) {
    namespace sa = skate3::assets;
    for (const auto& battle : battles()) {
        if (!available(battle)) continue;
        // Retail Party Play hands Location to the world loader, then the
        // turn graph puts its rider at SkateAttemptSpawnPoint.
        const auto& arrival = *battle.observer;
        const auto& at = arrival.position;
        char start[96];
        std::snprintf(start, sizeof start, "%.6f,%.6f,%.6f", static_cast<double>(at[0]), static_cast<double>(at[1]), static_cast<double>(at[2]));
        out[battle.skate ? 1 : 0].push_back({std::string(prefix) + battle.id, map_title(battle), std::string(sa::kSkate1WorldStem), start, arrival.heading});
    }
}

// ==== Skate 1 S.K.A.T.E. ==== HOST: TU3's graph starts a try when the skater leaves TurnBasedStartVolume, a box round the start
// (Skate 1's started it at the spot, and has no such box): 3 m each way of the attempt locator, as Skate 3's own (1.5 to 6 m); the
// nearest spot is 6 m from its start. The id is this port's own.
inline constexpr std::uint64_t kStartVolume = 0x5CE1A7E500000001ull;
inline skate3::assets::ArenaTriggerVolume start_volume(const skate3::assets::DistrictStart& attempt) {
    skate3::assets::ArenaTriggerVolume box;
    box.instance_id = kStartVolume;
    box.name = "skate1_start_volume";
    box.rows[0] = {1.f, 0.f, 0.f};
    box.rows[1] = {0.f, 1.f, 0.f};
    box.rows[2] = {0.f, 0.f, 1.f};
    box.rows[3] = attempt.position;
    box.item_rows = box.rows;
    box.half_extent = {3.f, 3.f, 3.f};
    return box;
}

class SpotData final : public skate3::missions::ChallengeDataProvider {
public:
    using V = skate3::missions::ChallengeValue;
    SpotData(std::shared_ptr<const skate3::missions::ChallengeDataProvider> base, const skate3::assets::Skate1SpotBattle& battle)
        : base_(std::move(base)) {
        const auto locator = [](const std::string& name) { return V::table().set("Locator", V::string(name)); };
        fields_["Name"] = V::string(std::string(prefix) + battle.id);
        fields_["Title"] = V::string(title(battle));
        if (battle.rounds) fields_["NumRounds"] = V::number(*battle.rounds);
        fields_["TimeLimit"] = V::number(*battle.time_limit);
        fields_["TurnBasedAttemptSpawnPoint"] = locator(battle.attempt_locator);
        fields_["TurnBasedWaitingLocation"] = locator(battle.observer_locator);
        fields_["Location"] = locator(battle.observer_locator);
        fields_["NISFlythroughDefinition"] = V::table().set("SceneName", V::string(battle.flythrough));
        fields_["IntroNIS"] = V::table().set("SceneName", V::string(""));

        // TU3 uses SpotVolumes for the score gate. Skate 1 stores that zone
        // separately from the physical spot, so feed it the authored score boxes.
        auto scoring = V::table();
        for (const auto& v : battle.scoring_boundaries)
            scoring.items.push_back(V::string(skate3::missions::challenge_volume_id(v.id)));
        scoring.set("Count", V::number(static_cast<double>(scoring.items.size())));
        fields_["SpotVolumes"] = std::move(scoring);
        const auto volume = [](std::uint64_t id) { return V::string(skate3::missions::challenge_volume_id(id)); }; // 0: none
        const bool bounded = !battle.trigger_boundaries.empty() && battle.trigger_boundaries.front().shape;
        fields_["ChallengeBoundary"] = volume(bounded ? battle.trigger_boundaries.front().id : 0);
        if (battle.skate) { // ==== Skate 1 S.K.A.T.E. ==== over the retail S.K.A.T.E. game's: its place, and the fly-through it plays as an event
            fields_["TurnBasedStartVolume"] = volume(kStartVolume);
            fields_["ScoringBoundary"] = volume(0);
            fields_["NISFlythroughDefinition"] = V::table().set("SceneName", V::string(""));
            fields_["MapStartLocation"] = locator(battle.attempt_locator);
            if (auto intro = base_->field("IntroPresentationEvents")) {
                for (auto& event : intro->items)
                    for (auto& [name, value] : event.fields)
                        if (name == "Param1") value = V::string(battle.flythrough);
                fields_["IntroPresentationEvents"] = std::move(*intro);
            }
        }

        auto indicators = V::table();
        const auto template_indicators = base_->field("VisualIndicators");
        for (const auto& name : battle.indicator_locators) {
            if (!template_indicators || template_indicators->items.empty()) break;
            // the retail game's own marker, moved: its typed item, as a plain table loses its bytes (the marker's look) in the script
            auto marker = template_indicators->items.front();
            for (auto& [field, value] : marker.fields)
                if (field == "Locator") value = V::string(name);
            if (marker.raw.size() >= 0x48) indicators.items.push_back(std::move(marker));
        }
        indicators.set("Count", V::number(static_cast<double>(indicators.items.size())));
        fields_["VisualIndicators"] = std::move(indicators);
    }
    std::optional<V> field(std::string_view name) const override {
        if (const auto it = fields_.find(name); it != fields_.end()) return it->second;
        return base_->field(name);
    }
private:
    std::shared_ptr<const skate3::missions::ChallengeDataProvider> base_;
    std::map<std::string, V, std::less<>> fields_;
};

inline skate3::assets::Skate1SpotBattle load(std::string_view id) {
    for (const auto& battle : battles())
        if (battle.id == id && available(battle)) return battle;
    throw std::runtime_error("Skate 1 game not available: " + std::string(id));
}

inline skate3::assets::MissionSpatialIndex spatial(const skate3::assets::Skate1SpotBattle& battle) {
    skate3::assets::MissionSpatialIndex index;
    for (const auto& location : battle.world_locations) index.locations.try_emplace(location.name, location);
    for (const auto* list : {&battle.scoring_boundaries, &battle.trigger_boundaries, &battle.spot_volumes})
        for (const auto& v : *list)
            if (v.shape) index.volumes.emplace(v.id, *v.shape);
    if (battle.skate) index.volumes.emplace(kStartVolume, start_volume(*battle.attempt));
    return index;
}

} // namespace party_play::skate1
