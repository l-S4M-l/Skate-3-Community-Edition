// SPDX-License-Identifier: GPL-3.0-only
// ==== Classic Look ==== Skate 1's gameplay camera from the player's own Skate 1 (research/CAMERA.md "Skate 1's camera"): its shots
// (miscload.big Default_definitions.lua), its rig values (db/skater.vlt) and its shake (miscgame.big 1.shk) over Skate 3's profile,
// and pick_skate1, the OnBoard part of its camera graph (Default_cameragraph.xml) by hand. Where Skate 1 has no camera (on foot,
// plants, bonelesses, the special bails, fixed-in-air, skitching) Skate 3's graph and shots decide. The rig is Skate 3's.
#pragma once
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/camera_rig.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace deck_camera_graph {

using skate3::research::CameraChoice;
using skate3::research::CameraFacts;
using skate3::research::CameraProfile;
using skate3::research::CameraSettings;
using skate3::research::ShotDefinition;

inline std::string lower(std::string_view text) { // the graphs say wipeOut / BL_Chase, the shots are lower case
    std::string out(text);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// ==== shots ==== the `Shot{ name = "...", ArmLength = 1.7, ... }` lines, one shot a line, no expressions. Angles are radians in this
// file version, as the rig's are. Skate 1 has no board offset and no feet / damped-COM aim weights: all 0. A BlendShot naming a shot
// the file does not define (BL_MegaParkRunIn, which the graph never picks) is left empty.
inline std::map<std::string, ShotDefinition> parse_skate1_shots(std::string_view lua) {
    if (lua.find("Version( 06112700 )") == std::string_view::npos) throw std::runtime_error("camera shots: not Version( 06112700 )");
    const auto trim = [](std::string_view t) {
        const auto a = t.find_first_not_of(" \t\r\""), b = t.find_last_not_of(" \t\r\"");
        return a == std::string_view::npos ? std::string_view{} : t.substr(a, b - a + 1);
    };
    std::map<std::string, ShotDefinition> shots;
    for (std::size_t at = 0, end; at < lua.size(); at = end + 1) {
        end = std::min(lua.find('\n', at), lua.size());
        std::string_view line = trim(lua.substr(at, end - at)); // a "--" comment line does not start with Shot{
        if (line.rfind("Shot{", 0) != 0) continue;
        const auto close = line.rfind('}');
        if (close == std::string_view::npos) throw std::runtime_error("camera shots: unfinished Shot line");
        std::map<std::string_view, std::string_view> fields;
        for (std::string_view body = line.substr(5, close - 5); !body.empty();) {
            const auto comma = std::min(body.find(','), body.size());
            const auto pair = body.substr(0, comma);
            if (const auto equals = pair.find('='); equals != std::string_view::npos) fields[trim(pair.substr(0, equals))] = trim(pair.substr(equals + 1));
            body.remove_prefix(std::min(comma + 1, body.size()));
        }
        ShotDefinition d;
        d.name = lower(fields["name"]);
        const auto text = [&](const char* key) {
            const auto it = fields.find(key);
            if (it == fields.end() || it->second.empty()) throw std::runtime_error("camera shot " + d.name + ": no " + key);
            return it->second;
        };
        const auto f = [&](const char* key) {
            const auto t = text(key);
            float v = 0.f;
            const auto r = std::from_chars(t.data(), t.data() + t.size(), v);
            if (r.ec != std::errc{} || r.ptr != t.data() + t.size() || !std::isfinite(v)) throw std::runtime_error("camera shot " + d.name + ": bad " + key);
            return v;
        };
        const auto u = [&](const char* key) {
            const float v = f(key);
            if (v < 0.f || v > 255.f) throw std::runtime_error("camera shot " + d.name + ": bad " + key);
            return static_cast<unsigned>(v);
        };
        const auto flag = [&](const char* key) { return text(key) == "true"; };
        auto& s = d.shot;
        d.type = u("ShotType"); d.transition_time = f("TransitionTime");
        s.distance = f("ArmLength"); s.lens_length = f("LensLength");
        s.smoothing = {f("DirectionSmoothing"), f("ElevationSmoothing"), f("PanSmoothing"), f("TiltSmoothing")};
        s.weights = {f("HeadWeight"), f("HipsWeight"), f("GrindWeight"), f("COMWeight"), f("BoardWeight"), f("TrajectoryWeight"), f("AnchorWeight"), 0.f, 0.f, 0.f};
        s.board_offset = 0.f; s.heading = f("Heading"); s.elevation = f("Elevation");
        s.framing = {f("FixedDutch"), f("FramingX"), f("FramingY")}; s.world_heading = f("WorldHeading");
        s.follow_in_air = flag("FollowSubjectInAir"); s.mirror_for_stance = flag("MirrorForStance"); s.snap = flag("SnapToReferencePoint");
        s.use_previous = flag("UsePreviousShot");
        s.blur = f("ShotBlur"); s.transition_blur = f("TransitionBlur"); s.opacity = f("Opacity");
        s.collision_hint = u("Collision"); s.anchor = u("Anchor"); s.compass_north = u("CompassNorth");
        if (s.anchor >= 7u) throw std::runtime_error("camera shot " + d.name + ": bad Anchor"); // camera_rig.cpp has 7 of them
        for (int i = 0; i < 3; ++i)
            if (const auto it = fields.find("BlendShot" + std::to_string(i + 1)); it != fields.end()) d.children[i] = lower(it->second);
        d.blend_points = {f("BlendPoint1"), f("BlendPoint2"), f("BlendPoint3")};
        d.blend_value = f("BlendValue"); d.blend_type = u("BlendType"); d.blend_smoothing = f("BlendSmoothing");
        shots[d.name] = std::move(d);
    }
    for (auto& [name, d] : shots)
        for (auto& child : d.children)
            if (!child.empty() && !shots.count(child)) child.clear();
    return shots;
}

// ==== rig values ==== what Skate 1's skater.vlt holds, over Skate 3's. Not in it (kept Skate 3's): the distance tracker, the free
// camera, the drop predictor, MaxPitch, the two avoidance smoothings and the avoidance collision offset.
inline void skate1_settings(const skate3::assets::AttribDatabase& db, CameraSettings& s) {
    using skate3::assets::AttribValue;
    const auto value = [&](const char* cls, const char* col, const char* name) -> const AttribValue& {
        const auto* c = db.find_collection(cls, col);
        const auto f = c ? db.resolve_field(*c, name) : std::nullopt;
        if (!f || !f->value || f->value->raw.size() < 4) throw std::runtime_error(std::string("camera values: no ") + cls + "/" + col + " " + name);
        return *f->value;
    };
    const auto words = [&](const char* cls, const char* col, const char* name) { // 16 big-endian floats: a curve or a matrix
        const auto raw = value(cls, col, name).raw;
        if (raw.size() < 64) throw std::runtime_error(std::string("camera values: short ") + cls + "/" + col + " " + name);
        std::array<float, 16> out{};
        for (std::size_t i = 0; i < 16; ++i)
            out[i] = std::bit_cast<float>(std::uint32_t(raw[i * 4]) << 24 | std::uint32_t(raw[i * 4 + 1]) << 16 | std::uint32_t(raw[i * 4 + 2]) << 8 | raw[i * 4 + 3]);
        return out;
    };
    const auto curve = [&](const char* cls, const char* col, const char* name) {
        const auto w = words(cls, col, name);
        skate3::research::CameraPointGraph8 g;
        std::copy_n(w.begin(), 8, g.x.begin());
        std::copy_n(w.begin() + 8, 8, g.y.begin());
        return g;
    };
    const auto matrix = [&](const char* name) {
        const auto w = words("camera_shake", "default", name);
        std::array<std::array<float, 4>, 4> m{};
        for (int r = 0; r < 4; ++r) std::copy_n(w.begin() + r * 4, 4, m[r].begin());
        return m;
    };
    const auto read = [&](const char* cls, const char* col, std::initializer_list<std::pair<float*, const char*>> list) {
        for (const auto& [out, name] : list) *out = value(cls, col, name).as_float();
    };
    for (auto [angle, col] : {std::pair{&s.heading, "heading"}, {&s.elevation, "elevation"}, {&s.pan, "pan"}, {&s.tilt, "tilt"}})
        read("camera_tracker", col, {{&angle->speed, "SpeedClamp"}, {&angle->accel_min, "AccelerationClampMin"}, {&angle->accel_max, "AccelerationClampMax"},
                                     {&angle->umbra, "DeltaUmbra"}, {&angle->penumbra, "DeltaPenumbra"}});
    read("camera_tracker", "pan", {{&s.pan.smoothing_min, "SmoothingMin"}});
    read("camera_tracker", "tilt", {{&s.tilt.smoothing_min, "SmoothingMin"}});
    s.latch_curve = curve("camera_lag_profile", "push", "Curve"); s.input_curve = curve("camera_lag_profile", "pump", "Curve");
    read("camera_lag_profile", "push", {{&s.latch_scale, "MaxSmoothing"}});
    read("camera_lag_profile", "pump", {{&s.input_scale, "MaxSmoothing"}});
    read("camera", "subject_tracker", {{&s.anchor_speed, "SubjectTrackerMaxSpeed"}, {&s.anchor_accel, "SubjectTrackerMaxAcceleration"}});
    read("camera", "dynamics", {{&s.input_threshold, "PumpingMinAcceleration"}, {&s.roll_response, "DutchInterpolationSpeed"},
                                {&s.steering_threshold, "TurningCentredDeadzone"}, {&s.compass_response, "HeadingChangeResponseSpeed"},
                                {&s.avoid_horizon, "AvoidanceLookahead"}, {&s.avoid_ease_out, "AvoidanceEaseOut"}});
    read("camera", "rotation", {{&s.pan_umbra, "PanUmbra"}, {&s.pan_penumbra, "PanPenumbra"}, {&s.pan_min_smoothing, "PanMinSmoothing"}});
    s.pan_curve = curve("camera", "rotation", "PanSmoothingCurve");
    read("camera_positioner", "default", {{&s.min_distance, "MinDistance"}, {&s.min_distance_wipeout, "MinDistanceDuringWipeout"}});
    s.shake_amplitude_curve = matrix("AmplitudeCurve"); s.shake_frequency_curve = matrix("FrequencyCurve");
    read("camera_shake", "default",
         {{&s.shake_impulse_magnitude, "OneShotMagnitude"}, {&s.shake_impulse_min_velocity, "OneShotMinVelocity"},
          {&s.shake_impulse_max_velocity, "OneShotMaxVelocity"}, {&s.shake_impulse_frequency, "OneShotFrequency"}, {&s.shake_impulse_decay, "OneShotDecay"},
          {&s.shake_amplitude_min, "AmplitudeMin"}, {&s.shake_amplitude_max, "AmplitudeMax"}, {&s.shake_amplitude_top_speed, "AmplitudeTopSkaterSpeed"},
          {&s.shake_frequency_min, "FrequencyMin"}, {&s.shake_frequency_max, "FrequencyMax"}, {&s.shake_frequency_top_speed, "FrequencyTopSkaterSpeed"},
          {&s.shake_data_fps, "DataFPS"}, {&s.shake_translation_multiplier, "TranslationMultiplier"},
          {&s.shake_rotation_multiplier, "RotationMultiplier"}, {&s.shake_dutch_multiplier, "DutchMultiplier"}});
    read("camera_compass", "default",
         {{&s.compass_lineup_time, "TimeBeforeAutoLineup"}, {&s.compass_lineup_speed, "AutoLineupSpeed"}, {&s.compass_min_speed, "MinDeadzoneSpeed"},
          {&s.compass_max_speed, "MaxDeadzoneSpeed"}, {&s.compass_max_size, "MaxDeadzoneSize"}, {&s.compass_smoothing, "DeadzoneSizeSmoothing"}});
}

// ==== choice ==== Every shot pick_skate1 can return.
inline constexpr const char* kSkate1PickShots[]{"wipeout", "bl_grindexit", "bl_air", "lowair", "bl_chase", "lowollie", "bl_fs_high_reentryair",
    "bl_bs_high_reentryair", "bl_grindleft", "bl_grindright", "bl_bsgrind2", "bl_fsgrind2", "bl_road_turning", "bl_road", "bl_manual",
    "bl_turning", "ollieanticipation"};

// Default_cameragraph.xml, OnBoard, state by state in its order (NPC_Chase and the camera volumes have nothing to set them off here).
// nullopt: Skate 3's graph decides. No state has a transitionIn: the shot's own TransitionTime.
inline std::optional<CameraChoice> pick_skate1(const CameraFacts& f) {
    const auto& host = f.host;
    const auto to = [](const char* state, const char* shot, float out = -1.f) { return CameraChoice{std::string("OnBoard.") + state, shot, -1.f, out}; };
    if (host.graph_branches && host.wipeout_branch && host.wiping_out) { // its one bail camera; broken bones and body tweaks are Skate 3's
        if (host.broken_bone_slowmo || (host.wipeout_body_tweak >= 1 && host.wipeout_body_tweak <= 4)) return std::nullopt;
        return to("WipeOut", "wipeout");
    }
    if (host.graph_branches && (host.off_board || host.running_out || host.skitching)) return std::nullopt;
    if (host.fixed_in_air) return std::nullopt;
    if (f.was_grinding && !f.board_on_ground) {
        if (f.air_time > .2f && f.landing_height > -1.f) return to("GrindExitAir", "bl_grindexit", .5f);
        if (f.air_time > .2f && f.max_height < 1.f && host.deck_position[1] - host.launch_position[1] > 0.f) return to("GrindExitAir2", "bl_grindexit");
        if (f.air_time > 1.5f) return to("GrindExitAirHigh", "bl_air", .5f);
        if (f.air_time > .2f) return to("GrindExitAirMed", f.previous_shot.c_str()); // it says Low_Air, which no shot is called: Skate 1 sets none (823BDEC0, 823C14A0)
        if (f.air_time < .2f) return to("GrindExitGround", "bl_chase");
    }
    if (f.air_time > .1f) {
        if (f.landing_height < -400000.f) return to("Air.AirPredictorBugFix", "lowollie");
        if (f.reentry) {
            if (f.air_time < 1.35f) return to("Air.Reentry.ShortAir", "lowair", .5f);
            if (f.max_height < 1.f) return to("Air.Reentry.LowAir", "lowair", .5f);
            if (f.camera_side < 0.f) // PreviousHeading: the side of the wall the camera was on when the shot last changed
                return to("Air.Reentry.Frontside", "bl_fs_high_reentryair", .5f);
            return to("Air.Reentry.Backside", "bl_bs_high_reentryair", .5f);
        }
        if (!f.was_grinding && f.air_time > 2.f) return to("Air.MegaParkAirBugFix", "bl_air"); // its slow motion is not made
        if (f.launch_incline > 60.f && f.air_time < 1.35f) return to("Air.Air_Up", "lowair");
        if (f.launch_incline > 60.f) return to("Air.Air_Up_High", "bl_air", .3f);
        if (f.max_height < 1.5f && f.landing_height > -2.f) return to("Air.LowOllie", "lowollie");
        if (f.height_distance_ratio > .5f) return to("Air.OutOfFrame", "bl_air", .3f);
        return to("Air.DefaultAir", "bl_air");
    }
    // Skate 3's plants and bonelesses, after Air as in Skate 3's own graph.
    if (host.graph_branches && (host.handplant || host.footplant || host.boneless)) return std::nullopt;
    if (f.grinding) {
        // (These three say transitionOut 0, which Skate 1 does not take: it stores one above 0 alone, 823C1564.)
        if (f.grind_ledge_left) return to("Grinding.GrindingLedgeLeft", "bl_grindleft");
        if (f.grind_ledge_right) return to("Grinding.GrindingLedgeRight", "bl_grindright");
        // Two shots: as the state begins Skate 1 sets the one with the lower score, the first of equals (Begin 823AFED0 -> 823C14A0), and
        // keeps it. Skate 1's order is backside, frontside.
        constexpr const char* state = "Grinding.GrindingDefault";
        if (f.state == std::string("OnBoard.") + state) return to(state, f.previous_shot.c_str());
        return to(state, f.shot_cost && f.shot_cost("bl_fsgrind2") < f.shot_cost("bl_bsgrind2") ? "bl_fsgrind2" : "bl_bsgrind2");
    }
    const bool turning = f.turning_centred_time < .3f && f.speed > 1.f;
    if (host.on_road) return turning ? to("Road.RoadTurning", "bl_road_turning") : to("Road.RoadStraight", "bl_road");
    if (host.manual && f.launch_incline < 45.f) return to("Ground.Manual", "bl_manual");
    if (turning) return to("Ground.Turning", "bl_turning");
    if (host.preparing_to_jump && f.launch_incline < 30.f) return to("Ground.OllieAnticipation", "ollieanticipation");
    return to("Ground.Forwards", "bl_chase");
}

// `data`: Skate 1's data folder (find_skate1_data). `skate3`: the profile Skate 1's goes over. Throws std::runtime_error when a
// piece is missing or does not fit. Nothing is written anywhere.
inline std::shared_ptr<const CameraProfile> load_skate1(const std::filesystem::path& data, const CameraProfile& skate3) {
    using namespace skate3::assets;
    const auto packed = [&](const char* big, const char* name) {
        const BigArchive archive(data / "big" / big, false);
        const auto* entry = archive.find(name);
        if (!entry) throw std::runtime_error(std::string("no ") + name + " in " + big);
        const auto bytes = archive.read(*entry);
        return std::string(bytes.begin(), bytes.end());
    };
    const auto file = [&](const char* name) {
        skate3::io::ifstream in(data / "db" / name, std::ios::binary);
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (bytes.empty()) throw std::runtime_error(std::string("no db/") + name);
        return bytes;
    };
    auto out = std::make_shared<CameraProfile>(skate3);
    const auto shots = parse_skate1_shots(packed("miscload.big", "data/script/camera/Default_definitions.lua"));
    // a shot the choice can pick, or one it blends, that the file lacks would be Skate 3's by the same name, or throw in play
    std::vector<std::string> open(std::begin(kSkate1PickShots), std::end(kSkate1PickShots));
    for (std::set<std::string> seen; !open.empty();) {
        const std::string name = std::move(open.back());
        open.pop_back();
        if (!seen.insert(name).second) continue;
        const auto shot = shots.find(name);
        if (shot == shots.end()) throw std::runtime_error("no camera shot " + name);
        for (const auto& child : shot->second.children) if (!child.empty()) open.push_back(child);
    }
    for (const auto& [name, shot] : shots) out->shots[name] = shot;
    const auto vlt = file("skater.vlt"), bin = file("skater.bin");
    skate1_settings(AttribDatabase::load(vlt, bin, vlt, bin), out->settings);
    std::istringstream shake(packed("miscgame.big", "data/camera/1.shk")); // a row count, then eight floats a row
    std::size_t rows = 0;
    if (!(shake >> rows) || rows == 0 || rows > 100000) throw std::runtime_error("bad data/camera/1.shk");
    out->shake.assign(rows, {});
    for (auto& row : out->shake)
        for (float& v : row)
            if (!(shake >> v)) throw std::runtime_error("short data/camera/1.shk");
    out->one_angle = true;
    out->code = skate3::research::CameraCode::skate1;
    return out;
}

} // namespace deck_camera_graph
