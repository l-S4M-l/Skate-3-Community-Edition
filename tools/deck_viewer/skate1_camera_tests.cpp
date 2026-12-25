// ==== skate 1 / 2 physics ==== Skate 1's camera (skate1_camera.hpp; research/SKATE1_PHYSICS.md, "Camera"): its rules on a made-up graph,
// made-up shots and a made-up world. `ride_as_proven` holds the picture of the state in which the whole step was compared with the game's.
#include "skate1_camera.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
namespace s1 = skate3::viewer::skate1;
using s1::CamVec;
using Values = std::vector<std::pair<std::string, std::string>>;

int failures = 0;
void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL %s\n", what);
}
template <class Use> std::string refusal(Use use) {
    try { use(); } catch (const std::runtime_error& e) { return e.what(); }
    return {};
}
CamVec minus(const CamVec& a, const CamVec& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
float dot(const CamVec& a, const CamVec& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float length(const CamVec& a) { return std::sqrt(dot(a, a)); }

std::string shot(const std::string& name, const Values& changes = {}) {
    Values v{{"ShotType", "0"}, {"TransitionTime", "0.5"}, {"ArmLength", "2.5"}, {"LensLength", "18"}, {"DirectionSmoothing", "0.8"}, {"ElevationSmoothing", "0.8"},
             {"PanSmoothing", "0.8"}, {"TiltSmoothing", "0.8"}, {"HeadWeight", "0"}, {"HipsWeight", "1"}, {"GrindWeight", "0"}, {"COMWeight", "0"}, {"BoardWeight", "0"},
             {"TrajectoryWeight", "0"}, {"AnchorWeight", "0"}, {"Heading", "3.1"}, {"Elevation", "0.2"}, {"FixedDutch", "0"}, {"FramingX", "0"}, {"FramingY", "0"},
             {"FollowSubjectInAir", "true"}, {"MirrorForStance", "false"}, {"SnapToReferencePoint", "false"}, {"UsePreviousShot", "false"}, {"Collision", "0"},
             {"Anchor", "0"}, {"CompassNorth", "0"}, {"BlendValue", "0"}, {"BlendType", "0"}, {"BlendSmoothing", "0.9"}};
    for (int i = 1; i < 6; ++i) { v.push_back({"BlendPoint" + std::to_string(i), "0"}); v.push_back({"BlendShot" + std::to_string(i), "\"\""}); }
    for (const auto& [key, value] : changes) std::find_if(v.begin(), v.end(), [&](const auto& p) { return p.first == key; })->second = value;
    std::string line = "    Shot{ name = \"" + name + "\"";
    for (const auto& [key, value] : v) line += ", " + key + " = " + value;
    return line + " }\n";
}
std::string state(const std::string& name, const std::string& condition, const std::string& behaviour) {
    return "<state name=\"" + name + "\">" + (condition.empty() ? "" : "<expression><condition " + condition + " mask=\"always\"/></expression>") +
           "<behaviour name=\"CameraChooseShot\" " + behaviour + "/></state>";
}
s1::CameraFiles files() {
    s1::CameraFiles f;
    f.graph = "<state name=\"Camera\" policy=\"Priority\">" + state("Fall", "name=\"IsWipingOut\"", "shot1=\"Fall\"") +
              state("Air", "name=\"PredictedAirTime\" value=\"0.1\" comparison=\"GreaterThan\"", "shot1=\"NotInTheFile\" shot2=\"Air\"") +
              state("Left", "name=\"IsGrindLedgeLeft\"", "shot1=\"Left\"") + state("Right", "name=\"IsGrindLedgeRight\"", "shot1=\"Right\"") +
              state("Manual", "name=\"IsInManual\"", "shot1=\"Side\"") + state("Ground", "", "shot1=\"Ground\"") + "</state>";
    f.shots = "-- made up\nGroup( \"OnBoard\" )\n" + shot("Ground") + shot("Air", {{"ArmLength", "3.5"}, {"Anchor", "2"}, {"TrajectoryWeight", "0.5"}}) +
              shot("Fall", {{"ArmLength", "2"}, {"Anchor", "1"}, {"CompassNorth", "2"}}) + shot("Left", {{"Heading", "2.4"}, {"Anchor", "3"}, {"GrindWeight", "1"}}) +
              shot("Right", {{"Heading", "-2.4"}, {"Anchor", "3"}, {"GrindWeight", "1"}}) +
              shot("Side", {{"Heading", "2.6"}, {"MirrorForStance", "true"}, {"FramingX", "0.2"}, {"FixedDutch", "0.05"}}) + "EndGroup()\n";
    f.shake = "8\r\n";
    for (int i = 0; i < 8; ++i) for (int k = 0; k < 8; ++k) f.shake += std::to_string(std::sin(1.3f * static_cast<float>(i * 8 + k))) + (k == 7 ? "\r\n" : " ");
    return f;
}
s1::CameraSettings settings() {
    s1::CameraSettings s;
    s.heading = {8.f, 5.f, 80.f, .1f, .6f}; s.elevation = {4.f, 5.f, 60.f, .05f, .5f}; s.pan = {8.f, 10.f, 90.f, .05f, .5f}; s.tilt = {6.f, 10.f, 90.f, .05f, .5f};
    for (int i = 0; i < 8; ++i) {
        s.push_curve.x[i] = s.pump_curve.x[i] = s.pan_curve.x[i] = static_cast<float>(i) / 7.f;
        s.push_curve.y[i] = s.pump_curve.y[i] = .5f * std::sin(3.1f * static_cast<float>(i) / 7.f);
        s.pan_curve.y[i] = static_cast<float>(i) / 7.f;
    }
    s.push_duration = .8f; s.push_smoothing = .9f; s.pump_duration = .5f; s.pump_smoothing = .8f; s.pumping_minimum = .02f;
    s.height_offset = .1f; s.heading_response = .3f; s.turning_deadzone = .2f; s.roll_speed = 2.f;
    s.lookahead = 1.f; s.avoidance_smoothing = .9f; s.avoidance_ease_out = .5f; s.subject_speed = 30.f; s.subject_acceleration = 200.f;
    s.pan_umbra = .05f; s.pan_penumbra = .6f; s.pan_smoothing = .7f;
    s.lineup_time = .3f; s.lineup_speed = 3.f; s.zone_minimum_speed = 1.f; s.zone_maximum_speed = 8.f; s.zone_size = .3f; s.zone_smoothing = .5f; s.distance_smoothing = .9f;
    for (int i = 0; i < 4; ++i) for (int k = 0; k < 4; ++k) s.amplitude_curve[i][k] = s.frequency_curve[i][k] = static_cast<float>(i) / 3.f;
    s.grind_shake = .4f; s.impulse = 1.f; s.impulse_minimum = 1.f; s.impulse_maximum = 8.f; s.impulse_frequency = 12.f; s.impulse_decay = .9f;
    s.amplitude_minimum = 0.f; s.amplitude_maximum = 1.f; s.amplitude_speed = 14.f; s.frequency_minimum = 2.f; s.frequency_maximum = 9.f; s.frequency_speed = 14.f;
    s.shake_rate = 1.f; s.shake_translation = .02f; s.shake_rotation = .01f; s.shake_roll = .01f;
    s.deck_length = .3f; s.deck_width = .2f;
    return s;
}

// A floor at 0 and a wall at z = wall_z, for a ball.
std::optional<skate3::research::CameraHit> world(const CamVec& a, const CamVec& b, float radius, float wall_z) {
    std::optional<skate3::research::CameraHit> best;
    const auto plane = [&](const CamVec& n, float d) {
        const float from = dot(a, n) - d - radius, to = dot(b, n) - d - radius;
        if (to >= 0.f || to >= from) return;
        const float t = from <= 0.f ? 0.f : from / (from - to);
        if (best && best->fraction <= t) return;
        skate3::research::CameraHit h{};
        h.fraction = t; h.normal = n;
        for (int i = 0; i < 3; ++i) h.position[i] = a[i] + (b[i] - a[i]) * t - n[i] * radius;
        best = h;
    };
    plane({0, 1, 0}, 0.f);
    plane({0, 0, 1}, wall_z);
    return best;
}
s1::Camera camera(float wall_z = -1000.f) {
    s1::Camera c(settings(), files());
    c.set_collision([wall_z](const CamVec& a, const CamVec& b, float r) { return world(a, b, r, wall_z); });
    return c;
}
// Rolling along z at `speed`, the board at `at`.
s1::CameraInput rolling(const CamVec& at, float speed) {
    skate3::research::CameraSubject s;
    s.deck_position = at; s.velocity = {0, 0, speed};
    s.com = {at[0], at[1] + .9f, at[2]}; s.hips = {at[0], at[1] + .95f, at[2]}; s.head = {at[0], at[1] + 1.6f, at[2]};
    s.pushable_speed = true;
    auto in = s1::camera_input(s);
    in.last_ground = at;
    return in;
}
void hold(s1::Camera& c, const s1::CameraInput& in, int steps) { for (int i = 0; i < steps; ++i) c.update(in); }

void reading() {
    const auto shots = s1::read_camera_shots(files().shots);
    check(shots.size() == 6 && shots.at("Air").values.arm_length == 3.5f && shots.at("Air").values.weights[5] == .5f && shots.at("Side").values.mirror_for_stance &&
              shots.at("Left").values.anchor == 3 && shots.at("Fall").values.compass_north == 2, "the shots and their values");
    std::string cut = files().shots;
    cut.replace(cut.find("ArmLength"), 3, "Leg");
    check(refusal([&] { s1::read_camera_shots(cut); }).find("ArmLength") != std::string::npos, "a shot without its arm is named");
    check(!refusal([] { s1::read_camera_shots("nothing"); }).empty(), "a file without shots is refused");
    auto broken = files();
    broken.shake = "8\r\n1 2 3";
    check(!refusal([&] { s1::Camera c(settings(), broken); }).empty(), "a cut shake file is refused");
}

void inputs() {
    skate3::research::CameraSubject s;
    s.trajectory_valid = true; s.trajectory_time = .25f; s.trajectory_duration = 1.f;
    s.steering = {.1f, .2f, .3f, .4f};
    s.deck_position = {1, 2, 3}; s.com = {1, 2.9f, 3};
    const auto in = s1::camera_input(s);
    check(in.trajectory && in.air_time == .25f && in.total_time == 1.f && in.collision_time == .75f, "what is left of the jump");
    check(in.animation_turn == .2f && in.input_turn == .3f && in.input_kickturn == .4f && std::fabs(in.com_to_deck - .9f) < 1e-5f, "the turns and the crouch");
}

void following() {
    auto c = camera();
    auto in = rolling({0, .1f, 0}, 0.f);
    hold(c, in, 400);
    const auto eye = c.view().position;
    check(c.shot() == "Ground" && std::fabs(length(minus(eye, in.deck)) - 2.5f) < .3f, "an arm's length from the board");
    const auto to = minus(in.hips, eye);
    const auto& [x, y, z] = c.basis();
    check(dot(to, z) / length(to) > .998f, "it looks at the hips"); // up to the pan's umbra, .05
    check(dot(x, {y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0]}) > .999f, "its x is up x the way it looks");
    CamVec p = in.deck;
    for (int i = 0; i < 600; ++i) { p[2] += 5.f / 60.f; c.update(rolling(p, 5.f)); }
    check(c.view().position[2] < p[2] - 1.5f, "it follows behind the way he goes");
    auto far = rolling({80, .1f, 80}, 0.f);
    far.teleported = true;
    hold(c, far, 1);
    far.teleported = false;
    hold(c, far, 4);
    check(length(minus(c.view().position, far.deck)) < 4.f, "a teleport takes it along at once");
}

void choosing() {
    auto c = camera();
    auto in = rolling({0, .1f, 0}, 3.f);
    hold(c, in, 10);
    auto grind = in;
    grind.category = 400; grind.grinding = grind.ledge = true;
    grind.grind_direction = {0, 0, 1}; grind.grind_position = in.deck; grind.ledge_high = {1, 0, 0};
    hold(c, grind, 4);
    const auto first = c.shot();
    check(first == "Left" || first == "Right", "a ledge picks a side");
    grind.ledge_high = {-1, 0, 0};
    hold(c, grind, 4);
    check(c.shot() == first, "the side stays for the whole grind");
    hold(c, in, 4);
    hold(c, grind, 4);
    check(c.shot() != first && (c.shot() == "Left" || c.shot() == "Right"), "the next grind decides again");
    auto air = in;
    air.category = 200; air.airborne = air.trajectory = true;
    air.total_time = air.collision_time = .8f; air.apex_time = .4f; air.start = in.deck; air.apex = {0, 1, 1}; air.landing = {0, .1f, 2};
    hold(c, air, 4);
    check(c.shot() == "Air", "the jump's shot, past the name the file has not");
    auto fall = in;
    fall.wiping_out = true; fall.category = 300;
    hold(c, fall, 4);
    check(c.shot() == "Fall", "a fall has its own shot");
    auto other = camera();
    auto manual = in;
    manual.manual = true;
    hold(other, manual, 4);
    check(other.shot() == "Side", "a manual has its own shot");
    manual.kickturning = true;
    hold(other, manual, 4);
    check(other.shot() == "Ground", "a kickturn is no manual");
}

void walls_and_body() {
    auto c = camera(-1.f);
    auto in = rolling({0, .1f, 0}, 0.f);
    hold(c, in, 300);
    check(c.view().position[2] > -1.f + .18f, "the wall behind him holds it");
    auto free = camera();
    hold(free, in, 300);
    const auto eye = free.view().position;
    in.body = {{eye, {0, 1, 0}, .5f, .3f}}; // someone as thick as a barrel where the camera would be
    hold(free, in, 1);
    check(length(minus(free.view().position, eye)) > .3f * 1.5f, "it is not inside the skater");
}

// One ride through everything: rolling, a manual, a jump, a ledge, a fall, a teleport.
template <class See> void ride(s1::Camera& c, See see) {
    CamVec p{0, .1f, 0};
    float heading = 0.f;
    for (int i = 0; i < 900; ++i) {
        const int part = i / 150;
        heading += part == 1 ? .01f : 0.f;
        const CamVec v{4.f * std::sin(heading), 0.f, 4.f * std::cos(heading)};
        const float t = static_cast<float>(i % 150) / 60.f;
        const bool jump = part == 2 && t < .8f;
        p = {p[0] + v[0] / 60.f, jump ? .1f + 4.f * t - 5.f * t * t : .1f, p[2] + v[2] / 60.f};
        if (i == 750) p = {30, .1f, -20};
        auto in = rolling(p, 0.f);
        in.velocity = {v[0], jump ? 4.f - 10.f * t : 0.f, v[2]};
        in.deck_z = in.hips_look = {std::sin(heading), 0, std::cos(heading)};
        in.deck_x = {in.deck_z[2], 0, -in.deck_z[0]};
        in.last_ground = {p[0], .1f, p[2]};
        in.manual = part == 1; in.mirrored = part >= 1; in.pushing = part == 0 && i % 60 < 20; in.teleported = i == 0 || i == 750;
        in.input_turn = in.animation_turn = part == 1 ? .4f : 0.f;
        if (jump) {
            in.category = 200; in.airborne = in.trajectory = true;
            in.air_time = t; in.total_time = .8f; in.collision_time = .8f - t; in.apex_time = .4f; in.air_heading = in.deck_z;
            const auto at = [&](float w) { return CamVec{p[0] + v[0] * (w - t), .1f + 4.f * w - 5.f * w * w, p[2] + v[2] * (w - t)}; };
            in.start = at(0.f); in.apex = at(.4f); in.landing = at(.8f);
        }
        if (part == 3) { in.category = 400; in.grinding = in.ledge = true; in.grind_direction = in.deck_z; in.grind_position = p; in.ledge_high = in.deck_x; }
        if (part == 4) { in.category = 300; in.wiping_out = true; }
        c.update(in);
        see(i, c.view());
    }
}
void demos() {
    auto c = camera(), fresh = camera();
    ride(c, [](int, const auto&) {});
    c.start_clean();
    std::vector<CamVec> again, first;
    ride(c, [&](int, const auto& v) { again.push_back(v.position); again.push_back({v.yaw, v.pitch, v.roll}); });
    ride(fresh, [&](int, const auto& v) { first.push_back(v.position); first.push_back({v.yaw, v.pitch, v.roll}); });
    check(again == first, "after a clean start the same ride gives the same picture, bit for bit");
}
void cuts() {
    const auto behind = [](const s1::Camera& c, const s1::CameraInput& in) { // an arm's length away, on the side he comes from
        const auto to = minus(in.deck, c.view().position);
        return std::fabs(length(to) - 2.5f) < .6f && dot(to, in.deck_z) > 1.5f;
    };
    auto c = camera();
    auto in = rolling({40, .4f, 40}, 0.f);
    in.airborne = in.trajectory = true; in.category = 200; in.state = 201;
    c.tick(in);
    check(c.shot() == "Ground" && c.fov_degrees() > 20.f && c.fov_degrees() < 100.f && behind(c, in), "the first picture is behind him, dropped from a height too");
    check(std::fabs(std::tan(c.view().fov_y * .5f) - c.fov_degrees() / 90.f) < 1e-5f, "the lens as Skate 1 draws it");
    { // a riding shot that rises with the speed and looks at the board, far from the world's origin, with no last ground yet
        auto f = files();
        const Values low{{"HipsWeight", "0"}, {"BoardWeight", "1"}};
        const auto ground = f.shots.find("    Shot{ name = \"Ground\"");
        f.shots.replace(ground, f.shots.find('\n', ground) + 1 - ground, shot("Slow", low) + shot("Fast", {{"HipsWeight", "0"}, {"BoardWeight", "1"}, {"Elevation", "1.2"}}) +
            shot("Ground", {{"ShotType", "1"}, {"BlendType", "1"}, {"BlendShot1", "\"Slow\""}, {"BlendShot2", "\"Fast\""}, {"BlendPoint1", "10"}, {"BlendPoint2", "20"}}));
        s1::Camera start(settings(), f);
        auto high = rolling({40, 40.f, 40}, 0.f);
        high.last_ground = {};
        start.tick(high);
        check(start.view().position[1] < 41.3f, "the start is no ride from the world's origin");
        check(start.view().pitch > -.6f, "the first picture looks at his board, not at the bottom of the world");
    }
    in = rolling({40, .1f, 40}, 0.f);
    for (int i = 0; i < 90; ++i) c.tick(in);
    in.wiping_out = true; in.category = 300; in.state = 300; in.hips = in.com = {43, .3f, 41};
    for (int i = 0; i < 60; ++i) c.tick(in);
    const auto fallen = c.view().position;
    in.wiping_out = false; in.category = 700; in.state = 702;
    c.tick(in);
    check(c.shot() == "Fall" && c.view().position == fallen, "before he is moved the picture stands");
    in = rolling({60, .1f, 20}, 0.f);
    in.deck_z = {1, 0, 0}; in.deck_x = {0, 0, -1}; in.teleported = true; in.state = 100;
    c.tick(in);
    check(c.shot() == "Ground" && behind(c, in), "the return is one cut to behind him");
}
void ride_as_proven() {
    constexpr float proven[6][6] = { // place, yaw, pitch, roll at ticks 100, 250, ...
        {-0.1025f, 1.0971f, 4.2307f, 0.0406f, -0.0185f, 0.f},
        {2.4239f, 1.0972f, 13.2695f, 0.0386f, -0.0180f, -0.0483f},
        {10.4753f, 1.1040f, 17.0060f, 1.5305f, -0.0242f, 0.0017f},
        {20.9744f, 1.0961f, 19.3173f, 2.2227f, -0.2061f, -0.0002f},
        {31.4198f, 1.5472f, 17.1926f, 0.9306f, -0.2451f, 0.f},
        {34.7163f, 0.7981f, -17.9914f, 2.2428f, -0.0894f, 0.f},
    };
    auto c = camera();
    ride(c, [&](int i, const auto& v) {
        if (i % 150 != 100) return;
        const float now[]{v.position[0], v.position[1], v.position[2], v.yaw, v.pitch, v.roll};
        float worst = 0.f;
        for (int k = 0; k < 6; ++k) worst = std::max(worst, std::fabs(now[k] - proven[i / 150][k]));
        if (worst < 2e-3f) return; // two maths libraries, not two cameras
        ++failures;
        std::printf("FAIL the proven ride, tick %d: {%.4ff, %.4ff, %.4ff, %.4ff, %.4ff, %.4ff}\n", i, now[0], now[1], now[2], now[3], now[4], now[5]);
    });
}
} // namespace

int main() {
    reading();
    inputs();
    following();
    choosing();
    walls_and_body();
    demos();
    cuts();
    ride_as_proven();
    std::printf(failures ? "skate 1 camera: %d failures\n" : "skate 1 camera: ok\n", failures);
    return failures ? 1 : 0;
}
