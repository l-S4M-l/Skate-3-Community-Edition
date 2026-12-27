// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 effects ==== (assets/skate1_postfx.hpp) the curves, the director's value at several frame rates and the passes' constants on
// made-up values, with camera cuts; then, with the player's Skate 1 (SKATE1_DATA: its disc image or data folder; skipped without it), the
// reader, and that the parts of the game's passes the port leaves out are off on that disc.
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/skate1_postfx.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace skate3::assets;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) { if (!ok) ++failures, std::fprintf(stderr, "FAIL: %s\n", what.c_str()); }
bool near_to(float a, float b, float tolerance = 1e-5f) { return std::fabs(a - b) <= tolerance; }

Skate1Curve line(std::initializer_list<std::pair<float, float>> points) {
    Skate1Curve c;
    for (const auto& [x, y] : points) c.x[c.count] = x, c.y[c.count++] = y;
    return c;
}
Skate1PostFx made_up() {
    Skate1PostFx fx;
    const auto flat = [](float v) { return line({{0.f, v}, {1.f, v}}); };
    fx.near_set = {flat(0.1f), line({{0.f, 1.f}, {1.f, 3.f}}), flat(0.5f), flat(0.25f), flat(0.2f), flat(0.9f), flat(1.f), flat(1.1f), flat(0.8f), flat(0.05f)};
    fx.far_set = {flat(0.f), flat(1.f), flat(0.5f), flat(0.f), flat(0.f), flat(1.f), flat(1.f), flat(1.f), flat(1.f), flat(0.f)};
    fx.near_distance = flat(4.f), fx.far_distance = flat(50.f);
    fx.bloom_threshold = line({{0.f, 0.1f}, {1.f, 0.3f}}), fx.bloom_low = flat(1.f), fx.bloom_med = line({{0.f, 1.f}, {1.f, 2.f}});
    fx.grunge_radius = flat(0.6f), fx.grunge_feather = line({{0.f, 0.f}, {1.f, 1.f}}), fx.grunge_x = flat(0.5f), fx.grunge_y = flat(0.4f);
    fx.calm = line({{0.f, 0.f}, {10.f, 0.4f}}), fx.wild = line({{0.f, 0.3f}, {10.f, 0.9f}}), fx.multiplier = line({{1.f, 0.f}, {3.f, 1.f}});
    fx.rise_seconds = 20.f, fx.fall_seconds = 10.f, fx.smoothing = 0.95f, fx.multiplier_smoothing = 0.97f;
    fx.lens_adjust = {2.f, 2.f}, fx.lens_power = {1.5f, 2.f}, fx.lens_upscale = {0.45f, 0.45f}, fx.lens_warp = {0.07f, 0.07f}, fx.vignette = 0.25f;
    fx.far_blur = {50.f, 250.f, 1.f}, fx.blur_size = {1.f, 5.f, 0.5f, 4.5f}, fx.motion_blur = 1.f, fx.sky_bloom = {0.1f, 0.2f, 0.3f};
    return fx;
}

void check_curve() {
    const auto c = line({{1.f, 10.f}, {2.f, 20.f}, {2.f, 40.f}, {4.f, 60.f}});
    check(c.at(0.f) == 10.f && c.at(9.f) == 60.f, "flat outside the points");
    check(near_to(c.at(1.5f), 15.f) && near_to(c.at(3.f), 50.f), "straight between them");
    check(c.at(2.f) == 40.f, "two points at one place: a step");
    check(Skate1Curve{}.at(1.f) == 0.f, "no points");
}

// The game's own step (0x826F7618), once each 1/60 s.
struct Director {
    float ramp = 0.f, speed = 0.f, line = 0.f;
    float tick(const Skate1PostFx& fx, float v, bool input, float multiplier) {
        ramp = std::clamp(ramp + (input ? 1.f / 60.f / fx.rise_seconds : -1.f / 60.f / fx.fall_seconds), 0.f, 1.f);
        speed = speed * fx.smoothing + std::min(std::max(ramp, fx.calm.at(v)), fx.wild.at(v)) * (1.f - fx.smoothing);
        line = line * fx.multiplier_smoothing + fx.multiplier.at(multiplier) * (1.f - fx.multiplier_smoothing);
        return std::max(speed, line);
    }
};

void check_intensity() {
    const auto fx = made_up();
    // A ride: standing without input, pushing off, fast, a trick line, coasting, input let go. The same picture at the same moment
    // whatever the frame rate.
    const auto speed = [](int second) { return second < 2 ? 0.f : second < 12 ? 6.f : second < 20 ? 12.f : 3.f; };
    const auto input = [](int second) { return second >= 2 && second < 30; };
    const auto multiplier = [](int second) { return second >= 14 && second < 17 ? 2.5f : 1.f; };
    Director game;
    Skate1Intensity at30, at60, at144;
    float worst30 = 0.f, worst60 = 0.f, worst144 = 0.f, highest = 0.f;
    for (int second = 0; second < 40; ++second) {
        const float v = speed(second), m = multiplier(second);
        const bool in = input(second);
        for (int i = 0; i < 30; ++i) at30.update(fx, 1.f / 30.f, v, in, m);
        for (int i = 0; i < 60; ++i) game.tick(fx, v, in, m), at60.update(fx, 1.f / 60.f, v, in, m);
        for (int i = 0; i < 144; ++i) at144.update(fx, 1.f / 144.f, v, in, m);
        const float want = std::max(game.speed, game.line);
        worst30 = std::max(worst30, std::fabs(at30.value() - want));
        worst60 = std::max(worst60, std::fabs(at60.value() - want));
        worst144 = std::max(worst144, std::fabs(at144.value() - want));
        highest = std::max(highest, want);
    }
    std::printf("director against the game's 1/60 s step over 40 s: 30 fps %.5f, 60 fps %.5f, 144 fps %.5f off at most (highest value %.3f)\n", worst30, worst60, worst144, highest);
    check(worst30 < 0.002f && worst60 < 0.0002f && worst144 < 0.002f, "the same value at 30, 60 and 144 frames a second");
    check(highest > 0.7f, "the ride was wild at some moment");

    Skate1Intensity a;
    check(a.value() == 0.f, "a world just loaded is calm");
    a.update(fx, 1.f, 10.f, false);
    check(near_to(a.value(), 0.4f, 0.03f), "without input: the calm curve");
    const float held = a.value();
    a.update(fx, 0.f, 0.f, true, 3.f);
    a.update(fx, -1.f, 0.f, true, 3.f);
    check(a.value() == held, "a pause holds it");
    a.update(fx, 1e6f, 10.f, true);
    check(near_to(a.value(), 0.9f), "a long frame settles on the wild curve and no further");
    a.update(fx, 1e6f, 0.f, false, 3.f);
    check(near_to(a.value(), 1.f), "the multiplier counts when it is the higher one");
    a.update(fx, 1e6f, std::nanf(""), false, std::nanf(""));
    check(a.value() == 0.f, "a speed that is no number is none");
}

// The renderer's perspective_reverse_z x a camera at `eye` turned by `yaw` (0 looks along -z).
std::array<float, 16> camera(float eye_x, float eye_y, float eye_z, float yaw, float aspect = 16.f / 9.f, float near_plane = 0.1f) {
    const float f = 1.5f, c = std::cos(yaw), s = std::sin(yaw);
    // view: right (c, 0, s), up (0, 1, 0), back (-s, 0, c)
    const float view[16]{c, 0.f, -s, 0.f, 0.f, 1.f, 0.f, 0.f, s, 0.f, c, 0.f, -(c * eye_x + s * eye_z), -eye_y, -(-s * eye_x + c * eye_z), 1.f};
    const float projection[16]{f / aspect, 0.f, 0.f, 0.f, 0.f, -f, 0.f, 0.f, 0.f, 0.f, 0.f, -1.f, 0.f, 0.f, near_plane, 0.f};
    std::array<float, 16> out{};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 4; ++k) out[static_cast<std::size_t>(column * 4 + row)] += projection[k * 4 + row] * view[column * 4 + k];
    return out;
}
std::array<float, 4> times(const std::array<float, 16>& m, const std::array<float, 4>& v) {
    std::array<float, 4> out{};
    for (std::size_t row = 0; row < 4; ++row)
        for (std::size_t column = 0; column < 4; ++column) out[row] += m[column * 4 + row] * v[column];
    return out;
}
bool moves(const Skate1PostConstants& c) { return c.blur[3] > 0.f; }
bool identity(const std::array<float, 16>& m) {
    for (std::size_t i = 0; i < 16; ++i) if (m[i] != (i % 5 == 0 ? 1.f : 0.f)) return false;
    return true;
}

void check_constants() {
    const auto fx = made_up();
    using Row = std::array<float, 4>;
    const auto row_is = [](const Row& a, const Row& b) { return near_to(a[0], b[0]) && near_to(a[1], b[1]) && near_to(a[2], b[2]) && near_to(a[3], b[3]); };
    Skate1PostFrame frame;
    frame.intensity = 0.5f, frame.width = 1280, frame.height = 720;
    frame.view_projection = frame.previous_view_projection = camera(100.f, 5.f, -900.f, 0.3f);
    frame.skater_mark = true, frame.exposure = 1.25f;
    const auto c = skate1_post_constants(fx, frame);
    check(near_to(c.scene[0], 1.41f) && c.scene[1] == 1.f && c.scene[2] == 0.f && c.scene[3] == 0.f, "the scene's gain, no tone curve, no hdr");
    check(row_is(c.bloom, {0.2f, 1.f, 1.5f, 0.f}) && c.blooms(), "bloom at the middle of its curves");
    check(row_is(c.sky, {0.08f, 0.16f, 0.24f, 4.f}), "the sky's weight without the exposure; four scene pixels a bloom pixel");
    check(row_is(c.bloom_step, {1.f / 320.f, 1.f / 180.f, 1.f / 80.f, 1.f / 45.f}), "at 1280 x 720: one texel of Skate 1's own bloom targets");
    // near: contrast 2 about 0.5, greyscale 0.25, brightness 0.1
    check(row_is(c.near_set[0], {2.f * (0.75f + 0.075f), 2.f * 0.15f, 2.f * 0.025f, 0.1f - 0.5f}), "the near set's red row");
    check(row_is(c.near_set[1], {2.f * 0.075f, 2.f * (0.75f + 0.15f), 2.f * 0.025f, 0.1f - 0.5f}), "its green row");
    check(row_is(c.near_set[2], {2.f * 0.075f, 2.f * 0.15f, 2.f * (0.75f + 0.025f), 0.1f - 0.5f}), "its blue row");
    check(row_is(c.near_set[3], {0.9f, 1.f, 1.1f, 0.2f}) && c.near_set[4][0] == 0.8f && c.near_set[4][1] == 0.05f, "its colour and what follows");
    check(row_is(c.far_set[0], {1.f, 0.f, 0.f, 0.f}) && row_is(c.far_set[1], {0.f, 1.f, 0.f, 0.f}) && row_is(c.far_set[2], {0.f, 0.f, 1.f, 0.f}), "a set that changes nothing");
    check(row_is(c.distance, {4.f, 50.f, 0.1f, 1.f}), "the distances, the camera's near plane, the mark");
    check(near_to(c.blur[0], 50.f) && near_to(c.blur[1], 1.f / 200.f) && near_to(c.blur[2], 1.f), "the far blur");
    check(near_to(c.blur_step[0], 1.f / 640.f) && near_to(c.blur_step[1], 1.f / 360.f) && near_to(c.blur_step[2], 1.75f), "its taps at this exposure");
    check(row_is(c.grunge, {0.5f, 0.4f, 0.6f, 2.f}) && row_is(c.lens, {2.f, 2.f, 1.5f, 2.f}) && row_is(c.lens_scale, {0.45f, 0.45f, 0.07f, 0.07f}), "lens and grunge");
    check(row_is(c.finish, {0.25f, 1.f, 0.f, 10000.f}) && row_is(c.killed_it[1], {0.f, 1.f, 0.f, 0.f}), "the finish");
    frame.intensity = 0.f;
    check(near_to(skate1_post_constants(fx, frame).grunge[3], 1e4f, 1.f), "a feather of nothing is a hard edge, not a division by zero");
    frame.intensity = 0.5f;

    // the player's brightness and another game's scene
    frame.brightness = 0.8f, frame.exposure = 1.f, frame.tone_curve = true, frame.scene_weight = true, frame.hdr = true;
    const auto other = skate1_post_constants(fx, frame);
    check(near_to(other.scene[1], 1.25f) && other.scene[2] == 1.f && other.scene[3] == 1.f && other.bloom[3] == 1.f && near_to(other.sky[0], 0.125f), "brightness, tone curve, weights, hdr");
    frame.brightness = 1.f, frame.tone_curve = frame.scene_weight = frame.hdr = false;

    // the switches
    frame.bloom = frame.far_blur = frame.motion_blur = frame.colour_cube = false;
    const auto off = skate1_post_constants(fx, frame);
    check(!off.blooms() && !off.blurs() && off.blur[2] == 0.f && !moves(off) && off.finish[1] == 0.f, "everything off leaves its passes out");
    frame.motion_blur = true;
    check(skate1_post_constants(fx, frame).blurs() && skate1_post_constants(fx, frame).blur[2] == 0.f, "motion blur alone");
    frame.motion_blur = false, frame.far_blur = true;
    check(skate1_post_constants(fx, frame).blurs() && !moves(skate1_post_constants(fx, frame)), "far blur alone");
    frame.bloom = frame.motion_blur = frame.colour_cube = true;

    // the motion: a world point's place on the screen before
    frame.previous_view_projection = camera(100.2f, 5.f, -900.1f, 0.31f);
    const auto moving = skate1_post_constants(fx, frame);
    check(moves(moving) && near_to(moving.blur[3], 45.f, 1e-3f), "the camera moved a tick ago");
    const Row point{95.f, 4.f, -920.f, 1.f};
    const auto now = times(frame.view_projection, point), before = times(frame.previous_view_projection, point);
    const auto got = times(moving.reproject, {now[0] / now[3], now[1] / now[3], now[2] / now[3], 1.f});
    check(near_to(got[0] / got[3], before[0] / before[3], 1e-3f) && near_to(got[1] / got[3], before[1] / before[3], 1e-3f) && near_to(got[3], before[3] / now[3], 1e-3f),
          "a pixel's place in the previous picture");
    frame.previous_seconds = 1.f / 120.f;
    check(near_to(skate1_post_constants(fx, frame).blur[3], 90.f, 1e-3f), "half a tick apart: twice the motion, so a fast screen blurs as much");
    frame.previous_seconds = 1.f / 60.f;

    // no smear
    const auto quiet = [&](const std::string& what) { const auto q = skate1_post_constants(fx, frame); check(!moves(q) && identity(q.reproject) && q.blurs(), what); };
    frame.still = true, quiet("a cut the caller knows of"), frame.still = false;
    frame.previous_seconds = 0.f, quiet("no time passed"), frame.previous_seconds = 1.f / 60.f;
    frame.previous_view_projection = camera(300.f, 5.f, -900.f, 0.3f), quiet("a teleport the caller did not mention");
    frame.previous_view_projection = camera(100.f, 5.f, -900.f, 1.9f), quiet("a cut to another direction he did not mention");
    frame.previous_view_projection = {}, quiet("no previous camera");
    frame.previous_view_projection = camera(100.2f, 5.f, -900.1f, 0.31f), frame.skater_mark = false, quiet("no mark of the skater: he would smear");
    frame.skater_mark = true, frame.view_projection = {};
    const auto broken = skate1_post_constants(fx, frame);
    check(!broken.blurs() && broken.distance[2] == 0.f, "no usable camera: no blur at all");

    // other window shapes and sizes
    frame.width = 3440, frame.height = 1440;
    const auto wide = skate1_post_constants(fx, frame);
    check(near_to(wide.bloom_step[1], 1.f / 180.f) && near_to(wide.bloom_step[0] * 3440.f, wide.bloom_step[1] * 1440.f, 1e-3f) && wide.sky[3] == 8.f, "a wide window: round glows, as high as at 720 lines");
    const auto s720 = skate1_post_sizes(1280, 720), s4k = skate1_post_sizes(3840, 2160), small = skate1_post_sizes(1, 1);
    using Size = std::array<std::uint32_t, 2>;
    check(s720.bloom0 == Size{320, 180} && s720.bloom1 == Size{80, 45} && s720.half == Size{640, 360}, "Skate 1's own sizes at 720 lines");
    check(s4k.bloom0 == Size{320, 180} && s4k.half == Size{1920, 1080} && small.bloom0 == Size{1, 1} && small.bloom1 == Size{1, 1} && small.half == Size{1, 1}, "at 4K and at nothing");
}

// The four sets of a bail over the ordinary one (0x82745928).
void check_bail() {
    auto fx = made_up();
    const auto flat = [](float v) { return line({{0.f, v}, {1.f, v}}); };
    const Skate1EffectSet ordinary = fx;
    const auto phase = [&](Skate1PostFx::BailPhase& p, float radius, float from, float to) {
        static_cast<Skate1EffectSet&>(p) = ordinary;
        p.grunge_radius = flat(radius), p.grunge_feather = flat(0.25f), p.from = from, p.to = to, p.keeps = line({{0.f, 1.f}, {1.f, 0.f}});
        p.corner_radius = flat(0.5f), p.corner_feather = flat(0.5f);
    };
    phase(fx.fall, 0.2f, 0.f, 2.f), phase(fx.pain, 0.3f, 0.f, 4.f), phase(fx.impact, 0.1f, 1.f, 3.f), phase(fx.rest, 0.5f, 1.f, 2.f);
    fx.impact.grunge_x = line({{0.f, 0.f}, {1.f, 1.f}});
    Skate1PostFrame frame;
    frame.intensity = 0.5f, frame.width = 1280, frame.height = 720;
    const auto at = [&](std::optional<Skate1Bail> bail) { return frame.bail = bail, skate1_post_constants(fx, frame); };
    const auto plain = at({}).grunge;
    check(at(Skate1Bail{}).grunge == plain, "a bail's first moment is the ordinary picture");
    const auto falling = at(Skate1Bail{1.f, 0.f, 0.f, 0.f}).grunge;
    check(near_to(falling[2], 0.4f) && near_to(falling[3], 3.f), "half way down: half of each, the feather blended as the slope it is uploaded as");
    const auto hurt = at(Skate1Bail{2.f, 4.f, 0.f, 0.f}).grunge;
    check(near_to(hurt[2], 0.3f), "all of the pain covers all of the fall");
    const auto corners = at(Skate1Bail{2.f, 4.f, 0.f, 0.f}).finish;
    check(near_to(corners[2], 0.5f) && near_to(corners[3], 2.f), "a bail's hard corners: from half way out, over as much again");
    const auto hit = at(Skate1Bail{2.f, 2.f, 3.f, 0.f}).grunge;
    check(near_to(hit[2], 0.1f) && near_to(hit[0], 0.5f), "the hit's own values are read at how far the pain has come");
    check(near_to(at(Skate1Bail{0.f, 0.f, 2.f, 0.f}).grunge[2], 0.35f), "half a hit");
    check(near_to(at(Skate1Bail{2.f, 4.f, 9.f, 2.f}).grunge[2], 0.5f), "lying still covers everything before");
    check(near_to(at(Skate1Bail{2.f, 0.f, 0.f, 0.5f}).grunge[2], 0.2f), "not yet at rest");
    check(at(Skate1Bail{NAN, NAN, NAN, NAN}).grunge == at(Skate1Bail{}).grunge, "no number is no bail");
}

void check_disc(const std::filesystem::path& data) {
    const auto shared = load_skate1_postfx(data);
    const auto& fx = *shared;
    const auto rises = [](const Skate1Curve& c, std::size_t count) {
        if (c.count != count) return false;
        for (std::size_t i = 1; i < count; ++i) if (!(c.x[i] >= c.x[i - 1])) return false;
        return true;
    };
    for (const auto* set : {&fx.near_set, &fx.far_set})
        for (const auto* c : {&set->brightness, &set->contrast, &set->contrast_midpoint, &set->greyscale, &set->colour_intensity, &set->red, &set->green, &set->blue, &set->post_modulate, &set->post_brightness})
            check(rises(*c, 4), "a grade curve has four points in order");
    for (const auto* p : {&fx.fall, &fx.pain, &fx.impact, &fx.rest}) check(p->to > p->from && rises(p->grunge_radius, 4), "a bail's phase has a length and curves");
    for (const auto* p : {&fx.fall, &fx.pain, &fx.rest}) check(p->keeps.at(0.f) == 1.f && p->keeps.at(1.f) == 0.f, "a phase starts with the picture before it and ends with its own");
    Skate1PostFrame riding;
    riding.intensity = fx.calm.at(5.f), riding.width = 1280, riding.height = 720;
    const float clean = skate1_post_constants(fx, riding).grunge[2];
    riding.bail = Skate1Bail{fx.fall.to, 0.f, 0.f, 0.f};
    check(skate1_post_constants(fx, riding).grunge[2] < 0.6f && clean > 1.2f, "riding is clean, a bail is dirty");
    const auto bail = skate1_post_constants(fx, riding).finish;
    check(near_to(bail[2], 0.5f) && near_to(bail[3], 2.f) && near_to(fx.rest.corner_radius.at(1.f), 0.3f), "a bail's hard corners: from 0.5 on, 0.3 lying still");
    check(rises(fx.calm, 8) && rises(fx.wild, 16) && rises(fx.multiplier, 4), "the director's curves");
    for (const float v : {0.f, 3.f, 8.f, 15.f, 25.f}) check(fx.calm.at(v) < fx.wild.at(v), "calm is under wild at every speed");
    check(fx.rise_seconds > 1.f && fx.rise_seconds < 120.f && fx.fall_seconds > 1.f && fx.fall_seconds < 120.f, "it takes a while to get wild");
    check(fx.smoothing > 0.f && fx.smoothing < 1.f && fx.multiplier_smoothing > 0.f && fx.multiplier_smoothing < 1.f, "both values ease");
    check(fx.grunge.width == 1024 && fx.grunge.height == 512 && fx.grunge.rgba.size() == 1024u * 512u * 4u, "the grunge picture");
    check(fx.far_blur[0] > 0.f && fx.far_blur[1] > fx.far_blur[0] && fx.motion_blur > 0.f, "far and motion blur");

    // What the port leaves out of the game's passes is off at every value of the director: the negative picture, the film noise (x 0 + 1) and
    // the mix by the stencil. The hard corners' ring lies outside the screen while he rides.
    std::vector<std::uint8_t> files[2];
    for (int i = 0; i < 2; ++i) {
        skate3::io::ifstream in(data / "db" / (i ? "skater.bin" : "skater.vlt"), std::ios::binary);
        files[i].assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const auto db = AttribDatabase::load(files[0], files[1], files[0], files[1]);
    const auto* game = db.find_collection(0x716E979EFF5B29C8ull, attrib_hash64("game"));
    const auto range = [&](std::uint64_t field) { // the lowest and highest of a four-point curve
        const auto raw = db.resolve_field(*game, field)->value->raw;
        std::array<float, 2> out{1e9f, -1e9f};
        for (std::size_t i = 32; i < 48; i += 4) {
            const auto v = std::bit_cast<float>(std::uint32_t{raw[i]} << 24 | std::uint32_t{raw[i + 1]} << 16 | std::uint32_t{raw[i + 2]} << 8 | raw[i + 3]);
            out = {std::min(out[0], v), std::max(out[1], v)};
        }
        return out;
    };
    for (const char* name : {"near_negative", "far_negative"}) check(range(attrib_hash64(name))[1] <= 0.5f, std::string(name) + " is off");
    for (const char* name : {"noise_modulate_red", "noise_modulate_green", "noise_modulate_blue"}) check(range(attrib_hash64(name)) == std::array<float, 2>{0.f, 0.f}, std::string(name) + " is 0");
    for (const char* name : {"noise_brightness_red", "noise_brightness_green", "noise_brightness_blue"}) check(range(attrib_hash64(name)) == std::array<float, 2>{1.f, 1.f}, std::string(name) + " is 1");
    check(range(0xB7806D9E1BAF15C9ull) == std::array<float, 2>{0.f, 0.f}, "the stencil's mix is 0");
    float corner = 0.f; // the furthest corner from the grunge's middle, the measure both rings are in
    for (std::size_t i = 0; i < 4; ++i)
        corner = std::max(corner, 2.f * std::hypot(std::max(fx.grunge_x.y[i], 1.f - fx.grunge_x.y[i]), std::max(fx.grunge_y.y[i], 1.f - fx.grunge_y.y[i])));
    check(range(0xBC7263966D44EB65ull)[0] >= corner - 1e-3f, "the hard corners' ring lies outside the screen");
    std::printf("the disc: calm at 0 / 5 / 10 m/s %.3f %.3f %.3f, wild %.3f %.3f %.3f\n", fx.calm.at(0.f), fx.calm.at(5.f), fx.calm.at(10.f), fx.wild.at(0.f), fx.wild.at(5.f), fx.wild.at(10.f));
}
} // namespace

int main() try {
    check_curve();
    check_intensity();
    check_constants();
    check_bail();
    bool missing = false;
    try { (void)load_skate1_postfx("no such folder"); } catch (const std::exception&) { missing = true; }
    check(missing, "a folder without the files says so");
    if (const auto data = find_skate1_data()) check_disc(*data);
    else std::puts("no Skate 1 data: its values are not checked");
    std::puts(failures ? "skate 1 effects: FAILED" : "skate 1 effects ok");
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
