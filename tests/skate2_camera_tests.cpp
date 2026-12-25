// ==== skate 1 / 2 physics ==== Skate 2's camera rules (CameraRig::set_skate2), one block per rule of research/SKATE2_PHYSICS.md "Camera".
// The source file itself is compiled in, for the parts inside it. Needs no game files: the shots and settings are made up here.
#include "../src/camera_rig.cpp"
#include "skate3/camera_sweep.hpp"
#include <cstdio>

namespace skate3::research {
struct Skate2CameraTest {
    using Impl = CameraRig::Impl;
    static Impl& of(CameraRig& rig) { return *rig.impl_; }
};
} // namespace skate3::research

using namespace skate3::research;
using Impl = Skate2CameraTest::Impl;
namespace {
int failures = 0;
void check(bool ok, const char* what) { if (!ok) { ++failures; std::printf("FAIL %s\n", what); } }
bool near(float a, float b, float by = 1e-5f) { return std::fabs(a - b) <= by; }
bool near(const V& a, const V& b, float by = 1e-5f) { return near(a[0], b[0], by) && near(a[1], b[1], by) && near(a[2], b[2], by); }
constexpr float dt = 1.f / 60.f;

CameraPointGraph8 line_graph(float from, float to) { // y from `from` to `to` over x 0..1
    CameraPointGraph8 g;
    for (int i = 0; i < 8; ++i) { g.x[i] = i / 7.f; g.y[i] = from + (to - from) * i / 7.f; }
    return g;
}
CameraProfile profile() {
    CameraProfile p; CameraSettings& s = p.settings;
    for (AngleSettings* a : {&s.heading, &s.elevation, &s.pan, &s.tilt}) *a = {100.f, 1000.f, 300.f, 0.f, 0.f, 0.f};
    s.latch_curve = s.input_curve = line_graph(1.f, 0.f); s.pan_curve = line_graph(1.f, 1.f);
    s.anchor_speed = 1000; s.anchor_accel = 100000; s.latch_scale = .8f; s.input_scale = .88f; s.input_threshold = 1; s.latch_duration = s.input_duration = 3;
    s.distance_speed = 100; s.distance_accel = 100; s.distance_smoothing = .5f; s.min_distance = .5f; s.min_distance_wipeout = 1.5f;
    s.max_pitch = 1.4f; s.steering_threshold = .1f; s.avoid_horizon = 1; s.avoid_ease_out = 1;
    s.shake_impulse_magnitude = .5f; s.shake_impulse_decay = .02f; s.shake_data_fps = 90; s.shake_amplitude_top_speed = s.shake_frequency_top_speed = 1;
    s.drop_min_test = 1; s.drop_total_time = 3; s.drop_max_test = 20; s.drop_max_depth = 6; s.drop_min_depth = .5f; s.drop_min_velocity = 1.01f; s.drop_elevation = 45;
    s.drop_tracker_speed = s.drop_tracker_accel = 100; s.drop_elevation_curve = line_graph(0, 1);
    s.compass_response = .25f; s.compass_lineup_time = 1; s.compass_lineup_speed = .5f; s.compass_min_speed = 0; s.compass_max_speed = 5;
    ShotDefinition chase; chase.name = "chase"; chase.shot.distance = 4; chase.shot.anchor = 1; chase.shot.use_drop_predictor = true;
    ShotDefinition other = chase; other.name = "other"; other.shot.anchor = 0; other.shot.distance = 2;
    p.shots = {{"chase", chase}, {"other", other}};
    return p;
}
CameraSubject at(const V& p, const V& velocity = {}) {
    CameraSubject s; s.deck_position = s.board = p; s.velocity = velocity;
    s.com = s.damped_com = s.hips = add(p, {0, 1, 0}); s.head = add(p, {0, 1.7f, 0}); s.left_foot = s.right_foot = p;
    s.root_valid = true; s.root_x = {1, 0, 0}; s.root_y = {0, 1, 0}; s.root_z = {0, 0, 1}; s.root_position = p; s.ground_point = p;
    return s;
}
std::string wanted = "chase";
CameraGraphFacts seen;
CameraGraphChoice graph(const CameraGraphFacts& f) { seen = f; return {wanted, wanted, -1.f, -1.f}; }
struct Fresh { // a rig on Skate 2's rules, and its insides
    CameraRig rig{profile()};
    Impl* m;
    Fresh() { rig.set_skate2(graph); m = &Skate2CameraTest::of(rig); wanted = "chase"; }
};
Subj subject() { Subj s; s.last_valid_ground_up = s.ground_normal = s.landing_normal = s.launch_normal = {0, 1, 0}; s.root_up = {0, 1, 0}; s.in_ground_physics = true; return s; }
CameraHit hit_at(const V& a, const V& b, float t, const V& normal) { CameraHit h; h.fraction = t; h.normal = normal; for (int i = 0; i < 3; ++i) h.position[i] = a[i] + (b[i] - a[i]) * t; return h; }
CameraCollisionFn wall(int axis, float place, float side) { // solid beyond `place`: free where (x - place) * side > 0
    return [=](const CamVec& a, const CamVec& b, float r) -> std::optional<CameraHit> {
        const float from = (a[axis] - place) * side - r, to = (b[axis] - place) * side - r;
        if (from < 0 || to >= 0) return std::nullopt;
        V n{}; n[axis] = side; return hit_at(a, b, from / (from - to), n); };
}

void speeds() {
    const V v{3, 9, 4}, ahead{0, 0, 1}, behind{0, 0, -1};
    check(skate2::subject_speed(v, ahead, false) == 5.f && skate2::subject_speed(v, behind, false) == -5.f, "the speed is the whole horizontal one, negative backwards");
    check(skate2::subject_speed(v, ahead, true) == -5.f && skate2::subject_speed(v, behind, true) == 5.f, "riding fakie, backwards is ahead");
}
void slopes() {
    const float a = .5f; const V slope{0, std::cos(a), std::sin(a)}; // falls away towards +z
    check(near(skate2::incline(slope, {0, 0, 1}), -a) && near(skate2::incline(slope, {0, 0, -1}), a) && near(skate2::incline(slope, {1, 0, 0}), 0), "the incline is along the board");
    check(near(skate2::incline(slope, {0, 1, 0}), -a), "a board on its end counts as facing +z");
    Fresh f; Impl& m = *f.m; Subj s = subject(); m.previous_physical.c[2] = {0, 0, 1};
    m.state.velocity_incline = m.state.frontside_angle = 9; m.update_incline_skate2(s);
    check(m.state.velocity_incline == 0 && m.state.frontside_angle == 0, "flat ground has no angles");
    s.last_valid_ground_up = s.ground_normal = slope; m.update_incline_skate2(s);
    check(near(m.state.velocity_incline, -a) && near(m.state.absolute_velocity_incline, a) && near(m.state.frontside_angle, atan_ratio(0, std::cos(a)*std::sin(a)), 1e-4f), "standing still faces uphill");
    m.state.anchor_velocity = {2, 0, 0}; m.update_incline_skate2(s); // straight across
    const float across = m.state.frontside_angle;
    check(near(std::fabs(across), kHalfPi, 1e-4f), "riding across is a quarter turn from uphill");
    m.state.flags |= 8; m.update_incline_skate2(s); check(near(m.state.frontside_angle, -across, 1e-4f), "a mirrored stance turns the side round");
    s.trajectory_valid = true; s.in_ground_physics = false; m.rig.height_mode = 1; m.state.anchor_velocity = {0, 0, 2}; m.update_incline_skate2(s);
    check(near(m.state.frontside_angle, -across, 1e-4f), "the air keeps the side of the take-off");
}
void air() {
    Fresh f; Impl& m = *f.m; Subj s = subject();
    m.previous_physical.c[2] = {0, 0, 1}; m.rig.height_mode = 1; m.rig.reference_height = 2; m.rig.previous_height = 1.5f; m.rig.positioner.position = {0, 3, -4}; m.state.flags = 0;
    s.in_ground_physics = false; s.trajectory_valid = true; s.landing_position = {0, 1, 6}; s.apex_position = {0, 2.5f, 3}; s.trajectory_duration = 2; s.trajectory_time = .5f;
    m.update_air_skate2(s);
    check(m.state.apex_height_ratio == 0 && near(m.state.trajectory_camera_distance, 5), "the height ratio has the camera's distance from the second tick on");
    check(m.rig.h_start == 2 && m.rig.h_end == 3 && m.rig.h_duration == 1.5f && m.rig.h_time == 0, "the height moves by the drop to the landing over the time left");
    m.update_air_skate2(s); check(near(m.state.apex_height_ratio, .5f), "height ratio = apex over camera distance");
    for (const float fall : {-3.f, -2.9f}) { m.rig.h_duration = m.rig.h_time = 0; s.landing_position[1] = fall; m.update_air_skate2(s); check((m.rig.h_duration > 0) == (fall > -3.f), "no height move for a drop of 3 m or more"); }
    m.rig.h_duration = m.rig.h_time = 0; m.state.flags |= 2; m.update_air_skate2(s); check(m.rig.h_duration == 0, "nor right after a teleport");
    const auto lean = [](float angle) { return V{std::sin(angle), std::cos(angle), 0}; };
    s.launch_normal = lean(1.3f); s.landing_normal = lean(.6f); m.update_air_skate2(s); check((m.state.flags & 0x10) != 0, "steep to steep is a re-entry");
    s.landing_normal = lean(.4f); m.update_air_skate2(s); check(!(m.state.flags & 0x10), "steep to flat is not");
    // The landing: the shake takes the ground and the speed of the tick before.
    m.state.ground_normal = {0, 1, 0}; m.state.previous_velocity = {0, -8, 0}; m.rig.height_mode = 0; s = subject(); m.S.shake_impulse_max_velocity = 16; m.shake[0].impulse = 0;
    m.update_air_skate2(s);
    ShakeEffect expected; expected.landing_impulse({0, 1, 0}, {0, -8, 0}, m.S);
    check(m.shake[0].impulse > 0 && m.shake[0].impulse == expected.impulse && m.state.landing_height_delta == 0, "a landing shakes with the last tick's fall");
    m.shake[0].impulse = 0; m.state.previous_velocity = {0, -8, 0}; m.update_air_skate2(s); check(m.shake[0].impulse == 0, "only the first tick on the ground");
}
void height() {
    Fresh f; Impl& m = *f.m; Rig& r = m.rig;
    const auto step = [&](unsigned mode, float old, float anchor) { r.height_mode = mode; r.reference_height = old; r.anchor[1] = anchor; m.update_height_skate2(dt); return r.reference_height; };
    r.h_duration = r.h_time = 0;
    check(near(step(0, 1, 2), 1.3f) && r.previous_height == 1, "the ground's height follows by 0.3 a tick");
    check(near(step(2, 1, 2), 1.05f), "a grind's by 0.05");
    check(step(1, 1, 2) == 1 && near(step(1, 3, 2), 2.7f), "in the air it only comes down");
    check(step(0, kMaxFloat, 2) == 2, "the first height is the anchor's own");
    r.h_start = 1; r.h_end = 3; r.h_duration = 2; r.h_time = .5f; check(step(1, 9, 9) == 1.5f && near(r.h_time, .5f + dt), "a height move is a straight line in time");
    r.flags_516 |= 0x40; check(near(step(1, 1, 2), 1.3f) && r.h_duration == 0, "a shot that follows in the air ends it");
}
void lag() {
    Fresh f; Impl& m = *f.m; Rig& r = m.rig; Subj s = subject();
    r.anchor = {0, 1, 0}; r.reference_height = 1; r.anchor_t.position = r.anchor; r.positioner.position = {0, 1, -2}; m.orientation.basis.c[2] = {0, 0, 1};
    const auto smoothing = [&] { r.anchor_t.position = r.anchor; m.update_anchor_skate2(dt, s); return r.anchor_p.smooth_min; };
    r.latch_time = 0; r.input_time = 0;
    check(smoothing() == 0, "no push, no lag");
    s.physically_pushing = true; check(smoothing() == 0, "a push above the pushing speed does not count");
    s.at_pushable_speed = true; check(near(smoothing(), .8f), "a push: the curve times its scale");
    s.physically_pushing = false; check(near(smoothing(), .8f * (1 - dt / 3)), "and it runs out over its own time");
    r.latch_time = 0; s.pumping_acceleration = 2; check(near(smoothing(), .88f), "a pump the same");
    r.positioner.position = {0, 1, -2.75f}; check(near(smoothing(), .88f * .5f), "less when the camera is far");
    r.positioner.position = {0, 1, -2}; r.velocity = {0, 0, -5}; check(near(smoothing(), 0), "none when it rides at the camera");
    r.velocity = {}; s.wiping_out = true; check(smoothing() == 0, "none in a fall"); s.wiping_out = false;
    r.flags_516 = 0; r.anchor_t.position = {9.9f, 1, 0}; m.update_anchor_skate2(dt, s); check(!(r.flags_516 & 8), "a jump under 10 m is followed");
    r.anchor_t.position = {10.1f, 1, 0}; m.update_anchor_skate2(dt, s);
    check(r.anchor_t.position == r.anchor && (r.flags_516 & 8) && r.disable_avoidance_time == 2.f && r.reset_time == .1f, "a longer one is a teleport");
}
void teleport() {
    Fresh f; Impl& m = *f.m; Rig& r = m.rig;
    r.anchor = {5, 2, 7}; r.heading_target = 1; r.elevation_target = .3f; r.heading_weight = r.elevation_weight = 1; r.h_duration = 3; r.positioner.available_distance = 6; r.avoidance_heading = 2.5f; r.latch_time = 1.2f;
    m.shake[0].impulse = .4f; m.teleport_rig_skate2();
    check(r.anchor_t.position == r.anchor && r.reference_height == 2 && near(r.heading.position, 1) && near(r.elevation.position, .3f) && r.positioner.distance_tracker.position == 6 && r.h_duration == 0 && r.heading_weight == 0, "a teleport sets every tracker to its goal");
    check(r.avoidance_heading == 2.5f && r.latch_time == 1.2f && m.shake[0].impulse == .4f, "and leaves the avoidance angle, the lag and the shake");
}
void anchor_change() {
    Fresh f; Impl& m = *f.m;
    for (int i = 0; i < 90; ++i) f.rig.update(at({0, 0, i * .1f}, {0, 0, 6}), dt);
    const V before = m.rig.positioner.position;
    wanted = "other"; f.rig.update(at({0, 0, 9}, {0, 0, 6}), dt);
    check(m.state.anchor_velocity == V{}, "the anchor stands still on the tick it changes");
    check(near(m.rig.positioner.position, before, .15f), "a new anchor takes over from where the camera stands");
    f.rig.update(at({0, 0, 9.1f}, {0, 0, 6}), dt); check(near(m.state.anchor_velocity, {0, 0, 6}, 1e-3f), "its velocity is the anchor's own");
}
void positioner() {
    Fresh f; Impl& m = *f.m; Rig& r = m.rig; Positioner& p = r.positioner;
    const auto ready = [&](float distance) { // the camera `distance` behind (-z), level with the anchor
        r = Rig{}; r.anchor_t.position = {0, 1, 0}; r.reference_height = 1; r.distance = distance; r.heading.position = kPi; p.distance_tracker.target = p.distance_tracker.position = distance; r.reset_time = 0; p.collision_clear_time = 9; };
    Subj s = subject(); s.reference_positions[3] = s.reference_positions[0] = {0, 1, 0}; s.reference_positions[7] = {0, .85f, 0};
    ready(4); const V open = [&] { m.update_positioning_skate2(dt, s); return p.position; }();
    const float side = open[2] < 0 ? -1.f : 1.f;
    check(near(length(sub(open, {0, 1, 0})), 4, 1e-4f) && !p.flags && near(p.distance, 4), "open: the shot's distance");
    m.collision = wall(2, side * 2, -side);
    ready(4); m.update_positioning_skate2(dt, s);
    check(near(p.position[2], side * 1.87f, 1e-3f) && near(p.distance, 1.87f, 1e-3f) && near(p.available_distance, 1.87f, 1e-3f) && p.flags == 0xa0 && p.collision_clear_time == 0, "a wall: in front of it, its radius off, at once, and avoidance is asked for");
    m.collision = {}; m.update_positioning_skate2(dt, s); check(p.distance > 1.87f && p.distance < 4 && !p.flags, "it goes back out over time");
    m.collision = wall(2, side * .6f, -side); ready(4); m.update_positioning_skate2(dt, s);
    check(near(p.position[2], side * .47f, 1e-3f) && p.available_distance == 4 && p.distance == 4 && (p.flags & 0x20), "too close: the shot's distance is kept");
    int lines = 0; m.collision = [&, side](const CamVec& a, const CamVec& b, float rad) { ++lines; return lines == 2 ? std::optional<CameraHit>{} : wall(2, side * 2, -side)(a, b, rad); };
    ready(4); m.update_positioning_skate2(dt, s); check(lines == 3 && !p.flags && near(p.position, open, 1e-4f), "one free line of the three is enough");
    lines = 0; m.collision = [&](const CamVec& a, const CamVec& b, float) -> std::optional<CameraHit> { CameraHit h = hit_at(a, b, 0.f, {0, 0, side}); h.position[1] += .01f; return ++lines <= 3 ? std::optional(h) : std::nullopt; };
    ready(4); m.update_positioning_skate2(dt, s); check(lines == 4 && (p.flags & 0x80) && std::isfinite(p.position[2]), "a start inside a wall is tried again from beside it");
    lines = 0; m.collision = [&](const CamVec& a, const CamVec& b, float) { ++lines; CameraHit h = hit_at(a, b, 0.f, {0, 0, side}); h.position[1] += .01f; return std::optional(h); };
    ready(4); p.previous_valid_position = {7, 7, 7}; m.update_positioning_skate2(dt, s); check(lines == 13 && p.position == V{7, 7, 7}, "ten times, then the last good place stays");
    m.collision = wall(2, side * 1.2f, -side); s.wiping_out = true; ready(4); m.update_positioning_skate2(dt, s); check(r.heading_weight == 1 && r.elevation_weight == 1, "a fall right at the camera turns it away in full");
    m.collision = {}; ready(4); r.elevation.position = 9; m.update_positioning_skate2(dt, s); check(p.elevation == std::bit_cast<float>(0x3fbc430eu), "never over the top");
}
void rig_state() {
    Fresh f; Impl& m = *f.m; Subj s = subject(); s.grinding = true;
    m.rig_update_skate2(dt, s); check(m.rig.height_mode == 2, "grinding beats the ground");
    s.trajectory_valid = true; m.rig_update_skate2(dt, s); check(m.rig.height_mode == 1 && m.rig.previous_height_mode == 2, "the air beats the grind");
    s = subject(); s.in_ground_physics = false; m.rig_update_skate2(dt, s); check(m.rig.height_mode == 1, "none of them: the last one stays");
}
void way_out() { // which way the camera leaves a wall
    Fresh f; Impl& m = *f.m; Subj s = subject(); const ShotParams shot = m.current.def.shot;
    const auto mode = [&](float incline, float frontside) { m.state.absolute_velocity_incline = incline; m.state.frontside_angle = frontside; m.bind_shot_skate2(shot, s, false); return m.rig.avoidance_mode; };
    check(mode(.5f, 1.5f) == 1, "back along the trail"); check(mode(1.f, 1.5f) == 2 && mode(1.f, -1.5f) == 2, "steep and across: along the ground's normal");
    check(mode(1.f, .5f) == 1 && mode(1.f, 2.5f) == 1, "steep, but up or down it: along the trail"); s.wiping_out = true; check(mode(1.f, 1.5f) == 4, "a fall: from behind");
}
void compass() {
    const CameraSettings S = profile().settings;
    skate2::Compass c; skate2::Compass::Input in;
    c.update(0, in, S); check(near(std::fabs(c.ground), 0) , "a teleport looks along the skeleton's root");
    in.root_forward = {1, 0, 0}; c.update(dt, in, S); const float right = c.ground;
    check(near(std::fabs(right), kHalfPi) && right == -direction_to_angles({1, 0, 0}).heading, "and so does the tick after it");
    // 3.0 to -3.0 is 0.28 the short way; Skate 2 goes the long way round.
    c.ground = 3.f; c.last_position = {}; c.deadzone = {}; in.transform.c[3] = {-std::sin(-3.f) * -.1f, 0, 0};
    const V way{std::sin(3.f) * .1f, 0, std::cos(3.f) * .1f}; const float goal = -direction_to_angles(normalize(way)).heading;
    c.ground = -goal; in.transform.c[3] = way; c.update(dt, in, S);
    check(near(c.ground, wrap(-goal + (goal + goal) * .25f), 1e-4f), "the difference of two headings is not wrapped");
    skate2::Compass still; in = {}; still.update(0, in, S); still.update(dt, in, S); still.ground = 1;
    for (int i = 0; i < 59; ++i) still.update(dt, in, S);
    check(still.ground == 1, "standing keeps the heading for the line-up time");
    still.update(dt, in, S); still.update(dt, in, S); check(still.ground < 1, "then turns behind the board");
    in.hold = true; const float held = still.ground, was = still.velocity_heading; still.update(dt, in, S); check(still.ground == held && still.velocity_heading == was, "an animation on the ground holds it");
    skate2::Compass flight; in = {}; flight.update(0, in, S); flight.update(dt, in, S); flight.ground = .2f; in.on_ground = false; in.fraction = .5f; in.landing = {3, 0, 0}; in.travel = {1, 0, 0};
    flight.update(dt, in, S); check(flight.ground == .2f && near(flight.velocity_heading, blend_angle(.2f, right, .5f)), "the air turns towards the flight by its share");
    in.landing = {.9f, 5, 0}; flight.update(dt, in, S); check(flight.velocity_heading == .2f, "not for one of under a metre");
    in.ground_normal = {-.5f, .8f, -.1f}; in.landing_normal = {-.5f, .8f, .1f}; in.fraction = .25f; flight.update(dt, in, S);
    check(near(flight.incline_heading, atan_ratio(.5f, -.1f) + (atan_ratio(.5f, .1f) - atan_ratio(.5f, -.1f)) * .25f, 1e-4f), "the slope's heading goes from the ground's to the landing's");
    check(skate2::Compass::heading({.001f, .99999f, 0}) == 0 && near(skate2::Compass::heading({-1, 0, 0}), kHalfPi), "level ground has heading 0");
}
void drops() {
    const CameraSettings S = profile().settings;
    const auto flat = [](const CamVec& a, const CamVec& b, float) -> std::optional<CameraHit> { return a[1] > 0 && b[1] <= 0 ? std::optional(hit_at(a, b, a[1] / (a[1] - b[1]), {0, 1, 0})) : std::nullopt; };
    const auto cliff = [&](const CamVec& a, const CamVec& b, float r) { return a[2] > 5 ? std::nullopt : flat(a, b, r); };
    skate2::DropPredictor d; const V here{0, .2f, 0}, ahead{0, 0, 5}; // tests every 3 m
    for (int i = 0; i < 30; ++i) d.update(here, ahead, dt, true, S, flat);
    check(d.elevation == 0 && near(d.depth[4], .2f) && d.valid[4], "level ground: no change");
    d = {}; d.update(here, ahead, dt, true, S, cliff); check(d.elevation == 0, "the first answer comes a tick later");
    d.update(here, ahead, dt, true, S, cliff); check(d.elevation == std::bit_cast<float>(0x3c0efa35u) && d.depth[0] < 1 && d.depth[1] == 6, "a drop lifts the camera by half a degree a tick at most");
    for (int i = 0; i < 200; ++i) d.update(here, ahead, dt, true, S, cliff);
    check(near(d.elevation, 45 * kDeg, 1e-3f), "up to the full angle for the deepest drop");
    const auto fence = [&](const CamVec& a, const CamVec& b, float r) { return a[1] == b[1] && b[2] > 4 ? std::optional(hit_at(a, b, .5f, {0, 0, -1})) : cliff(a, b, r); };
    d = {}; for (int i = 0; i < 5; ++i) d.update(here, ahead, dt, true, S, fence);
    check(d.valid[0] && !d.valid[1] && d.elevation == 0, "a wall hides what is behind it");
    d = {}; for (int i = 0; i < 5; ++i) d.update(here, ahead, dt, true, S, cliff); const float up = d.elevation;
    d.update(here, ahead, dt, false, S, cliff); check(d.elevation < up && !d.valid[0], "a shot without it lets the angle go again");
}
void straight_fall() { // nothing moves sideways: the look-ahead's lines have no direction, and the viewer's own wall search gets them
    skate3::CollisionAsset floor; skate3::Triangle t; t.points = {skate3::Vec3{-50, 0, -50}, skate3::Vec3{0, 0, 50}, skate3::Vec3{50, 0, -50}}; floor.triangles = {t};
    const skate3::CollisionWorld world(std::move(floor));
    for (const bool goofy : {false, true}) {
        Fresh f; const auto& drop = f.m->sk2.drop;
        f.rig.set_collision([&](const CamVec& a, const CamVec& b, float radius) {
            const auto hit = fat_line_query(world, {a[0], a[1], a[2]}, {b[0], b[1], b[2]}, radius);
            return hit ? std::optional(CameraHit{hit->fraction, {hit->position.x, hit->position.y, hit->position.z}, {hit->normal.x, hit->normal.y, hit->normal.z}}) : std::nullopt; });
        try {
            for (int i = 0; i < 60; ++i) {
                CameraSubject in = at({3, 5.f - 4.9f * i * dt * i * dt, 7}); in.in_ground_physics = false; in.mirrored_stance = goofy; f.rig.update(in, dt);
                const CameraView& v = f.rig.view(); check(std::isfinite(v.position[0] + v.position[1] + v.position[2] + v.yaw + v.pitch + v.roll + v.fov_y), "a straight fall keeps its picture");
            }
        } catch (const std::exception& e) { std::printf("%s: ", e.what()); check(false, "a straight fall ends the game"); }
        check(drop.valid[4] && drop.depth[0] == 6 && drop.elevation > 0, "it finds no wall and no ground, though that is under 5 m away: the deepest drop");
    }
}
void publication() {
    Fresh f; Impl& m = *f.m; CameraSubject in = at({0, 0, 0});
    in.reset = true; m.publish_skate2(in, dt); in.reset = false;
    in.deck_z = {1, 0, 0}; in.deck_x = {0, 0, -1}; in.deck_position = {0, 1, 0};
    Subj s = m.publish_skate2(in, dt); check(s.transform.c[2] == V{0, 0, 1} && m.previous_physical.c[2] == V{1, 0, 0}, "the board's place is a tick late, its direction for the speed is not");
    check(s.anchors[0].position == V{0, 1.3f, 0} && s.anchors[1].position == in.com, "anchor 0 is 0.3 above the deck, 1 the centre of mass");
    check(s.reference_positions[2] == V{0, 0, 0} && s.reference_positions[4] == V{0, 0, 0}, "a board off the ground is looked at on the ground");
    in.ground_trick = true; check(m.publish_skate2(in, dt).reference_positions[2][1] == 1, "not in a plant"); in.ground_trick = false;
    in.trajectory_valid = true; in.trajectory_time = .5f; in.trajectory_duration = 2; in.landing_position = {0, -2, 9}; s = m.publish_skate2(in, dt);
    check(s.trajectory_valid && s.reference_positions[2][1] == 1 && s.landing_position[2] == 9, "nor in a jump");
    in.trajectory_valid = false; in.off_board = in.offboard_air = true; in.landing_position = {}; s = m.publish_skate2(in, dt);
    check(s.trajectory_valid && s.landing_position[2] == 9 && s.trajectory_duration == 2, "off the board the last flight stays");
    in.offboard_air = false; in.trajectory_valid = true; s = m.publish_skate2(in, dt); check(!s.trajectory_valid && s.trajectory_duration == 0, "on foot there is none");
    in = at({0, 0, 0}, {0, 0, 5}); in.grinding = true; in.grind_target = {1, 2, 3}; in.grind_direction = {0, 0, 1}; in.grind_ledge = true; in.grind_high_side = {1, 0, 0};
    s = m.publish_skate2(in, dt); check(s.reference_positions[2] == V{1, 2, 3} && m.grind_ledge_left && !m.grind_ledge_right, "a grind: its own point, and the ledge's side");
    in.velocity = {0, 0, -5}; m.publish_skate2(in, dt); check(m.grind_ledge_left, "the side stays for the grind");
    const auto again = [&] { m.grind_last = false; m.publish_skate2(in, dt); return m.grind_ledge_left; };
    check(!again(), "the other way it is the other side"); in.velocity = {0, 0, .2f}; check(!again(), "almost standing keeps the last side");
    in.velocity = {0, 0, -.5f}; check(again(), "slower than 1 m/s backwards still counts as forwards");
    in.grind_ledge = false; again(); check(!m.grind_ledge_left && !m.grind_ledge_right, "a rail has none");
    in.wiping_out = true; in.hips = {4, 5, 6}; in.hips_look = {1, 0, 0}; s = m.publish_skate2(in, dt); check(s.transform.c[3] == in.hips && near(s.transform.c[2], {1, 0, 0}), "a fall is followed at the hips");
}
void whole_ticks() {
    Fresh f; Impl& m = *f.m; CameraSubject in = at({0, 0, 0});
    f.rig.update(in, dt);
    check(m.state.frames == 2 && near(m.rig.anchor_t.position, in.com) && (m.rig.flags_516 & 8) == 0, "the first picture is already in place");
    for (int i = 0; i < 200; ++i) { in = at({0, 0, i * .1f}, {0, 0, 6}); f.rig.update(in, dt); }
    check(near(seen.subject_speed, 6, 1e-2f) && seen.on_ground && !seen.grinding && seen.previous_shot == "chase" && near(seen.centred_time, 201 * dt + dt, .05f), "the graph gets the speed, the ground and the time without turning");
    check(near(f.rig.view().position[2], in.com[2] - 4, .1f) || near(f.rig.view().position[2], in.com[2] + 4, .1f), "the camera is the shot's distance away");
    in.manual = in.runout = in.running_out = true; in.camera_type = 1; f.rig.update(in, dt); check(seen.manual && seen.running_out && seen.offboard && seen.camera_type == 1, "the graph's flags");
    m.current.def.shot.use_free_stick = true; f.rig.update(in, dt); check(m.rig.flags_517 & 0x10, "the tilt's acceleration is limited with the look stick too");
    in.running_out = in.runout = false; in.off_board = true; f.rig.update(in, dt); check(!seen.offboard, "moving an object is off the board, but not on foot");
    for (int i = 0; i < 60; ++i) { in = at({0, 0, 20 + i * .1f}, {0, 0, 6}); f.rig.update(in, dt); }
    const float way_out = m.rig.avoidance_heading;
    in.deck_position = {50, 0, 0}; in.com = {50, 1, 0}; in.reset = true; f.rig.update(in, dt); check(near(std::fabs(way_out), kPi, .01f) && near(std::fabs(m.rig.avoidance_heading), kPi, .01f), "a teleport out of a ride keeps the way out");
    in = at({50, 0, 0}); in.reset = true; f.rig.update(in, dt); check(near(length(sub(f.rig.view().position, in.com)), 4, .2f), "after a teleport the next picture is at the new place");
    wanted = "other"; in = at({0, 30, 0}); in.reset = true; f.rig.update(in, dt); check(near(f.rig.view().position[1], 30.3f, 1.f), "at its height too, with another anchor");
    wanted = "chase"; in = at({50, 0, 0});
    // A demo's first tick is the same whatever was played before it.
    CameraRig clean(profile()); clean.set_skate2(graph); f.rig.start_clean(); in.reset = true;
    for (int i = 0; i < 100; ++i) { f.rig.update(in, dt); clean.update(in, dt); in = at({50, 0, i * .05f}, {0, 0, 3}); }
    check(f.rig.describe() == clean.describe() && f.rig.basis() == clean.basis() && f.rig.view().position == clean.view().position, "a clean start leaves nothing of the run before");
    f.rig.set_host_framing(1.f, 1.5f); f.rig.start_clean(); in = at({50, 0, 0}); in.reset = true; // ==== Realistic Mod ==== its distance is set before the clean start
    f.rig.update(in, dt); check(near(length(sub(f.rig.view().position, in.com)), 6, .3f), "the Realistic Mod's camera distance holds, through a clean start too");
}
} // namespace

int main() {
    speeds(); slopes(); air(); height(); lag(); teleport(); anchor_change(); positioner(); rig_state(); way_out(); compass(); drops(); straight_fall(); publication(); whole_ticks();
    if (!failures) std::puts("skate 2 camera: all rules hold");
    return failures ? 1 : 0;
}
