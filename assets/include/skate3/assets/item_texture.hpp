// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== item textures ==== (HOST, user 2026-12-23: "make it so i can drop any custom texture on any item just use the UV map for placement")
// A picture of the player's as an item's whole texture: stretched over the item's UV square in place of its diffuse map, with no placement
// of its own. The record keeps which item wears which picture (cac::item_texture_slot); the profile text names the worn ones as
// "stamp_png\tTexture_<slot>" lines, which an online peer of an older build accepts and ignores; CasLiveSkater paints the maps.
#include "skate3/assets/skate_map.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

struct ItemTexture {
    std::string model, material; // the part's ids (cac::Part, hex text)
    std::string picture;         // "local-png:<file>"
    bool operator==(const ItemTexture&) const = default;
};
inline constexpr std::size_t item_textures_kept = 64; // the oldest go first
std::vector<ItemTexture> parse_item_textures(std::string_view text); // what does not read is left out
std::string item_textures_text(const std::vector<ItemTexture>&);

// The item's map with the picture over it: `sheet` is the picture as load_local_cas_graphic fits it, width x height its own size (the
// sheet's clear border is cut away by it). Where the picture is clear the item's own map shows, in the item's colour (`dye`, the bank's
// i_modulateColor1; `whole`: the whole-item tint), so the bank's tint stays off. The map's alpha stays: the cloth programs read it as gloss.
SkateTexture paint_item_texture(const SkateTexture& map, const SkateTexture& sheet, std::uint32_t width, std::uint32_t height,
                                const std::optional<std::array<float, 3>>& dye, bool whole);

} // namespace skate3::assets
