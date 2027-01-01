#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// ==== gpu compatibility ==== What the renderer asks of a graphics card's limits, in one place: the renderer uses these numbers, and
// ctest gpu_card_limits holds them against real AMD, Intel and NVIDIA cards (tests/rendering/gpu_cards.tsv). The PCs the game is made
// on have NVIDIA cards, whose limits are the widest, so a size that only fits there was found by a player twice (a table 16,397 rows
// tall on Intel and AMD, which take 16,384; the number of texture descriptors on Intel's integrated graphics).
// research/GPU_COMPATIBILITY.md
namespace skate3::render {

// The world material bank (viewer/src/retail_world.cpp, map.vert): `bank_words` words a material in a texture `bank_width` wide.
inline constexpr std::uint32_t bank_width = 1024, bank_words = 96;
constexpr std::uint64_t bank_rows(std::uint64_t materials) { return (materials * bank_words + bank_width - 1) / bank_width; }

// The map's descriptor set: one layout for every map that fits it (vk_renderer.cpp map_fixed_slots).
inline constexpr std::uint32_t map_texture_slots = 16384, map_cube_slots = 64;
inline constexpr std::uint32_t map_extra_sampled_images = 22; // bindings 4..33, excluding samplers and buffers
inline constexpr std::uint32_t map_samplers = 8;              // bindings 2 and the shadow, reflection, weather and lamp ones
inline constexpr std::uint32_t frame_block_bytes = 36464;     // ShadowUniform (set 1: a uniform buffer)
inline constexpr std::uint32_t push_constant_bytes = 128;     // the largest of any pipeline (GodRayPush)
inline constexpr std::uint32_t map_varying_components = 56;   // map.vert -> map.frag, 14 locations
inline constexpr std::uint32_t descriptor_sets = 3;           // the most in one pipeline layout (the ray passes' too)

// The texture arrays' size on this card. Plain descriptor sets where they hold the fixed layout, else update-after-bind ones when
// those hold more (Intel's integrated graphics: 200 against a million).
struct TexturePlan { bool update_after_bind = false; std::uint64_t textures = 0; };
constexpr TexturePlan texture_plan(std::uint64_t plain, std::uint64_t update_after_bind) {
    constexpr std::uint64_t wanted = std::uint64_t{map_texture_slots} + map_cube_slots + map_extra_sampled_images;
    const bool uab = plain < wanted && update_after_bind > plain;
    return {uab, uab ? update_after_bind : plain};
}

} // namespace skate3::render
