// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== item textures ==== (HOST, user 2026-12-23: "make it so i can drop any custom texture on any item just use the UV map for placement";
// 2026-12-24: "like how you can with the customizable tshirts on where you can move it around the exisiting texture") A picture of the
// player's on an item: painted into its diffuse map where the Adjust Graphic screen put it, over the item's own texture, or stretched over
// the whole UV square. An item wears several (user 2026-12-26: "make it so you can put multi logo on everything like you can with tatoos"),
// a later one over the earlier. The record keeps which item wears which pictures (cac::item_texture_slot); the profile text names the worn ones as
// "stamp_png\tTexture_<slot>" lines, which an online peer of an older build accepts and ignores; CasLiveSkater paints the maps.
#include "skate3/assets/skate_map.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

struct CasPartGeometry;

// turn (radians, counter-clockwise), size (of its longer side; 1: as it starts), then its middle to the right and up from the item's front
// middle, in sizes of 1, all as the item is seen from its front (ItemTextureFrame)
using ItemTexturePlacement = std::array<float, 4>;
inline constexpr ItemTexturePlacement item_texture_start{0.f, 1.f, 0.f, 0.f};
ItemTexturePlacement checked_item_texture_placement(ItemTexturePlacement); // what is not a number starts again, the rest within the limits
std::string item_texture_placement_text(const ItemTexturePlacement&);      // "turn,size,right,up"
std::optional<ItemTexturePlacement> parse_item_texture_placement(std::string_view); // none: not such a text

struct ItemTexture {
    std::string model, material; // the part's ids (cac::Part, hex text)
    std::string picture;         // "local-png:<file>"
    std::optional<ItemTexturePlacement> placement; // none: stretched over the whole UV square
    bool operator==(const ItemTexture&) const = default;
};
inline constexpr std::size_t item_textures_kept = 200; // of all items; the oldest go first
inline constexpr std::size_t item_pictures_most = 16;  // on one item, or on the griptape
std::vector<ItemTexture> parse_item_textures(std::string_view text); // what does not read is left out
std::string item_textures_text(const std::vector<ItemTexture>&);

// The item's map with the picture over it: `sheet` is the picture as load_local_cas_graphic fits it, width x height its own size (the
// sheet's clear border is cut away by it). Where the picture is clear the item's own map shows, in the item's colour (`dye`, the bank's
// i_modulateColor1; `whole`: the whole-item tint), so the bank's tint stays off. The map's alpha stays: the cloth programs read it as gloss.
// No picture: the map in the item's colour. `side`: the map is enlarged to it at least.
SkateTexture paint_item_texture(const SkateTexture& map, const SkateTexture& sheet, std::uint32_t width, std::uint32_t height,
                                const std::optional<std::array<float, 3>>& dye, bool whole, std::uint32_t side = 0);

// Where an item's front lies on its map: the u, v of its front middle, and the steps in u, v to the right (0, 1) and up (2, 3), as seen
// from the front, for the longer side of a picture of size 1 (half of the item's front). A deck is seen from below, its nose up.
struct ItemTextureFrame {
    std::array<float, 2> at{.5f, .5f};
    std::array<float, 4> step{.25f, 0.f, 0.f, -.25f};
};
ItemTextureFrame item_texture_frame(const CasPartGeometry& part);
// The picture (grip_picture: cut to what shows of it, premultiplied, halved down) on the item's map `base` (paint_item_texture's, in the
// item's colour) where the placement puts it. The map's alpha stays.
SkateTexture place_item_texture(SkateTexture base, const std::vector<SkateTexture>& picture, const ItemTexturePlacement& placement, const ItemTextureFrame& frame);

} // namespace skate3::assets
