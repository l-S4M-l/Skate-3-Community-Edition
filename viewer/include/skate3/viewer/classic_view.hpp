// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== Classic Look ==== (docs/MODDING.md "Classic Look") the viewer's side of it that needs no window: a load off the frame thread, and
// what goes into one frame's FrameParams for the picked game's screen effects. Tested by tests/rendering/classic_view_tests.cpp.
#include "skate3/assets/classic_load.hpp"
#include "skate3/assets/classic_look.hpp"
#include "skate3/render/vk_renderer.hpp" // FrameParams (and assets/skate1_postfx.hpp, skate2_postfx.hpp)

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

namespace skate3::viewer {

using assets::ClassicLoad;

// What the game knows of one frame and the viewer does not (DebugViewer::set_presentation_motion).
struct PresentationMotion {
    float seconds = 0.f;      // game time since the last frame; 0 while the game is held (pause, a menu, the debug camera)
    float speed = 0.f;        // the skater's (his deck's), metres a second
    float multiplier = 1.f;   // the trick line's
    bool input = false;       // the player gives any
    bool cut = false;         // the skater was put somewhere else
    bool own_picture = false; // the Replay Editor, Edit Skater: their own picture settings
    float camera_seconds = 1.f / 60.f; // between the frame's camera and its previous one: a tick for the player's own, a frame for a watched one
    std::optional<assets::Skate1Bail> bail; // while the skater bails
};

// ==== motion blur ==== (HOST; Video Settings > Motion Blur, FrameParams::motion_blur) the share of the way from the frame's previous camera to its
// own that is smeared: half a 60th of a second, a film camera's 180 degree shutter, at any frame rate. 0: the view stands still, or it was cut to
// (Skate 1's test: over 5 m or 45 degrees away).
inline float motion_blur_share(const render::FreeFlyCamera& now, const render::FreeFlyCamera& before, const PresentationMotion& motion) {
    const auto way = render::operator-(now.position, before.position), a = now.forward(), b = before.forward();
    const float far_apart = render::length(way);
    const bool still = far_apart == 0.f && now.yaw == before.yaw && now.pitch == before.pitch && now.roll == before.roll;
    if (still || motion.cut || !(far_apart <= 5.f) || !(render::dot(a, b) >= 0.7071f)) return 0.f;
    return 0.5f / 60.f / std::max(motion.camera_seconds, 1e-3f);
}

// The renderer's and the host's side of a frame the effects are made for.
struct ClassicFrame {
    assets::LookNow look;
    std::shared_ptr<const assets::Skate1PostFx> skate1; // loaded and picked, else null
    std::shared_ptr<const assets::Skate2PostFx> skate2;
    std::optional<std::uint32_t> skate2_region;         // Skate 2's painted bloom layer at the camera
    PresentationMotion motion;
    float dt = 0.f;       // presentation seconds (a menu does not hold it)
    float exposure = 1.f; // Skate 1's own, on its map
    bool skate1_map = false, overhaul_depth_of_field = false;
    bool bloom_on = true; // the player has not switched bloom off (--no-bloom)
};

// A frame with picture settings of its own, which win: the park post set (park worlds, a cutscene's / Party Play's take, the photo
// picker, Hall of Meat, zombie mode), a debug view, a frame without the map.
inline bool classic_keeps_own(const render::FrameParams& p) {
    return p.ice_postfx || p.park_items.skatepark || p.map_view != render::MapView::lit || !p.show_map;
}

class ClassicEffects {
public:
    // Call once a frame while the look asks for anything but Skate 3's effects, with `shown`: this frame's own copy of FrameParams.
    // Returns whose vignette picture the fisheye pass needs: true Skate 2's, false Skate 3's, nullopt: no lens is drawn (keep it).
    std::optional<bool> apply(render::FrameParams& shown, const ClassicFrame& f) {
        const bool own = f.motion.own_picture || classic_keeps_own(shown);
        const std::optional<bool> others = shown.lens.enabled ? std::optional<bool>{false} : std::nullopt;
        const auto look = f.look.effects_off ? assets::HudGame::skate3 : f.look.effects;
        if (look != assets::HudGame::skate2) bloom_ = {}; // a fresh one starts on the default set, as the game's does
        if (look != assets::HudGame::skate1) intensity_ = {};
        const bool drawn_last = std::exchange(drawn_, false);
        if (f.look.effects_off) { // no bloom; the last colour step (bloom.native_output) still runs
            if (!own) shown.bloom.enabled = false;
            return false;
        }
        if (look == assets::HudGame::skate2 && f.skate2) {
            const auto bloom = bloom_.update(*f.skate2, f.skate2_region, f.dt);
            if (own) return others;
            // both games' glow is drawn with `bloom` on, which a map without a bloom collection of its own leaves off
            if (f.bloom_on) shown.bloom.enabled = true;
            shown.classic.skate2 = f.skate2;
            shown.classic.skate2_bloom = bloom;
            if (shown.lens.enabled) return false; // a shot's (or Cameraman's) lens is on: never two warps
            shown.lens.enabled = true;
            for (std::size_t i = 0; i < 3; ++i) shown.lens.warp[i] = f.skate2->lens_warp[i];
            shown.lens.warp[3] = 0.f;
            shown.lens.vignette_uv_offset[0] = shown.lens.vignette_uv_offset[2] = shown.lens.vignette_uv_offset[3] = 0.f;
            shown.lens.vignette_uv_offset[1] = 0.25f; // (skate2_postfx INTEGRATION: as the Cameraman setting draws it)
            shown.lens.tint[0] = shown.lens.tint[2] = shown.lens.tint[3] = 0.f;
            shown.lens.tint[1] = 1.f;
            return true;
        }
        if (look == assets::HudGame::skate1 && f.skate1) {
            if (!f.motion.own_picture) intensity_.update(*f.skate1, f.motion.seconds, f.motion.speed, f.motion.input, f.motion.multiplier);
            if (own) return others;
            drawn_ = true;
            if (f.bloom_on) shown.bloom.enabled = true;
            shown.classic.skate1 = shown.lens.enabled ? without_lens(f.skate1) : f.skate1;
            auto& s = shown.classic.skate1_frame;
            s.intensity = intensity_.value();
            s.bail = f.motion.bail;
            // (the renderer adds the size, the cameras, the skater's mark and HDR, and turns the blurs off in Performance Mode)
            s.still = !drawn_last || f.motion.cut || !(f.motion.seconds > 0.f);
            s.bloom = shown.bloom.enabled;
            s.far_blur = !f.overhaul_depth_of_field;
            s.motion_blur = true;
            s.previous_seconds = f.motion.camera_seconds;
            s.colour_cube = shown.bloom.colour_grade;
            s.tone_curve = !f.skate1_map;
            s.exposure = f.exposure;
            s.brightness = std::sqrt(shown.user_exposure); // (skate1_postfx INTEGRATION section 4)
            return others;
        }
        return false; // still loading, or it failed: Skate 3's
    }

private:
    // Skate 1's last pass bends the picture itself: under another lens it gets one without warp or vignette.
    std::shared_ptr<const assets::Skate1PostFx> without_lens(const std::shared_ptr<const assets::Skate1PostFx>& fx) {
        if (flat_of_ != fx) {
            auto flat = std::make_shared<assets::Skate1PostFx>(*fx);
            flat->lens_adjust = flat->lens_upscale = {1.f, 1.f};
            flat->lens_warp = {0.f, 0.f};
            flat->vignette = 0.f;
            flat_ = std::move(flat);
            flat_of_ = fx;
        }
        return flat_;
    }

    assets::Skate2BloomBlend bloom_;
    assets::Skate1Intensity intensity_;
    std::shared_ptr<const assets::Skate1PostFx> flat_of_, flat_;
    bool drawn_ = false; // Skate 1's passes drew the last frame: without that there is no previous camera to blur from
};

} // namespace skate3::viewer
