// ==== Classic Look ==== Skate 1's camera (tools/deck_viewer/camera_skate1.hpp): its shots, rig values and shake from the player's own
// Skate 1 over Skate 3's profile, its choice of shots, and the switch among the three games' cameras in place.
// Usage: skate3_camera_skate1_tests SKATE3_PROFILE.s3cam. The disc parts need Skate 1's game files (SKATE1_DATA: its disc image or
// data folder; skipped without them); the switch to and from Skate 2's also needs SKATE2_DATA.
#include "camera_graph.hpp"
#include "camera_rides.hpp"

#include <filesystem>
#include <functional>
#include <sstream>
#include <vector>

using skate3::assets::HudGame;
namespace dc = deck_camera_graph;

namespace {
// ---------------------------------------------------------------- without Skate 1
// A made-up Shot line with every scalar the reader asks for.
std::string shot_line(const std::string& name, const std::string& more = {}) {
    std::string line = "    Shot{ name = \"" + name + "\"";
    for (const char* key : {"ShotType", "TransitionTime", "ArmLength", "LensLength", "DirectionSmoothing", "ElevationSmoothing", "PanSmoothing",
                            "TiltSmoothing", "HeadWeight", "HipsWeight", "GrindWeight", "COMWeight", "BoardWeight", "TrajectoryWeight", "AnchorWeight",
                            "Heading", "Elevation", "FixedDutch", "FramingX", "FramingY", "WorldHeading", "ShotBlur", "TransitionBlur", "Opacity",
                            "Collision", "Anchor", "CompassNorth", "BlendPoint1", "BlendPoint2", "BlendPoint3", "BlendValue", "BlendType", "BlendSmoothing"})
        line += std::string(", ") + key + " = 1.5";
    for (const char* key : {"FollowSubjectInAir", "MirrorForStance", "SnapToReferencePoint", "UsePreviousShot"}) line += std::string(", ") + key + " = true";
    return line + more + " }\r\n";
}

void check_parser() {
    const std::string version = "Version( 06112700 )\r\n-- add one: Shot{ name = \"NewShot\" }\r\n";
    const auto shots = dc::parse_skate1_shots(version + shot_line("A_Blend", ", BlendShot1 = \"A_Leaf\", BlendShot2 = \"Gone\"") + shot_line("A_Leaf"));
    check(shots.size() == 2 && shots.count("a_blend") && shots.count("a_leaf"), "two shots, the comment's none, names in lower case");
    if (shots.size() == 2) {
        const auto& blend = shots.at("a_blend");
        check(blend.children[0] == "a_leaf" && blend.children[1].empty() && blend.children[2].empty(), "a child no shot is called is left out, an absent one empty");
        check(blend.shot.distance == 1.5f && blend.shot.heading == 1.5f && blend.shot.board_offset == 0.f && blend.shot.weights[7] == 0.f &&
                  blend.shot.weights[9] == 0.f && blend.shot.follow_in_air && !blend.shot.use_free_stick, "angles as written, the values Skate 1 has not are 0");
    }
    const auto refuses = [](const std::string& text, const char* what) {
        try {
            dc::parse_skate1_shots(text);
            check(false, what);
        } catch (const std::runtime_error&) {}
    };
    std::string cut = shot_line("A_Leaf");
    cut.erase(cut.find(", ArmLength = 1.5"), std::string(", ArmLength = 1.5").size());
    refuses(version + cut, "a missing value refuses");
    refuses("Version( 06112400 )\r\n" + shot_line("A_Leaf"), "another version (degrees) refuses");
}

void check_choices() {
    const auto facts = [](const Facts& v) {
        return CameraFacts{v.host, v.previous, kDt, v.air_time, v.max_height, v.ratio, v.landing, v.transfer, v.frontside, v.launch, v.grind,
                           v.speed, v.centred, v.on_board_ground, v.grinding, v.was_grinding, v.reentry, v.left, v.right, v.side, v.state, v.cost};
    };
    const auto expect = [&](const char* what, const auto& edit, const char* shot, float out) {
        for (const unsigned type : {0u, 1u}) { // Skate 1 had one camera: Low and High choose the same
            Facts v;
            v.host.camera_type = type;
            edit(v);
            const auto c = dc::pick_skate1(facts(v));
            check(c && c->shot == shot && near_to(c->in, -1.f) && near_to(c->out, out),
                  std::string(what) + ": " + (c ? c->state + " " + c->shot + " " + std::to_string(c->in) + "/" + std::to_string(c->out) : "none") + ", expected " + shot);
            check(c && std::any_of(std::begin(dc::kSkate1PickShots), std::end(dc::kSkate1PickShots), [&](const char* n) { return c->shot == n; }),
                  std::string(what) + ": listed in kSkate1PickShots");
        }
    };
    const auto skate3s = [&](const char* what, const auto& edit) {
        Facts v;
        edit(v);
        const auto c = dc::pick_skate1(facts(v));
        check(!c, std::string(what) + " is Skate 3's: " + (c ? c->shot : ""));
    };
    const auto air = [](float time, float height, float landing, float ratio, float launch) {
        return [=](Facts& v) { v.air_time = time; v.max_height = height; v.landing = landing; v.ratio = ratio; v.launch = launch; v.on_board_ground = false; };
    };
    const auto after_grind = [&](float time, float height, float landing) {
        return [=](Facts& v) { air(time, height, landing, 0, 0)(v); v.was_grinding = true; };
    };
    const auto reentry = [&](float time, float height, float side, const char* previous) {
        return [=](Facts& v) { air(time, height, 0, 0, 0)(v); v.reentry = true; v.side = side; v.frontside = -side; v.previous = previous; };
    };
    const auto grind = [](Facts& v) { v.grinding = true; v.on_board_ground = false; };

    expect("rolling", [](Facts&) {}, "bl_chase", -1);
    expect("manual", [](Facts& v) { v.host.manual = true; }, "bl_manual", -1);
    expect("turning", [](Facts& v) { v.centred = 0; }, "bl_turning", -1);
    expect("winding up", [](Facts& v) { v.host.preparing_to_jump = true; }, "ollieanticipation", -1);
    expect("winding up while turning (Skate 1 turns first)", [](Facts& v) { v.host.preparing_to_jump = true; v.centred = 0; }, "bl_turning", -1);
    expect("road", [](Facts& v) { v.host.on_road = true; }, "bl_road", -1);
    expect("road, turning", [](Facts& v) { v.host.on_road = true; v.centred = 0; }, "bl_road_turning", -1);
    expect("hop", air(.5f, 1.2f, 0, .3f, 0), "lowollie", -1);
    expect("over 1.5 m", air(.8f, 1.6f, 0, .3f, 0), "bl_air", -1);
    expect("high for its distance", air(.8f, 1.6f, 0, .6f, 0), "bl_air", .3f);
    expect("broken trajectory", air(.8f, 1.f, -500000.f, 0, 0), "lowollie", -1);
    expect("over 2 s", air(2.5f, 3.f, 0, 0, 0), "bl_air", -1);
    expect("steep launch, short", air(1.f, 1.f, 0, 0, 70), "lowair", -1);
    expect("steep launch, long", air(1.5f, 1.f, 0, 0, 70), "bl_air", .3f);
    expect("re-entry, short", reentry(1.f, 3.f, -20, "bl_chase"), "lowair", .5f);
    expect("re-entry, low", reentry(1.5f, .5f, -20, "bl_chase"), "lowair", .5f);
    expect("re-entry, frontside", reentry(1.5f, 2.f, -20, "bl_chase"), "bl_fs_high_reentryair", .5f);
    expect("re-entry, backside", reentry(1.5f, 2.f, 20, "bl_chase"), "bl_bs_high_reentryair", .5f);
    expect("re-entry goes by the camera's side, not the shot", reentry(1.5f, 2.f, 20, "bl_fs_high_reentryair"), "bl_bs_high_reentryair", .5f);
    expect("off a grind", after_grind(.5f, 2.f, 0), "bl_grindexit", .5f);
    expect("off a grind, low, above takeoff", [&](Facts& v) { after_grind(.5f, .5f, -1.5f)(v); v.host.deck_position = {0, 1, 0}; }, "bl_grindexit", -1);
    expect("off a grind, long", after_grind(2.f, 2.f, -1.5f), "bl_air", .5f);
    expect("off a grind, down: keeps the shot", [&](Facts& v) { after_grind(.5f, 2.f, -1.5f)(v); v.previous = "bl_fsgrind2"; }, "bl_fsgrind2", -1);
    expect("just off a grind", after_grind(0, 0, 0), "bl_chase", -1);
    expect("ledge left", [&](Facts& v) { grind(v); v.left = true; }, "bl_grindleft", -1);
    expect("ledge right", [&](Facts& v) { grind(v); v.right = true; }, "bl_grindright", -1);
    const auto nearer = [&](const char* shot, const char* state, const char* previous) {
        return [=](Facts& v) { grind(v); v.cost = [=](const std::string& name) { return name == shot ? .3f : .5f; }; v.state = state; v.previous = previous; };
    };
    expect("grind, the frontside shot is nearer", nearer("bl_fsgrind2", "OnBoard.Ground.Forwards", "bl_chase"), "bl_fsgrind2", -1);
    expect("grind, the backside shot is nearer", nearer("bl_bsgrind2", "OnBoard.Ground.Forwards", "bl_chase"), "bl_bsgrind2", -1);
    expect("grind, both as near: the first", nearer("", "OnBoard.Ground.Forwards", "bl_chase"), "bl_bsgrind2", -1);
    expect("grind keeps its shot", nearer("bl_bsgrind2", "OnBoard.Grinding.GrindingDefault", "bl_fsgrind2"), "bl_fsgrind2", -1);
    expect("bail", [](Facts& v) { v.host.wiping_out = true; }, "wipeout", -1);

    skate3s("broken bones", [](Facts& v) { v.host.wiping_out = v.host.broken_bone_slowmo = true; });
    skate3s("a body tweak", [](Facts& v) { v.host.wiping_out = true; v.host.wipeout_body_tweak = 2; });
    skate3s("on foot", [](Facts& v) { v.host.off_board = true; });
    skate3s("running out", [](Facts& v) { v.host.running_out = true; });
    skate3s("skitching", [](Facts& v) { v.host.skitching = true; });
    skate3s("fixed in air", [](Facts& v) { v.host.fixed_in_air = true; });
    skate3s("hand plant", [](Facts& v) { v.host.handplant = true; });
    skate3s("foot plant", [](Facts& v) { v.host.footplant = true; });
    skate3s("boneless", [](Facts& v) { v.host.boneless = true; });
}

// Skate 1 picked and no Skate 1 files: Skate 3's camera to the bit and one line. (Skate 2's twin of this is in its own test.)
void check_without(const CameraProfile& skate3, const std::filesystem::path& scratch) {
    std::ostringstream log;
    auto* const out = std::cout.rdbuf(log.rdbuf());
    CameraRig plain(skate3), styled(skate3);
    dc::CameraLoads loads;
    dc::CameraStyle style(skate3, scratch, loads, 1.f, scratch / "no such folder", scratch / "no such folder");
    bool same = true;
    for (int i = 0; i < 480; ++i) {
        style.use(styled, HudGame::skate1);
        loads.wait();
        plain.update(subject(kOllie, i, 1), kDt);
        styled.update(subject(kOllie, i, 1), kDt);
        same = same && identical(plain, styled);
    }
    std::cout.rdbuf(out);
    const std::string text = log.str();
    check(same, "Skate 3's camera to the bit, High included, with no Skate 1 files");
    check(std::count(text.begin(), text.end(), '\n') == 1, "one log line: " + text);
}

// ---------------------------------------------------------------- with Skate 1
enum { kLedgeRight = kRides, kReentryA, kReentryB, kAll };
const char* ride_name(int kind) { return kind < kRides ? kRide[kind].name : kind == kLedgeRight ? "ledge, other side" : kind == kReentryA ? "re-entry, +x" : "re-entry, -x"; }
int ride_from(int kind) { return kind < kRides ? kRide[kind].from : kind == kLedgeRight ? kRide[kLedge].from : 240; }

CameraSubject ride(int kind, int i, unsigned type) {
    if (kind < kRides) return subject(kind, i, type);
    if (kind == kLedgeRight) {
        CameraSubject s = subject(kLedge, i, type);
        s.grind_high_side = {-1, 0, 0};
        return s;
    }
    // up a near-vert ramp, 1.6 s and 2.5 m in the air drifting along it, down onto a 60 degree one: IsReentry
    CameraSubject s = subject(kRolling, i, type);
    const float side = kind == kReentryA ? 2.f : -2.f, t = static_cast<float>(i - ride_from(kind)) * kDt;
    if (i < ride_from(kind) - 40) return s;
    const float x = side * (std::min(t, 1.6f) + 40 * kDt), height = t > 0.f && t < 1.6f ? 2.5f * (1.f - (t - .8f) * (t - .8f) / .64f) : 0.f;
    if (t < 1.6f) s.velocity = {side, 0, 4.5f}, s.ground_normal = {0, .259f, -.966f};
    for (CamVec* p : {&s.deck_position, &s.board, &s.com, &s.damped_com, &s.hips, &s.head, &s.left_foot, &s.right_foot}) (*p)[0] += x, (*p)[1] += height;
    if (t < 0.f || t >= 1.6f) return s;
    s.in_ground_physics = false; s.trajectory_valid = true;
    s.trajectory_time = t; s.trajectory_duration = 1.6f; s.apex_time = .8f;
    const float z = 4.5f * kDt * static_cast<float>(ride_from(kind)), x0 = side * 40 * kDt;
    s.launch_position = {x0, 0, z}; s.apex_position = {x0 + side * .8f, 2.5f, z + 3.6f}; s.landing_position = {x0 + side * 1.6f, 0, z + 7.2f};
    s.launch_normal = s.ground_normal; s.landing_normal = {0, .5f, -.866f};
    return s;
}

std::vector<std::string> closure(const CameraProfile& p, std::vector<std::string> open) {
    std::vector<std::string> seen;
    while (!open.empty()) {
        const std::string name = open.back();
        open.pop_back();
        if (std::find(seen.begin(), seen.end(), name) != seen.end()) continue;
        seen.push_back(name);
        const auto it = p.shots.find(name);
        if (it == p.shots.end()) { check(false, "no shot " + name); continue; }
        for (const auto& child : it->second.children) if (!child.empty()) open.push_back(child);
    }
    return seen;
}

void check_profile(const CameraProfile& p, const CameraProfile& skate3, const std::filesystem::path& data) {
    const skate3::assets::BigArchive big(data / "big" / "miscload.big", false);
    const auto bytes = big.read(*big.find("data/script/camera/Default_definitions.lua"));
    const auto shots = dc::parse_skate1_shots(std::string(bytes.begin(), bytes.end()));
    check(shots.size() == 109, "109 Skate 1 shots, got " + std::to_string(shots.size()));
    check(p.shots.at("offboard_ground").shot.distance == skate3.shots.at("offboard_ground").shot.distance && p.shots.size() > skate3.shots.size(),
          "Skate 3's other shots are still there");
    closure(p, {std::begin(dc::kSkate1PickShots), std::end(dc::kSkate1PickShots)});
    // the shots of the states Skate 3 still decides must not have become Skate 1's by name
    for (const auto& name : closure(p, {"offboard_ground", "drop_in", "offboard_low_air", "offboard_air", "hippyhurdle", "hippyjump", "hippyjump_high",
                                        "moving_object", "bl_skitching", "fixed_in_air", "handplant_fs", "handplant_bs", "highboneless", "footplant",
                                        "highfootplant", "boneless", "wipeout_slowmo", "wipeout_cannonball", "wipeout_judokick", "wipeout_swandive",
                                        "wipeout_torpedo"}))
        check(shots.count(name) == 0, "Skate 3's shot " + name + " is replaced by Skate 1's");

    const auto& chase = p.shots.at("bl_chase");
    check(chase.type == 1 && chase.blend_type == 6 && near_to(chase.blend_points[0], -40) && near_to(chase.blend_points[1], 0) &&
              near_to(chase.blend_points[2], 70) && near_to(chase.blend_value, .37f) && near_to(chase.blend_smoothing, .5f) && near_to(chase.transition_time, 1.02f) &&
              chase.children[0] == "bl_chasedownhill" && chase.children[1] == "bl_chaseflat" && chase.children[2] == "bl_chaseuphill" &&
              chase.shot.weights[9] == 0.f && chase.shot.board_offset == 0.f, "bl_chase: by slope, -40 / 0 / 70 degrees, 1.02 s");
    const auto& flat = p.shots.at("flat_chaseslowstraight").shot;
    check(near_to(flat.distance, 1.7f) && near_to(flat.heading, -2.795778f) && near_to(flat.elevation, 0) && near_to(flat.framing[0], 0) &&
              near_to(flat.framing[1], .304945f) && near_to(flat.framing[2], .356184f) && near_to(flat.smoothing[0], .95f) && near_to(flat.smoothing[1], .9f) &&
              near_to(flat.smoothing[2], .8f) && near_to(flat.smoothing[3], .8f) && near_to(flat.weights[4], 1), "flat_chaseslowstraight: 1.70 m, -160.2 deg");
    const auto& low = p.shots.at("lowollie").shot;
    check(near_to(low.distance, 1.57f) && near_to(low.heading, -2.812596f) && near_to(low.elevation, .076285f) && near_to(low.smoothing[0], .9f) &&
              near_to(low.smoothing[3], 1) && low.use_previous && !low.follow_in_air, "lowollie: 1.57 m, -161.2 deg, keeps the shot before");
    const auto& bail = p.shots.at("wipeout").shot;
    check(near_to(bail.distance, 2.12f) && near_to(bail.elevation, .417666f) && bail.anchor == 1 && bail.snap && near_to(bail.weights[1], 1),
          "wipeout: 2.12 m, 23.9 deg, on the hips");

    const auto& s = p.settings;
    const auto& three = skate3.settings;
    check(s.heading.speed == 900 && s.heading.accel_min == 1080 && s.heading.accel_max == 0 && s.heading.penumbra == 20, "heading 900 / 1080 / 0 deg, penumbra 20");
    check(s.elevation.speed == 3400 && s.elevation.accel_min == 3400 && s.elevation.penumbra == 5, "elevation 3400 / 3400, penumbra 5");
    check(s.pan.speed == 2900 && s.pan.accel_min == 9000 && s.pan.accel_max == 3000 && s.pan.penumbra == 15 && near_to(s.pan.smoothing_min, .8f), "pan");
    check(s.tilt.accel_min == 16000 && s.tilt.penumbra == 10 && near_to(s.tilt.smoothing_min, .8f), "tilt");
    check(near_to(s.compass_lineup_speed, .16f) && near_to(s.input_scale, .8f) && s.anchor_speed == 40, "lineup .16, pump smoothing .8, anchor 40 m/s");
    check(near_to(s.shake_amplitude_min, .2f) && near_to(s.shake_amplitude_max, .8f) && s.shake_data_fps == 30, "shake .2 to .8, 30 fps");
    check(p.shake.size() == 136, "136 shake rows, got " + std::to_string(p.shake.size()));
    check(p.one_angle && !skate3.one_angle && skate3.shake.empty(), "one camera angle; Skate 3's profile has neither");
    check(s.distance_speed == three.distance_speed && s.max_pitch == three.max_pitch && s.max_pitch != 0 && s.avoid_radius_padding == three.avoid_radius_padding &&
              s.avoid_heading_smoothing == three.avoid_heading_smoothing && s.free_cam_elevation_speed == three.free_cam_elevation_speed &&
              s.drop_total_time == three.drop_total_time, "what Skate 1 has not is Skate 3's");
}

// Skate 1's camera from the first tick: the shots the scripted rides pick, the same on both camera angles.
void check_rides(const CameraProfile& skate3, const CameraProfile& skate1) {
    const char* expected[kAll]{"bl_chase", "bl_chase", "bl_chase", "lowollie", "bl_air", "bl_manual", "bl_fsgrind2", "bl_grindleft", "wipeout",
                               "offboard_ground", "bl_grindright", "bl_fs_high_reentryair", "bl_fs_high_reentryair"}; // (the camera is on the same side of the ramp in both)
    for (int kind = 0; kind < kAll; ++kind) {
        CameraRig rig(skate3), high(skate3);
        rig.set_style(skate1, dc::pick_skate1);
        high.set_style(skate1, dc::pick_skate1);
        const int last = ride_from(kind) + 30;
        bool finite = true, same = true;
        for (int i = 0; i <= last; ++i) {
            rig.update(ride(kind, i, 0), kDt);
            high.update(ride(kind, i, 1), kDt);
            finite = finite && rig.fov_degrees() > 0.f && std::isfinite(rig.view().position[0] + rig.view().position[1] + rig.view().position[2]);
            same = same && identical(rig, high);
        }
        const float away = distance(rig.view().position, ride(kind, last, 0).com);
        std::printf("RIDE %-18s %-40s %-24s %.2f m\n", ride_name(kind), rig.state().c_str(), rig.shot().c_str(), away);
        check(rig.shot() == expected[kind], std::string(ride_name(kind)) + ": " + rig.shot() + ", expected " + expected[kind]);
        check(finite && away > 0.5f && away < 6.f, std::string(ride_name(kind)) + ": the camera is with the skater");
        check(same, std::string(ride_name(kind)) + ": High is the same as Low");
    }
    { // its anchor: half a metre over the board, in the air 0.33 m under the skater's middle, half a second from one to the other
        const auto height = [](const CameraRig& rig) {
            const std::string text = rig.describe();
            std::istringstream in(text.substr(text.find("anchor=(") + 8)); // (Visual Studio 2022 takes sscanf for an error)
            float x = 0.f, y = 0.f;
            in >> x >> y;
            return y;
        };
        const auto run = [](CameraRig& rig, int ticks, bool in_air) { // his middle 2 m over a board that stays where it is
            CameraSubject s = subject(kStanding, 0, 0);
            s.com = s.damped_com = {0, 2.f, 0};
            if (in_air) s.in_ground_physics = false, s.trajectory_valid = true, s.trajectory_duration = 5.f, s.apex_time = 2.f;
            for (int i = 0; i < ticks; ++i) rig.update(s, kDt);
        };
        CameraRig rig(skate3), stock(skate3);
        rig.set_style(skate1, dc::pick_skate1);
        run(rig, 600, false); run(stock, 600, false);
        const float ground = height(rig), stock_ground = height(stock);
        run(rig, 15, true);
        const float half = height(rig);
        run(rig, 120, true);
        const float air = height(rig);
        std::printf("ANCHOR board %.2f (Skate 3's %.2f), a quarter of a second into the air %.2f, then %.2f\n", ground, stock_ground, half, air);
        check(near_to(ground, .5f, .011f) && near_to(stock_ground, .3f, .011f), "the anchor is 0.5 m over the board, Skate 3's 0.3 m");
        check(near_to(air, 1.67f, .011f) && half > .55f && half < 1.3f, "in the air it goes over to the skater's");
        CameraRig ollie(skate3);
        ollie.set_style(skate1, dc::pick_skate1);
        float was = 0.f, most = 0.f;
        for (int i = 0; i < 360; ++i, was = ollie.view().position[1]) {
            ollie.update(subject(kOllie, i, 0), kDt);
            if (i > 200) most = std::max(most, std::fabs(ollie.view().position[1] - was));
        }
        std::printf("OLLIE the camera's height changes by up to %.3f m in a tick\n", most);
        check(most > .02f && most < .05f, "the height eases at a landing, 0.3 of the way a tick"); // 0.12 m at once with Skate 3's rule
    }
    { // Skate 1's own shake runs without any .shk the host loaded
        CameraProfile still = skate1;
        still.shake.clear();
        CameraRig rig(skate3), quiet(skate3);
        rig.set_style(skate1, dc::pick_skate1);
        quiet.set_style(still, dc::pick_skate1);
        float moved = 0.f;
        for (int i = 0; i < 300; ++i) {
            rig.update(subject(kFast, i, 0), kDt);
            quiet.update(subject(kFast, i, 0), kDt);
            moved = std::max(moved, angle(rig.basis()[2], quiet.basis()[2]));
        }
        std::printf("SHAKE at 14 m/s: up to %.2f deg\n", moved);
        check(moved > 0.001f && moved < 5.f, "the speed shake is Skate 1's");
    }
}

// Skate 3, then each of `path` for a quarter or one and a half seconds (the last is Skate 3 again), against the ride that never switches.
using Style = std::function<void(CameraRig&)>;
void check_switching(const CameraProfile& skate3, const char* name, const std::vector<Style>& path) {
    float furthest = 0.f, worst_step = 0.f, worst_swing = 0.f, worst_end = 0.f;
    for (unsigned type = 0; type < 2; ++type)
        for (int kind = 0; kind < kAll; ++kind)
            for (const int held : {15, 90}) {
                const int to = ride_from(kind) + 12, end = to + held * static_cast<int>(path.size() - 1) + 300;
                CameraRig never(skate3), rig(skate3);
                float step = 0.f, swing = 0.f, apart = 0.f;
                int step_at = 0;
                CamVec was{}, was_never{}, at{}, at_never{};
                for (int i = 0; i < end; ++i) {
                    if (i >= to && (i - to) % held == 0 && static_cast<std::size_t>((i - to) / held) < path.size()) path[static_cast<std::size_t>((i - to) / held)](rig);
                    never.update(ride(kind, i, type), kDt);
                    rig.update(ride(kind, i, type), kDt);
                    apart = distance(rig.view().position, never.view().position);
                    if (i >= to) { // how much more the camera moves and turns in a tick than the unswitched one
                        furthest = std::max(furthest, apart);
                        const float more = distance(rig.view().position, was) - distance(never.view().position, was_never);
                        if (more > step) step = more, step_at = i - to;
                        swing = std::max(swing, angle(rig.basis()[2], at) - angle(never.basis()[2], at_never));
                    }
                    was = rig.view().position; was_never = never.view().position; at = rig.basis()[2]; at_never = never.basis()[2];
                }
                worst_step = std::max(worst_step, step); worst_swing = std::max(worst_swing, swing); worst_end = std::max(worst_end, apart);
                const std::string what = std::string(name) + (type ? " High " : " Low ") + ride_name(kind) + " held " + std::to_string(held);
                check(step < 0.15f, what + ": no jump (+" + std::to_string(step) + " m at tick " + std::to_string(step_at) + ")");
                check(swing < 4.f, what + ": no swing (+" + std::to_string(swing) + " deg)");
                check(apart < 0.25f, what + ": back on Skate 3's camera (" + std::to_string(apart) + " m)");
                check(rig.shot() == never.shot(), what + ": back on Skate 3's shot " + rig.shot() + " / " + never.shot());
            }
    std::printf("SWITCH %-12s worst step +%.3f m, swing +%.2f deg, at the end %.3f m; furthest apart %.2f m\n", name, worst_step, worst_swing, worst_end, furthest);
    check(furthest > 0.5f, std::string(name) + ": the cameras differ");
}
} // namespace

int main(int argc, char** argv) try {
    if (argc < 2) { std::puts("need Skate 3's PROFILE.s3cam"); return 2; }
    const CameraProfile skate3 = CameraProfile::read(argv[1]);
    const auto scratch = std::filesystem::temp_directory_path() / "skate3_camera_skate1_tests";
    std::filesystem::create_directories(scratch);
    check_parser();
    check_choices();
    check_without(skate3, scratch);
    if (const auto data = skate3::assets::find_skate1_data()) {
        const auto one = dc::load_skate1(*data, skate3);
        check_profile(*one, skate3, *data);
        check_rides(skate3, *one);
        const Style three = [&](CameraRig& rig) { rig.set_style(skate3); };
        const Style skate1 = [&](CameraRig& rig) { rig.set_style(*one, dc::pick_skate1); };
        check_older("Skate 1", skate3, skate1);
        check_switching(skate3, "3-1-3", {skate1, three});
        if (const auto data2 = skate3::assets::find_skate2_data()) {
            const auto two = dc::load_skate2(*data2, scratch);
            const Style skate2 = [&](CameraRig& rig) { rig.set_style(two->profile, dc::pick(two)); };
            check_switching(skate3, "3-1-2-3", {skate1, skate2, three});
            check_switching(skate3, "3-2-1-3", {skate2, skate1, three});
        } else std::puts("no Skate 2 data: the switch to and from its camera is not checked");
        // the game's own path: CameraStyle finds the files itself, and takes the camera away again
        CameraRig rig(skate3);
        dc::CameraLoads loads;
        dc::CameraStyle style(skate3, scratch, loads);
        for (int i = 0; i < 60; ++i) { style.use(rig, HudGame::skate1); if (i == 9) loads.wait(); rig.update(subject(kRolling, i, 0), kDt); }
        check(rig.state() == "OnBoard.Ground.Forwards", "CameraStyle switches to Skate 1: " + rig.state());
        for (int i = 60; i < 62; ++i) { style.use(rig, HudGame::skate3); rig.update(subject(kRolling, i, 0), kDt); }
        check(rig.state() == "Ground.Forwards", "and back to Skate 3: " + rig.state());
    } else std::puts("no Skate 1 data: its camera is not checked");
    std::puts(failures ? "skate 1 camera: FAILED" : "skate 1 camera ok");
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::printf("FAIL: %s\n", e.what());
    return 1;
}
