// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== skate 1 effects ==== (Classic Look, docs/MODDING.md) Skate 1's own bloom, near / far grade, lens warp, vignette, grunge, motion blur
// and far blur, read at run time from the player's Skate 1 disc, and the constants of the passes that draw them
// (renderer/shaders/skate1_post.frag).
//
// RECOVERED, from the retail default.xex (addresses in the mapped image; the US and the European disc carry the same image) and its
// data/db/skater.vlt:
//   the director  0x826F7618: how wild the ride looks, 0 .. 1, from the skater's speed, his input and the trick line's multiplier; every
//                 curve below is read at it (0x823A0DF8: straight lines between the points, flat outside them)
//   the curves    class 716E979EFF5B29C8 row `game` (0x82743600), packed by 0x82744BE8 and 0x8273FC10
//   a bail        the same class's rows `bail_fall`, `bail_pain`, `bail_impact`, `bail_rest`, one over the other by `bail_control` (0x82745928)
//   the lens      rendering/fisheye by 0x827409A8 (x 2.0 at 0x820D209C, x 0.5 at 0x8211E1F4)
//   the blur      postfx/main by 0x82741FE0; its nine taps 0x82737BF0
//   the passes    the pixel programs inside default.xex, in the order PostFX's Render 0x827432E0 draws them (skate1_post.frag names each)
#include "skate3/assets/skate_map.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

namespace skate3::assets {

// A Sk8::PointNegGraphData<4, 8 or 16>.
struct Skate1Curve {
    std::array<float, 16> x{}, y{};
    std::size_t count = 0;
    float at(float t) const; // 0 without points
};

// One of the two colour sets the picture is graded with, near and far from the camera.
struct Skate1GradeCurves {
    Skate1Curve brightness, contrast, contrast_midpoint, greyscale, colour_intensity, red, green, blue, post_modulate, post_brightness;
};

// One row of the effects' class: what the picture looks like while something goes on.
struct Skate1EffectSet {
    Skate1GradeCurves near_set, far_set;
    Skate1Curve near_distance, far_distance; // metres: all near set before the first, all far set from the second
    Skate1Curve bloom_threshold, bloom_low, bloom_med; // what the 1/4 and the 1/16 size level count for
    Skate1Curve grunge_radius, grunge_feather, grunge_x, grunge_y;
    Skate1Curve corner_radius, corner_feather; // the ring from which the picture takes a harder contrast; in play it lies off the screen
};

// How far a bail has come (0x826F5CD8 reads them off the skater's body), each in the measure its row counts in.
struct Skate1Bail {
    float fall = 0.f, pain = 0.f, impact = 0.f, rest = 0.f;
};

struct Skate1PostFx : Skate1EffectSet { // the set itself: row `game`, all of ordinary play
    struct BailPhase : Skate1EffectSet {
        float from = 0.f, to = 1.f; // the phase's measure at its start and its end
        Skate1Curve keeps;          // over the phase: how much of the picture so far stays (none: 1 down to 0, straight)
    };
    BailPhase fall, pain, impact, rest;
    // the director: two curves by speed (metres a second), one by the multiplier; seconds from calm to wild and back
    Skate1Curve calm, wild, multiplier;
    float rise_seconds = 0.f, fall_seconds = 0.f, smoothing = 0.f, multiplier_smoothing = 0.f; // smoothing: what a 1/60 s step keeps
    std::array<float, 2> lens_adjust{}, lens_power{}, lens_upscale{}, lens_warp{}; // power: warp, vignette
    float vignette = 0.f;
    std::array<float, 3> far_blur{};  // from, to (metres), scale
    std::array<float, 4> blur_size{}; // smallest, largest, and the exposures they are reached at
    float motion_blur = 0.f;
    std::array<float, 3> sky_bloom{}; // the sky's bloom weight = this . its colour
    SkateTexture grunge;              // CoreX_Grunge, rows top-down
};
// `data`: Skate 1's data folder (find_skate1_data). Throws std::runtime_error("Skate 1 effects: ...") when a value is missing: the caller
// keeps Skate 3's effects and says so.
std::shared_ptr<const Skate1PostFx> load_skate1_postfx(const std::filesystem::path& data);

// The director's value from frame to frame. A new one is a world just loaded: calm.
class Skate1Intensity {
public:
    // `seconds`: since the last frame; 0 (a pause, photo mode, a replay held still) changes nothing. `speed`: the skater's, metres a second.
    // `input`: the player gives any (the game's `NoInput` attribute is off). `multiplier`: his trick line's, 1 without one.
    float update(const Skate1PostFx& fx, float seconds, float speed, bool input, float multiplier = 1.f);
    float value() const { return speed_ > line_ ? speed_ : line_; }

private:
    float wildness_ = 0.f, speed_ = 0.f, line_ = 0.f;
};

// What the frame's constants are made from. Matrices as the renderer's Mat4 (column-major, reverse-Z, clip z = the near plane).
struct Skate1PostFrame {
    float intensity = 0.f; // Skate1Intensity
    std::optional<Skate1Bail> bail; // while he bails
    std::uint32_t width = 0, height = 0; // the scene image
    std::array<float, 16> view_projection{}, previous_view_projection{};
    float previous_seconds = 1.f / 60.f; // how long before this frame's camera the previous one was (the camera tick: 1/60)
    bool still = false;       // no motion blur now: a cut, a teleport, a replay seek, a pause, the first frame
    bool bloom = true, far_blur = true, motion_blur = true, colour_cube = true;
    bool skater_mark = false; // the skater's mark is drawn (park_char_mark.frag); without it motion blur stays off, or he would smear
    bool tone_curve = false;  // the scene was lit by Skate 3's or Skate 2's programs (their tone curve is in it)
    bool scene_weight = false; // the scene's alpha holds every pixel's bloom weight, as Skate 1's programs write it
    bool hdr = false;
    float exposure = 1.f;     // Skate 1's, on its own map
    float brightness = 1.f;   // what the player's brightness setting has multiplied the picture by
};

// skate1_post.frag's uniform block (std140), in its order.
struct Skate1PostConstants {
    using Row = std::array<float, 4>;
    Row scene{};      // the gain to display values, 1 / brightness, tone curve, hdr
    Row bloom{};      // threshold, the two levels' weights, 1 = the scene's alpha is the weight
    Row sky{};        // the sky's bloom weight r, g, b (over the exposure), the scene pixels a side of one bloom pixel
    Row bloom_step{}; // one step of the blurs in uv: the first level's x, y, the second's
    std::array<Row, 5> near_set{}, far_set{}; // three matrix rows, colour + intensity, post modulate + brightness
    Row distance{};   // near, far (metres), the near plane, the skater's mark
    Row blur{};       // far blur from, 1 / its length, scale; motion blur's strength
    Row blur_step{};  // one texel of Skate 1's half size target in uv x, y; the taps' size; 1 = any blur
    Row lens{};       // adjust x, y, the warp's and the vignette's power
    Row lens_scale{}; // upscale x, y, warp x, y
    Row grunge{};     // centre x, y, radius, 1 / feather
    Row finish{};     // the vignette's strength, colour cube on, the hard corners' radius, 1 / their feather
    std::array<Row, 3> killed_it{}; // Skate 3's Killed It rows (FrameParams::killed_it_rows, mixed), unchanged colours here
    std::array<float, 16> reproject{}; // this frame's clip position over its depth -> the previous camera's

    bool blooms() const { return bloom[1] > 0.f || bloom[2] > 0.f; } // else leave the bloom passes out
    bool blurs() const { return blur_step[3] > 0.f; }                // else leave the three half size passes out
};
static_assert(sizeof(Skate1PostConstants) == (24 + 4) * 16);
Skate1PostConstants skate1_post_constants(const Skate1PostFx& fx, const Skate1PostFrame& frame);

struct Skate1PostSizes { std::array<std::uint32_t, 2> bloom0{}, bloom1{}, half{}; };
// The passes' targets for a scene of this size. The bloom levels are Skate 1's 180 and 45 lines (within a rounding) at any resolution, so
// the glow is as wide on the screen as it was; the blurs' target is half the scene.
Skate1PostSizes skate1_post_sizes(std::uint32_t width, std::uint32_t height);

} // namespace skate3::assets
