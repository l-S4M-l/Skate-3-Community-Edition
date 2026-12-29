// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== Skate 1 / 2 pros ==== (HOST, user 2026-12-28: "Can u port the marquee and pros from skate 1 and 2") The pros and story characters of
// the player's own Skate 2 and Skate 1 as whole skaters, built at run time from that game's data/content/marquee.big as Skate 3's are
// from its own (tools/deck_viewer/marquee_skater.hpp). Everything that names a pro names him by a recipe; theirs is the other game's with
// a prefix ("s2_mike_carroll", "s1_ip_eric"), so it goes wherever a Skate 3 recipe goes: the lists, the caches, a party's saved
// players, the online look. Who is listed and why, and where each stance is from: research/SKATE1_SKATE2_PROS.md.
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cosmetic_source.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace skate3::assets {

struct ForeignPro {
    std::string_view recipe;        // "s2_mike_carroll"
    std::string_view name;          // as the lists show him
    bool pro = true;                // a pro, else one of the other characters
    bool regular = false;           // his natural stance
    std::string_view skate3;        // Skate 3's recipe of the same person: his stand-in where the other game's files are missing ("": none)
    CosmeticSource game() const { return recipe.starts_with("s1_") ? CosmeticSource::skate1 : CosmeticSource::skate2; }
    std::string_view source_recipe() const { return recipe.substr(3); } // the recipe in his own game's marquee.big
};
// Skate 2's, then Skate 1's; in each the pros, then the others, by name.
std::span<const ForeignPro> foreign_pros();
const ForeignPro* find_foreign_pro(std::string_view recipe); // nullptr: not one of them (a Skate 3 recipe)

// That game's marquee.big, opened once per path (find_skate2_data / find_skate1_data); nullptr when the game is not set up.
std::shared_ptr<const BigArchive> foreign_marquee(CosmeticSource game);
// Whether his game is set up here and holds his recipe.
bool foreign_pro_available(const ForeignPro& pro);

// The two colours Skate 1 gives the hair of a part model (its material class's diffuse_tint0 for the fringe strands, diffuse_tint for the
// hair), white for any other part or without Skate 1's database.
std::array<std::array<float, 3>, 2> skate1_hair_tints(std::span<const std::uint8_t> rx2);
// Skate 1's hair colour and shine put into its map (after skate1_maps_to_skate3), as its hairspec.psh mixes them by the second UV pair
// (CasPartGeometry::hair_blend, laid out over the map by the triangles): 0 the first tint and no shine, 1 the second and all of it.
void paint_skate1_hair(SkateTexture& diffuse, const CasPartGeometry& hair, const std::array<std::array<float, 3>, 2>& tints);

} // namespace skate3::assets
