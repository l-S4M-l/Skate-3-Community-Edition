// The scripted rides and hand-made graph inputs the camera style tests share (camera_skate1_tests.cpp, camera_skate2_tests.cpp).
#pragma once
#include "skate3/camera_rig.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

namespace {
using namespace skate3::research;
int failures = 0;
void check(bool ok, const std::string& what) { if (!ok) ++failures, std::printf("FAIL %s\n", what.c_str()); }
bool near_to(float a, float b, float tolerance = 1e-4f) { return std::fabs(a - b) <= tolerance; }
constexpr float kDt = 1.f / 60.f, kDeg = 0.0174532925f;

// ---------------------------------------------------------------- the scripted rides
struct Ride { const char* name; float speed; int from; };
enum { kStanding, kRolling, kFast, kOllie, kBigAir, kManual, kGrind, kLedge, kBail, kOnFoot, kRides };
constexpr Ride kRide[kRides]{{"standing", 0.f, 0}, {"rolling", 4.5f, 0}, {"fast", 14.f, 0}, {"ollie", 4.5f, 240}, {"big air", 4.5f, 240},
                             {"manual", 4.5f, 120}, {"grind", 4.5f, 120}, {"ledge grind", 4.5f, 120}, {"bail", 4.5f, 240}, {"on foot", 1.5f, 0}};

CameraSubject subject(int kind, int i, unsigned camera_type) {
    const Ride& ride = kRide[kind];
    const float z = ride.speed * kDt * static_cast<float>(i);
    float height = 0.f;
    CameraSubject s;
    s.graph_branches = s.wipeout_branch = true;
    s.camera_type = camera_type;
    s.velocity = {0, 0, ride.speed};
    if (i >= ride.from) switch (kind) {
    case kOllie: case kBigAir: { // 0.8 s in the air: a low hop, or a 1.9 m jump
        const float t = static_cast<float>(i - ride.from) * kDt, peak = kind == kOllie ? 0.8f : 1.9f;
        if (t >= 0.8f) break;
        height = std::max(0.f, peak * (1.f - (t - 0.4f) * (t - 0.4f) / 0.16f));
        s.in_ground_physics = false; s.trajectory_valid = true;
        s.trajectory_time = t; s.trajectory_duration = 0.8f; s.apex_time = 0.4f;
        s.launch_position = {0, 0, ride.speed * kDt * static_cast<float>(ride.from)};
        s.landing_position = {0, 0, s.launch_position[2] + ride.speed * 0.8f};
        s.apex_position = {0, peak, s.launch_position[2] + ride.speed * 0.4f};
        break;
    }
    case kManual: s.manual = true; break;
    case kGrind: case kLedge:
        s.grinding = true; s.in_ground_physics = false; s.grind_direction = {0, 0, 1};
        s.grind_ledge = kind == kLedge; s.grind_high_side = {1, 0, 0};
        break;
    case kBail: s.wiping_out = true; break;
    default: break;
    }
    if (kind == kOnFoot) { s.off_board = true; s.in_ground_physics = false; }
    s.deck_position = {0, height, z}; s.board = s.deck_position;
    s.com = {0, height + 0.95f, z}; s.damped_com = s.com; s.hips = s.com; s.head = {0, height + 1.6f, z};
    s.left_foot = s.right_foot = s.deck_position;
    return s;
}

float distance(const CamVec& a, const CamVec& b) { return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]); }
float angle(const CamVec& a, const CamVec& b) { return std::acos(std::clamp(a[0] * b[0] + a[1] * b[1] + a[2] * b[2], -1.f, 1.f)) / kDeg; }
bool identical(const CameraRig& a, const CameraRig& b) {
    return std::memcmp(&a.view(), &b.view(), sizeof(CameraView)) == 0 && a.basis() == b.basis() && a.fov_degrees() == b.fov_degrees() &&
           a.state() == b.state() && a.shot() == b.shot();
}

struct Facts { // a rolling skater, changed by each case
    CameraSubject host;
    std::string previous = "bl_chase";
    float air_time = 0, max_height = 0, ratio = 0, landing = 0, transfer = 0, frontside = 0, launch = 0, grind = 0, speed = 4.5f, centred = 1.f;
    bool on_board_ground = true, grinding = false, was_grinding = false, reentry = false, left = false, right = false;
    float side = 0;
    std::string state;
    std::function<float(const std::string&)> cost;
    Facts() { host.graph_branches = host.wipeout_branch = true; }
};

// Where the camera of `profile` ends up behind a skater who has stood still for ten seconds, with this world round him.
CameraView standing(const CameraProfile& skate3, const std::function<void(CameraRig&)>& style, CameraCollisionFn world) {
    CameraRig rig(skate3);
    if (style) style(rig);
    rig.set_collision(std::move(world));
    for (int i = 0; i < 600; ++i) rig.update(subject(kStanding, 0, 0), kDt);
    return rig.view();
}
CameraCollisionFn drop_ahead(float z, float depth);
CameraCollisionFn wall_behind(float z) { // a floor and a wall across the way at z, the camera's side of the skater
    return [z, floor = drop_ahead(1000.f, 0.f)](const CamVec& from, const CamVec& to, float radius) -> std::optional<CameraHit> {
        if (!(from[2] > z && to[2] < z)) return floor(from, to, radius);
        const float f = (from[2] - z) / (from[2] - to[2]);
        return CameraHit{f, {from[0] + (to[0] - from[0]) * f, from[1] + (to[1] - from[1]) * f, z}, {0, 0, 1}};
    };
}
CameraCollisionFn drop_ahead(float z, float depth) { // the floor, and from z on one `depth` below it
    return [z, depth](const CamVec& from, const CamVec& to, float) -> std::optional<CameraHit> {
        const float floor = to[2] > z ? -depth : 0.f;
        if (!(from[1] >= floor && to[1] < floor)) return std::nullopt;
        const float f = (from[1] - floor) / (from[1] - to[1]);
        return CameraHit{f, {from[0] + (to[0] - from[0]) * f, floor, from[2] + (to[2] - from[2]) * f}, {0, 1, 0}};
    };
}
// What both older cameras' code does unlike Skate 3's: the projection, and no lift over a wall that pulls the camera in.
void check_older(const char* name, const CameraProfile& skate3, const std::function<void(CameraRig&)>& style) {
    const auto open = standing(skate3, style, drop_ahead(1000.f, 0.f)), shut = standing(skate3, style, wall_behind(-1.f));
    const auto open3 = standing(skate3, {}, drop_ahead(1000.f, 0.f)), shut3 = standing(skate3, {}, wall_behind(-1.f));
    check(near_to(open.fov_y / kDeg, 73.06f, .01f) && near_to(open3.fov_y / kDeg, 66.67f, .01f),
          std::string(name) + ": 73.06 degrees high, Skate 3's 66.67 (" + std::to_string(open.fov_y / kDeg) + ", " + std::to_string(open3.fov_y / kDeg) + ")");
    std::printf("WALL %-8s camera %.2f m high, %.2f without it; Skate 3's %.2f, %.2f\n", name, shut.position[1], open.position[1], shut3.position[1], open3.position[1]);
    check(shut.position[1] < open.position[1] + .02f && shut.position[2] > open.position[2] + .3f, std::string(name) + ": pulled in by the wall, not lifted");
    check(shut3.position[1] > open3.position[1] + .1f, "Skate 3's is lifted");
}
} // namespace
