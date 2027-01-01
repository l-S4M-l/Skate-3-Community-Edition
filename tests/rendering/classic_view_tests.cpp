// SPDX-License-Identifier: GPL-3.0-only
// ==== Classic Look ==== (viewer/classic_view.hpp) what one frame gets for the picked game's effects: which shots keep their own picture, never
// two lens warps, Screen Effects Off, Skate 1's frame values, and a load that fails once. Made-up values: no game data.
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/viewer/classic_view.hpp"

#include <cstdio>
#include <stdexcept>
#include <thread>

using namespace skate3;
using viewer::ClassicEffects;
using viewer::ClassicFrame;

namespace {
int failures = 0;
void check(bool ok, const char* what) { if (!ok) ++failures, std::fprintf(stderr, "FAIL: %s\n", what); }

render::FrameParams play() {
    render::FrameParams p;
    p.bloom.enabled = p.bloom.native_output = p.bloom.colour_grade = true;
    return p;
}
assets::Skate1Curve flat(float v) {
    assets::Skate1Curve c;
    c.count = 2, c.x = {0.f, 1.f}, c.y = {v, v};
    return c;
}
ClassicFrame skate2() {
    auto fx = std::make_shared<assets::Skate2PostFx>();
    fx->blooms[assets::attrib_hash64("bloom")] = {0.5f, 0.f, 1.f, 1.f};
    fx->lens_warp = {0.72f, 0.9f, 1.f};
    ClassicFrame f;
    f.look.effects = assets::HudGame::skate2;
    f.skate2 = fx;
    f.dt = f.motion.seconds = 1.f / 60.f;
    return f;
}
ClassicFrame skate1() {
    auto fx = std::make_shared<assets::Skate1PostFx>();
    fx->calm = flat(0.f), fx->wild = flat(1.f), fx->multiplier = flat(0.f);
    fx->rise_seconds = fx->fall_seconds = 1.f;
    fx->lens_adjust = {2.f, 2.f}, fx->lens_upscale = {0.45f, 0.45f}, fx->lens_warp = {0.1f, 0.1f}, fx->vignette = 0.5f;
    ClassicFrame f;
    f.look.effects = assets::HudGame::skate1;
    f.skate1 = fx;
    f.dt = f.motion.seconds = 1.f / 60.f;
    f.motion.input = true;
    return f;
}

// ==== motion blur ==== the same length of time is smeared at any frame rate, and never across a cut
void check_motion_blur() {
    render::FreeFlyCamera before, now;
    viewer::PresentationMotion motion;
    check(viewer::motion_blur_share(now, before, motion) == 0.f, "a view that stands still has no motion blur");
    now.position.z = 0.2f;
    check(std::abs(viewer::motion_blur_share(now, before, motion) - 0.5f) < 1e-4f, "half of a tick's way");
    now.position.z = 0.05f, motion.camera_seconds = 1.f / 240.f;
    check(std::abs(viewer::motion_blur_share(now, before, motion) - 2.f) < 1e-4f, "twice a 240th's: the same way");
    motion.cut = true;
    check(viewer::motion_blur_share(now, before, motion) == 0.f, "none on a teleport");
    motion.cut = false, now.position.z = 6.f;
    check(viewer::motion_blur_share(now, before, motion) == 0.f, "none when the view is somewhere else");
    now.position.z = 0.f, now.yaw = 0.1f;
    check(viewer::motion_blur_share(now, before, motion) > 0.f, "turning blurs");
    now.yaw = 1.f;
    check(viewer::motion_blur_share(now, before, motion) == 0.f, "a view the other way is a cut");
}

void check_skate2() {
    ClassicEffects effects;
    const auto f = skate2();
    auto p = play();
    check(effects.apply(p, f) == true, "Skate 2: its vignette picture");
    check(p.classic.skate2 == f.skate2 && !p.classic.skate1, "Skate 2's bloom");
    check(p.lens.enabled && p.lens.warp[0] == 0.72f && p.lens.warp[2] == 1.f && p.lens.vignette_uv_offset[1] == 0.25f && p.lens.tint[1] == 1.f, "its lens");

    p = play();
    p.lens.enabled = true, p.lens.warp[0] = 9.f;
    check(effects.apply(p, f) == false && p.lens.warp[0] == 9.f && p.classic.skate2, "another lens stays, on Skate 3's vignette; the bloom still");

    for (int own = 0; own < 5; ++own) {
        p = play();
        auto g = f;
        if (own == 0) p.ice_postfx = true;
        if (own == 1) p.park_items.skatepark = true;
        if (own == 2) p.map_view = render::MapView::albedo;
        if (own == 3) p.show_map = false;
        if (own == 4) g.motion.own_picture = true;
        check(!effects.apply(p, g) && !p.classic.skate2 && !p.lens.enabled && p.bloom.enabled, "a shot with its own picture keeps it");
    }
}

// A map without a bloom collection leaves `bloom` off: a picked game's glow switches it on, unless the player has bloom off.
void check_bloom_switch() {
    for (auto f : {skate1(), skate2()})
        for (const bool wanted : {true, false}) {
            ClassicEffects effects;
            auto p = play();
            p.bloom.enabled = false;
            f.bloom_on = wanted;
            effects.apply(p, f);
            check(p.bloom.enabled == wanted, "bloom on for the picked game's effects, only when the player wants bloom");
        }
    ClassicEffects effects;
    auto p = play();
    p.bloom.enabled = false;
    auto f = skate2();
    f.skate2 = nullptr; // still loading: Skate 3's, untouched
    effects.apply(p, f);
    check(!p.bloom.enabled, "and only then");
}

void check_off() {
    ClassicEffects effects;
    ClassicFrame f;
    f.look.effects_off = true;
    auto p = play();
    check(effects.apply(p, f) == false, "Off: Skate 3's vignette");
    check(!p.bloom.enabled && p.bloom.native_output && p.bloom.colour_grade && !p.lens.enabled && !p.classic.skate1 && !p.classic.skate2,
          "Off: no bloom, no lens, the last colour step stays");
    p = play();
    p.ice_postfx = true;
    effects.apply(p, f);
    check(p.bloom.enabled, "Off leaves a shot's own picture");
}

void check_skate1() {
    ClassicEffects effects;
    auto f = skate1();
    auto p = play();
    p.user_exposure = 4.f;
    check(!effects.apply(p, f), "Skate 1 draws no lens pass");
    const auto first = p.classic.skate1_frame;
    check(p.classic.skate1 == f.skate1 && !p.lens.enabled, "Skate 1's passes, FrameParams::lens off");
    check(first.still && first.bloom && first.far_blur && first.motion_blur && first.colour_cube && first.tone_curve && !first.scene_weight &&
          first.brightness == 2.f && first.exposure == 1.f, "the first frame: everything but the motion blur");
    p = play();
    effects.apply(p, f);
    check(!p.classic.skate1_frame.still && p.classic.skate1_frame.intensity > 0.f, "then it moves, and playing makes it wilder");
    const float wild = p.classic.skate1_frame.intensity;

    f.motion.seconds = 0.f;
    p = play();
    effects.apply(p, f);
    check(p.classic.skate1_frame.still && p.classic.skate1_frame.intensity == wild, "a pause holds the value and stops the blur");
    f.motion.seconds = f.dt, f.motion.cut = true;
    p = play();
    effects.apply(p, f);
    check(p.classic.skate1_frame.still, "no blur across a teleport");
    f.motion.cut = false;
    check(!p.classic.skate1_frame.bail, "no bail, none drawn");
    f.motion.bail = assets::Skate1Bail{0.5f, 0.25f, 1.f, 0.f};
    p = play();
    effects.apply(p, f);
    check(p.classic.skate1_frame.bail && p.classic.skate1_frame.bail->pain == 0.25f, "a bail reaches the passes");
    f.motion.bail.reset();

    p = play();
    p.ice_postfx = true;
    effects.apply(p, f);
    p = play();
    effects.apply(p, f);
    check(p.classic.skate1_frame.still, "nor from before a cutscene's shot");

    f.skate1_map = true, f.exposure = 1.5f, f.overhaul_depth_of_field = true, f.bloom_on = false;
    p = play();
    p.bloom.enabled = false;
    effects.apply(p, f);
    const auto& s = p.classic.skate1_frame;
    check(!s.tone_curve && s.exposure == 1.5f, "Skate 1's own map");
    check(!s.bloom && !s.far_blur && s.motion_blur, "--no-bloom; the Graphics Overhaul's depth of field replaces the far blur");

    p = play();
    p.lens.enabled = true;
    effects.apply(p, f);
    const auto flat_lens = p.classic.skate1;
    check(flat_lens && flat_lens != f.skate1 && flat_lens->lens_warp[0] == 0.f && flat_lens->lens_upscale[0] == 1.f && flat_lens->lens_adjust[0] == 1.f &&
          flat_lens->vignette == 0.f, "under a shot's lens: Skate 1's without its own warp");
    p = play();
    p.lens.enabled = true;
    effects.apply(p, f);
    check(p.classic.skate1 == flat_lens, "made once");
}

void check_load() {
    viewer::ClassicLoad<int> good, bad;
    int calls = 0;
    std::shared_ptr<const int> value;
    for (int i = 0; i < 2000 && (!value || !bad.failed()); ++i) {
        value = good.get([] { return std::make_shared<const int>(7); });
        bad.get([&calls]() -> std::shared_ptr<const int> { ++calls; throw std::runtime_error("made-up failure"); });
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    bad.get([&calls]() -> std::shared_ptr<const int> { ++calls; return nullptr; });
    check(value && *value == 7 && !good.failed(), "a load arrives");
    check(bad.failed() && calls == 1, "a failed load is not tried again");
}
} // namespace

int main() {
    check_motion_blur();
    check_skate2();
    check_bloom_switch();
    check_off();
    check_skate1();
    check_load();
    std::printf(failures ? "classic view: %d failures\n" : "classic view: ok\n", failures);
    return failures ? 1 : 0;
}
