// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== skate 2 effects ==== (Classic Look, docs/MODDING.md) Skate 2's own bloom, lens ghosts, fisheye lens and vignette, read at run time
// from the player's Skate 2 files, and the constants of the passes that draw them (renderer/shaders/skate2_post.frag).
//
// RECOVERED, from the retail default.xex (addresses in the mapped image) and its skater.vlt:
//   the area    RenderMan's per-frame blend 0x823c4a88: the painted `post_fx` collection under the camera when the render location uses the
//               WorldPainter (San Vanelona), else the location's own (`bloom` for every location, the DLC worlds too)
//   the blend   constructor 0x8268edf0 (settled on `bloom`; the threshold 4 a second, the rest 0.5), change 0x8268ef20, step 0x823c80b0
//   the setter  0x8236dd98: the threshold and its scale, the saturation, the six ghosts; the lens 0x8234c5d0
//   the passes  the pixel programs inside default.xex (bright 0x822022E8, down 0x822025E0, blur 0x822027E0, combine 0x82207230, ghosts
//               0x82206DE8, composite 0x82204CE8, lens 0x82203E48)
#include "skate3/assets/skate_map.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace skate3::assets {

// The painter's bloom layer (its GUID word, as Skate2Layer's; LayerMan's 18th). Read it with Skate1ColourLayer(kSkate2BloomLayer), which
// takes any layer of either old game, from the world's Sim arenas; region_at gives the region painted at a place.
inline constexpr std::uint32_t kSkate2BloomLayer = 0x1C;
// The region's name = its `post_fx` collection ("bloom_waterfront"); empty for one that is no bloom's.
std::string_view skate2_bloom_name(std::uint32_t region);

// A bloom collection of `post_fx`. bloom_3 is left out: the combine program never reads it.
struct Skate2Bloom {
    float threshold = 0.f, saturation = 0.f; // bloom_threshold, bloom_saturation
    float level0 = 0.f, level1 = 0.f;        // bloom_1, bloom_2: what the 1/4 and the 1/16 size level count for
    bool operator==(const Skate2Bloom&) const = default;
};

struct Skate2PostFx {
    std::unordered_map<std::uint64_t, Skate2Bloom> blooms; // by collection key; always holds `bloom`, the default
    std::array<std::array<float, 4>, 6> ghosts{};          // tint r, g, b and the uv scale about the middle (negative: mirrored)
    std::array<float, 3> lens_warp{};                      // g_Fisheye_Warp, FrameParams::lens.warp's x, y, z
    SkateTexture vignette;                                 // vignette_gradient, for VulkanRenderer::set_vignette_texture
};
// `data`: <Skate 2 data>/data (find_skate2_data). Throws std::runtime_error("Skate 2 effects: ...") when a value is missing: the caller keeps
// Skate 3's effects and says so.
std::shared_ptr<const Skate2PostFx> load_skate2_postfx(const std::filesystem::path& data);

// The bloom on screen: each value eases from where it is to the area's.
class Skate2BloomBlend {
public:
    // One presentation frame. `region`: the bloom layer at the camera's (x, z); nullopt where nothing is painted, on a map without the
    // layer and in Skate 2's DLC worlds: the default set, as the game. `dt`: seconds since the last frame (0 holds still).
    Skate2Bloom update(const Skate2PostFx& fx, std::optional<std::uint32_t> region, float dt);

private:
    struct Value {
        float begin = 0.f, end = 0.f, lerp = 1.f;
        void change(float target);
        float update(float rate, float dt);
    };
    std::array<Value, 4> values_; // threshold, saturation, level0, level1
    std::optional<std::uint64_t> key_;
};

// skate2_post.frag's push constants.
struct Skate2PostPush {
    std::array<float, 4> metrics{}; // the target's width and height, the stage, 0
    std::array<std::array<float, 4>, 6> settings{};
};
static_assert(sizeof(Skate2PostPush) == 112); // within the 128 bytes every Vulkan card has

struct Skate2PostConstants {
    float threshold = 0.f, saturation = 0.f; // bloom.frag's own stage 0 (settings.xy): the two games' bright pass is one program
    Skate2PostPush level0_across, level1_across, level1_down, combine, ghosts; // in drawing order
};
// `width` x `height`: the scene image; its bloom levels are 1/4 and 1/16 of it, as the renderer's (at least one texel).
Skate2PostConstants skate2_post_constants(const Skate2PostFx& fx, const Skate2Bloom& bloom, std::uint32_t width, std::uint32_t height);

} // namespace skate3::assets
