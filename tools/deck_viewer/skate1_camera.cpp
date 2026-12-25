// Skate 1's own riding camera (skate1_camera.hpp). Addresses are retail Skate 1's; research/SKATE1_PHYSICS.md, "Camera".
#include "skate1_camera.hpp"

#include "set_graphs.hpp"
#include "skate3/anim/graph_compile.hpp"
#include "skate3/anim/graph_host.hpp"
#include "skate3/anim/graph_intents.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

namespace skate3::viewer::skate1 {
namespace graph = anim::graph;
namespace {
using V = CamVec;
using Q = std::array<float, 4>;
constexpr float kStep = 0.016666668f; // 8211CA5C: every part of this camera counts in it
constexpr float kPi = 3.1415927f, kTau = 6.2831855f, kHalfPi = 1.5707964f, kDegree = 0.017453292f;
constexpr float kMax = std::numeric_limits<float>::max();

// ---------------------------------------------------------------- maths
// shortcut: the angle, basis, quaternion, path and shake helpers are the same functions camera_rig.cpp keeps to itself (Skate 3's are
// Skate 1's), one shared header when that file is free again.
V sub(const V& a, const V& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V add(const V& a, const V& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V scale(const V& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
V along(const V& start, const V& direction, float s) { return add(start, scale(direction, s)); }
float dot(const V& a, const V& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V cross(const V& a, const V& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
float length(const V& a) { return std::sqrt(dot(a, a)); }
V normalize(const V& a) { const float l = length(a); return l > 0.f ? scale(a, 1.f / l) : a; }
V horizontal(const V& a) { return {a[0], 0.f, a[2]}; }
bool moving(const V& a) { constexpr float e = 1.1920929e-7f; return std::fabs(a[0]) > e || std::fabs(a[1]) > e || std::fabs(a[2]) > e; } // 82147904
// As the game's compiler does it: 0 / 0 comes out as the lower end (a blend of no length stands still for its first step).
float clamp(float v, float low, float high) { v = low - v < 0.f ? v : low; return high - v < 0.f ? high : v; }
float unit(float v) { return clamp(v, 0.f, 1.f); }
float lerp(float a, float b, float t) { return std::fma(b - a, t, a); }

float wrap(float a) { // 8239EEF8
    if (a >= -kPi && a < kPi) return a;
    const float r = static_cast<float>(-(static_cast<double>(std::trunc(a / kTau)) * kTau - a));
    if (r >= kPi) return r - kTau;
    return r < -kPi ? r + kTau : r;
}
float turn(float from, float to, float t) { return wrap(from + wrap(wrap(to - from) * t)); } // 823CDD70, the short way round
float sine_blend(float t) { return std::fma(std::sin(std::fma(unit(t), kPi, -kHalfPi)), 0.5f, 0.5f); }
float arc_tangent(float n, float d) { // 823CD990 with its quadrants
    if (d == 0.f) return std::copysign(kHalfPi, n);
    const float angle = std::atan(n / d);
    return 0.f > d ? std::copysign(kPi, n) + angle : angle;
}
struct Angles { float pitch, yaw; };
Angles angles_of(const V& d) { // 8239F250
    const float h = std::sqrt(d[0] * d[0] + d[2] * d[2]);
    if (!(h > 9.99999975e-5f)) return {0.f, 0.f};
    const float x = d[0] / h, z = d[2] / h;
    float part, base;
    if (x >= 0.f) { if (z >= 0.f) { part = x; base = 0.f; } else { part = -z; base = kHalfPi; } }
    else if (z <= 0.f) { part = -x; base = kPi; }
    else { part = z; base = 4.71238899f; }
    return {std::asin(clamp(d[1], -1.f, 1.f)), wrap(std::asin(clamp(part, -1.f, 1.f)) + base)};
}
struct Basis { V x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}; };
Basis basis_of(float pitch, float yaw, float roll) {
    const float sp = std::sin(pitch), cp = std::cos(pitch), sy = std::sin(yaw), cy = std::cos(yaw), sr = std::sin(roll), cr = std::cos(roll);
    return {{cy * cr, cy * sr, -sy}, {sy * sp * cr - cp * sr, sy * sp * sr + cp * cr, cy * sp}, {sy * cp * cr + sp * sr, sy * cp * sr - sp * cr, cy * cp}};
}
V transform(const Basis& b, const V& v) { return add(add(scale(b.x, v[0]), scale(b.y, v[1])), scale(b.z, v[2])); }
Basis operator*(const Basis& parent, const Basis& local) { return {transform(parent, local.x), transform(parent, local.y), transform(parent, local.z)}; }
Basis roll_about(const Basis& b, const V& axis, float angle) { // 823CB508
    const float c = std::cos(angle), s = std::sin(angle);
    const auto r = [&](const V& v) { return add(add(scale(v, c), scale(cross(axis, v), s)), scale(axis, dot(axis, v) * (1.f - c))); };
    return {r(b.x), r(b.y), r(b.z)};
}
Basis looking(const V& back) { const V right = normalize(cross({0, 1, 0}, back)); return {right, normalize(cross(back, right)), back}; }
Q quaternion_of(const Basis& b) {
    const float x = b.x[0], y = b.y[1], z = b.z[2];
    Q q;
    if (x + y + z > 0.f) q = {b.y[2] - b.z[1], b.z[0] - b.x[2], b.x[1] - b.y[0], 1.f + x + y + z};
    else if (x > y && x > z) q = {1.f + x - y - z, b.y[0] + b.x[1], b.z[0] + b.x[2], b.y[2] - b.z[1]};
    else if (y > z) q = {b.y[0] + b.x[1], 1.f - x + y - z, b.z[1] + b.y[2], b.z[0] - b.x[2]};
    else q = {b.z[0] + b.x[2], b.z[1] + b.y[2], 1.f - x - y + z, b.x[1] - b.y[0]};
    const float l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (float& v : q) v /= l;
    return q;
}
V back_of(const Q& q) { return {2.f * (q[0] * q[2] + q[3] * q[1]), 2.f * (q[1] * q[2] - q[3] * q[0]), 1.f - 2.f * (q[0] * q[0] + q[1] * q[1])}; }
Q slerp(Q from, const Q& to, float t) {
    float d = from[0] * to[0] + from[1] * to[1] + from[2] * to[2] + from[3] * to[3];
    if (0.f > d) { for (float& v : from) v = -v; d = -d; }
    Q q{};
    if (d > .99f) {
        float n = 0.f;
        for (int i = 0; i < 4; ++i) { q[i] = lerp(from[i], to[i], t); n += q[i] * q[i]; }
        for (float& v : q) v /= std::sqrt(n);
        return q;
    }
    const float angle = std::acos(std::min(1.f, d)), s = std::sin(angle), a = std::sin((1.f - t) * angle) / s, b = std::sin(t * angle) / s;
    for (int i = 0; i < 4; ++i) q[i] = from[i] * a + to[i] * b;
    return q;
}

// ---------------------------------------------------------------- compass
// 823AC778: which way "north" is for the shots: the way the board goes, or the way the slope falls.
struct CompassInput {
    V launch_normal{}, landing_normal{}, forward{}, position{}, heading{}, start{}, landing{}, grind_direction{};
    float fraction{};
    bool trajectory{}, hold{}, teleported{}, wiping_out{}, grinding{};
};
struct Compass {
    float ground{}, velocity{}, incline{}, landing{}; // +228, +232, +236, +240
    float slow_time{}, zone{};                        // +312, +316
    V position{}, previous{};                         // +80, +288
    std::array<float, 2> zone_position{}, zone_velocity{};
    V raw_velocity{};

    static float slope(const V& normal) { return normal[1] > .9998f ? 0.f : arc_tangent(-normal[0], normal[2]); } // 823ACC70

    void follow(const CompassInput& in, const CameraSettings& s, float dt) { // 823ACF38
        if (in.teleported || in.hold) { raw_velocity = {}; zone_velocity = {}; return; }
        raw_velocity = scale(sub(in.position, previous), 1.f / dt);
        if (in.wiping_out) zone = 1.f;
        else zone += (1.f - s.zone_smoothing) * (unit((length(horizontal(raw_velocity)) - s.zone_maximum_speed) / (s.zone_minimum_speed - s.zone_maximum_speed)) * s.zone_size - zone);
        // 823C27B8: a ring of the zone's size is pulled along.
        const float dx = in.position[0] - zone_position[0], dz = in.position[2] - zone_position[1], distance = std::sqrt(dx * dx + dz * dz);
        const auto before = zone_position;
        if (distance > zone) { zone_position[0] += dx / distance * (distance - zone); zone_position[1] += dz / distance * (distance - zone); }
        zone_velocity = dt == 0.f ? std::array<float, 2>{} : std::array<float, 2>{(zone_position[0] - before[0]) / dt, (zone_position[1] - before[1]) / dt};
        previous = in.position;
    }
    void update(const CompassInput& in, const CameraSettings& s, float dt) {
        position = in.position;
        if (!in.trajectory) { // 823AC7F0
            follow(in, s, dt);
            if (in.grinding) ground = angles_of({-in.grind_direction[0], in.grind_direction[1], in.grind_direction[2]}).yaw;
            else if (dt == 0.f) ground = angles_of(in.forward).yaw;
            else {
                float target = ground, part = 0.f;
                if (in.teleported) slow_time = s.lineup_time;
                const float speed = length(horizontal(raw_velocity));
                if (speed > .5f) {
                    target = wrap(-angles_of(normalize({zone_velocity[0], 0.f, zone_velocity[1]})).yaw);
                    part = unit(s.heading_response * speed);
                    slow_time = 0.f;
                } else if (!in.hold) {
                    slow_time = in.wiping_out ? 0.f : slow_time + dt;
                    if (!(slow_time < s.lineup_time)) { target = wrap(-angles_of(in.forward).yaw); part = s.lineup_speed; }
                }
                const float difference = wrap(target - ground);
                ground = wrap(ground + (in.teleported ? difference : wrap(difference * part)));
            }
        }
        const float launch = slope(in.launch_normal); // 823ACDA0
        incline = wrap((slope(in.landing_normal) - launch) * in.fraction + launch);
        if (in.hold) return; // 823ACE18
        velocity = ground;
        if (in.fraction > 0.f && length(horizontal(sub(in.landing, in.start))) > 1.f) {
            landing = dt == 0.f ? angles_of(in.forward).yaw : wrap(-angles_of(in.heading).yaw);
            velocity = turn(velocity, landing, in.fraction);
        }
    }
};

// ---------------------------------------------------------------- shots
const std::array<const char*, 7> kWeightNames{"HeadWeight", "HipsWeight", "GrindWeight", "COMWeight", "BoardWeight", "TrajectoryWeight", "AnchorWeight"};

// How a value goes from one shot to the next (shotparameterdefinitions.h): with the time, or at once.
void mix(CameraShotValues& out, const CameraShotValues& a, const CameraShotValues& b, float t) {
    out.arm_length = lerp(a.arm_length, b.arm_length, t);
    out.lens_length = lerp(a.lens_length, b.lens_length, t);
    for (int i = 0; i < 4; ++i) out.smoothing[i] = lerp(a.smoothing[i], b.smoothing[i], t);
    for (int i = 0; i < 7; ++i) out.weights[i] = lerp(a.weights[i], b.weights[i], t);
    out.elevation = turn(a.elevation, b.elevation, t);
    out.dutch = turn(a.dutch, b.dutch, t);
    out.framing_x = turn(a.framing_x, b.framing_x, t);
    out.framing_y = turn(a.framing_y, b.framing_y, t);
    out.world_heading = turn(a.world_heading, b.world_heading, t);
    out.arm = slerp(a.arm, b.arm, t);
    out.collision = b.collision;
    out.anchor = b.anchor;
    out.compass_north = b.compass_north;
}
struct Shot { // ShotInstance
    const CameraShotDefinition* definition;
    CameraShotValues values;
    std::array<std::unique_ptr<Shot>, 5> children;
    float amount{};

    Shot(const CameraShotDefinition& d, const CameraShots& shots, const CameraShotValues& previous) : definition(&d), values(d.values) { // 823BFDB0
        if (values.use_previous) {
            const float anchor_weight = values.weights[6];
            values.dutch = previous.dutch; values.lens_length = previous.lens_length;
            values.framing_x = previous.framing_x; values.framing_y = previous.framing_y;
            values.heading = previous.heading; values.elevation = previous.elevation; values.arm_length = previous.arm_length;
            values.weights = previous.weights; values.weights[6] = anchor_weight;
        }
        if (d.type == 1)
            for (std::size_t i = 0; i < children.size(); ++i)
                if (const auto child = shots.find(d.children[i]); child != shots.end()) children[i] = std::make_unique<Shot>(child->second, shots, previous);
    }
};

// ---------------------------------------------------------------- walls
constexpr float kBallRadius = .185f; // 823B6F40: the camera's ball

V arm_end(const V& anchor, const V& offset, float elevation, float heading, float distance) { // 823B7850
    const float se = std::sin(-elevation), ce = std::cos(-elevation), sh = std::sin(-heading), ch = std::cos(-heading);
    return add(add(scale(V{sh * ce, -se, ch * ce}, distance), offset), anchor);
}

// Is a ball of the camera's size at `at` in the skater's body or the board? Retail feels for both as thicker than they are.
bool in_player(const CameraInput& in, const V& at, float deck_length, float deck_width) { // 823B7AC8
    const auto inside = [&](const V& middle, const V& axis, float half_length, float radius) {
        const V away = sub(sub(at, middle), scale(axis, clamp(dot(sub(at, middle), axis), -half_length, half_length)));
        return dot(away, away) < (radius + kBallRadius) * (radius + kBallRadius);
    };
    for (const auto& part : in.body) // 82626D30
        if (inside(part.middle, part.axis, part.half_length, part.radius * (part.half_length > 0.f ? 1.5f : 1.4f))) return true;
    return inside(in.deck, normalize(in.deck_x), deck_length, deck_width * .5f); // 82626F18, along the board's first axis: across it
}

struct Positioner { // 823B71C0
    research::ScalarTracker distance;
    V anchor{}, offset{}, camera{}, last_good{};
    float heading{}, elevation{}, avoidance_heading{}, avoidance_elevation{}, requested = 1.f, clear_time = kMax;
    bool collides = true, colliding{}, wants_avoidance{}, using_avoidance{}, anchor_colliding{}, continuous{};
    research::CameraCollisionFn line;
    std::function<bool(const V&)> touches; // in_player

    Positioner() { distance.target = distance.position = 1.f; }
    void snap() { distance.target = distance.position = requested; distance.velocity = distance.acceleration = 0.f; } // 823B71A0
    enum Try { clear = 0, wall = 1, skater = 2, anchor_in_wall = 3 };
    Try attempt() { // 823B74C8
        camera = arm_end(anchor, offset, elevation, heading, distance.position);
        if (!collides) return clear;
        const auto in_skater = [&] { return touches && touches(camera); };
        const auto hit = line && moving_far(sub(anchor, camera)) ? line(anchor, camera, kBallRadius) : std::nullopt;
        if (!hit) return in_skater() ? skater : clear;
        const float fraction = unit(hit->fraction);
        camera = add(anchor, scale(sub(camera, anchor), fraction));
        if (length(sub(anchor, camera)) * fraction != 0.f) return in_skater() ? skater : wall;
        const V out = sub(anchor, hit->position);
        V push = along(out, normalize(out), .05f);
        if (0.f > dot(push, hit->normal)) push = scale(push, -1.f);
        anchor = add(hit->position, push);
        return anchor_in_wall;
    }
    static bool moving_far(const V& d) { constexpr float e = 1.5258789e-5f; return std::fabs(d[0]) > e || std::fabs(d[1]) > e || std::fabs(d[2]) > e; } // 82147864
    void resolve() { // 823B7258
        colliding = using_avoidance = anchor_colliding = wants_avoidance = false;
        continuous = true;
        bool turned = false;
        Try result = attempt();
        for (int i = 0; result == anchor_in_wall && i < 10; ++i) { result = attempt(); anchor_colliding = colliding = true; }
        if (result == skater) { // the player's rig always has an avoidance (+375)
            elevation = avoidance_elevation;
            heading = avoidance_heading;
            colliding = using_avoidance = true;
            result = attempt();
            continuous = false;
        }
        if (result == wall) {
            colliding = true;
            requested = length(sub(camera, anchor));
            snap();
        }
        if (result == skater) {
            using_avoidance = continuous = false;
            turned = true;
            for (int i = 0; result == skater && i < 36; ++i) { heading = wrap(heading + .17453294f); result = attempt(); }
        }
        if (result == skater || result == anchor_in_wall) camera = last_good;
        else last_good = camera;
        if (colliding && !turned) wants_avoidance = true;
    }
    void update(const CameraSettings& s) {
        resolve();
        if (colliding) { snap(); clear_time = 0.f; return; }
        if (distance.position > requested) snap(); // 823B7130
        else distance.update(kStep, requested, {0.f, 0.f, 7.f, 14.f, 14.f, s.distance_smoothing, s.distance_smoothing, false});
        clear_time += kStep;
    }
};

// 82624A48, 82624230, 82624658: when does a ball on this path meet something?
struct Path {
    V position{}, velocity{}, gravity{};
    float radius{}, horizon{};
    V at(float t) const { return add(add(position, scale(velocity, t)), scale(gravity, .5f * t * t)); }
    float contact(const V& hit, float time) const {
        constexpr float small = 9.99999975e-5f;
        if (small >= std::fabs(.5f * gravity[1])) {
            const float distance = length(sub(hit, position)), speed = length(velocity);
            return distance > small && speed > small ? distance / speed * kStep : 0.f;
        }
        for (float closest = kMax; horizon >= time; time += kStep) {
            const V d = sub(hit, at(time));
            if (closest >= dot(d, d)) closest = dot(d, d);
            else return time - kStep;
        }
        return horizon;
    }
    float collision(const research::CameraCollisionFn& line) const {
        const float square = gravity[1] < 0.f ? -8.f * radius / gravity[1] : 0.f;
        const float step = gravity[1] < 0.f ? (square == 0.f ? 0.f : std::sqrt(square)) : horizon;
        V start = at(0.f), end = at(step);
        for (float time = 0.f; horizon > time;) {
            const V d = sub(end, start);
            if (dot(d, d) > radius * radius) {
                if (Positioner::moving_far(d))
                    if (const auto hit = line(start, end, radius)) return contact(hit->position, time);
                start = end;
            }
            if (!(step > 0.f)) return -1.f;
            time += step;
            end = at(time + step);
        }
        return -1.f;
    }
};
struct PathWatch { // 823B7E78: one step asks, the next one has the answer
    float time = kMax, answer = -1.f;
    bool asked{}, in_air{}, asked_in_air{};
    void update(const Path& path, bool air, const research::CameraCollisionFn& line) {
        time = kMax;
        if (!asked) { answer = line ? path.collision(line) : -1.f; asked_in_air = air; }
        else { in_air = asked_in_air; if (answer >= 0.f) time = answer; }
        asked = !asked;
    }
};
struct Trail { // 823AC5A0: the last two places, a metre apart
    std::array<V, 2> places{};
    std::size_t index{};
    const V& oldest() const { return places[(index + 1) % 2]; }
    void update(const V& p) { const V d = sub(p, places[index]); if (dot(d, d) > 1.f) { index = (index + 1) % 2; places[index] = p; } }
};

// ---------------------------------------------------------------- shake
float shake_curve(const std::array<std::array<float, 4>, 4>& p, float input) { // 823BC980
    const auto bezier = [&](float t, int lane) { const float u = 1.f - t; return u * u * u * p[0][lane] + 3.f * u * u * t * p[1][lane] + 3.f * u * t * t * p[2][lane] + t * t * t * p[3][lane]; };
    const auto slope = [&](float t) { const float u = 1.f - t; return 3.f * (u * u * (p[1][0] - p[0][0]) + 2.f * u * t * (p[2][0] - p[1][0]) + t * t * (p[3][0] - p[2][0])); };
    float t = .5f;
    for (int i = 0; i < 9; ++i) {
        const float rest = input - bezier(t, 0), derivative = slope(t);
        if (!(std::fabs(rest) > .01f && std::fabs(derivative) > 1.1920929e-7f)) break;
        t += rest / derivative;
    }
    return bezier(t, 1);
}
struct Shake {
    std::vector<V> rotations, translations;
    V translation{};
    float time{}, impulse{}, weight = 1.f; // 823B0F08
    explicit Shake(const std::string& text) { // 823BD3B8: how many, then eight numbers each; the mean is taken out
        const char *at = text.data(), *end = at + text.size();
        const auto next = [&](auto& value) {
            while (at != end && (*at == ' ' || *at == '\t' || *at == '\r' || *at == '\n')) ++at;
            const auto r = std::from_chars(at, end, value);
            if (r.ec != std::errc{}) throw std::runtime_error("the camera shake file is damaged");
            at = r.ptr;
        };
        std::size_t count{};
        next(count);
        if (count == 0 || count > text.size() / 16) throw std::runtime_error("the camera shake file is damaged");
        rotations.resize(count);
        translations.resize(count);
        V r{}, t{};
        for (std::size_t n = 0; n < count; ++n) {
            float unused;
            for (float& v : rotations[n]) next(v);
            next(unused);
            for (float& v : translations[n]) next(v);
            next(unused);
            r = add(r, rotations[n]);
            t = add(t, translations[n]);
        }
        for (V& v : rotations) v = sub(v, scale(r, 1.f / static_cast<float>(count)));
        for (V& v : translations) v = sub(v, scale(t, 1.f / static_cast<float>(count)));
    }
    void land(const CameraSettings& s, const V& normal, const V& velocity) { // 823BCA30
        const float speed = length(velocity);
        if (1e-5f > speed) return;
        const float angle = std::acos(clamp(-dot(normal, velocity) / speed, -1.f, 1.f)) * .63661975f;
        const float hard = speed * (1.f - unit(angle));
        if (hard <= 0.f) return;
        const float part = unit((hard - s.impulse_minimum) / (s.impulse_maximum - s.impulse_minimum));
        impulse = std::max(impulse, part * part * s.impulse);
    }
    Basis apply(const CameraSettings& s, float speed, float distance, const Basis& basis, bool on) { // 823BCCA8
        weight = unit(weight + (on ? 5.f : -5.f) * kStep);
        const auto by_speed = [&](const auto& curve, float low, float high, float top) { return top != 0.f ? std::fma(shake_curve(curve, unit(speed / top)), high - low, low) : low; };
        const float amplitude = (impulse + by_speed(s.amplitude_curve, s.amplitude_minimum, s.amplitude_maximum, s.amplitude_speed)) * weight;
        float frequency = by_speed(s.frequency_curve, s.frequency_minimum, s.frequency_maximum, s.frequency_speed);
        if (impulse > 0.f) frequency = s.impulse_frequency;
        time += s.shake_rate * frequency * kStep;
        const float whole = std::trunc(time), t = time - whole;
        const std::size_t a = static_cast<std::size_t>(whole) % rotations.size(), b = (a + 1) % rotations.size();
        const float near = unit((3.4f - distance) * 1.6666663f);
        const auto sample = [&](const std::vector<V>& v, float size) { return scale(add(scale(v[a], 1.f - t), scale(v[b], t)), size * amplitude * near); };
        const V angles = sample(rotations, s.shake_rotation);
        translation = transform(basis, sample(translations, s.shake_translation));
        impulse *= 1.f - s.impulse_decay;
        if (impulse < .005f) impulse = 0.f;
        return basis * basis_of(angles[0], angles[1], angles[2] * s.shake_roll);
    }
};

// ---------------------------------------------------------------- rig
enum SubjectState { on_ground = 0, in_air = 1, on_grind = 2 };

struct Rig { // 823B94E8
    const CameraSettings& s;
    Basis subject;             // the board's frame
    V subject_position{};      // its anchor
    Basis framing;
    Q framing_rotation{0, 0, 0, 1};
    research::ScalarTracker heading, elevation, pan, tilt, stance;
    research::VectorTracker follow;
    Positioner positioner;
    PathWatch camera_path, subject_path;
    Trail trail;
    V velocity{}, velocity_change{}, angular_velocity{};
    float heading_wanted = wrap(kPi), base_heading = wrap(kPi), elevation_wanted{};
    float avoidance_heading{}, avoidance_elevation{}, avoidance{};
    float start_time = 2.f, avoidance_pause{};
    float height_from{}, height_to{}, height_duration{}, height_time{}, reference_height = 1000.f, launch_height = kMax;
    float heading_mirror = 1.f, framing_mirror = 1.f, push_time{}, pump_time{}, arm_length = 1.f;
    float direction_rest = 1.f, elevation_rest = 1.f, pan_smoothing{}, tilt_smoothing{}, roll{}, stance_wanted{};
    unsigned state{}, previous_state{}, avoidance_type = 1, compass_north{}; // the player's camera is made with type 1 (823AB594)
    bool avoid_elevation{}, pushing{}, snap_framing = true, follow_in_air{}, crouched{};

    explicit Rig(const CameraSettings& settings) : s(settings) { heading.target = heading.position = heading_wanted; }

    static void snap(research::ScalarTracker& t, float value) { t.target = t.position = value; t.velocity = t.acceleration = 0.f; }
    float speed() const { return length(horizontal(velocity)); }

    float arm_elevation(float shot, float distance, const CameraInput& in) const { // 823BB890
        const float e = arc_tangent(std::sin(shot) * distance - (s.height_offset + stance.position), std::cos(shot) * distance);
        return crouched && !in.airborne ? e + .15f : e;
    }
    void ask_elevation(float shot, const CameraInput& in) { // 823BB7F8
        elevation_wanted = wrap(arm_elevation(shot, arm_length, in));
        avoid_elevation |= positioner.using_avoidance;
        if (avoid_elevation) elevation_wanted = turn(elevation_wanted, avoidance_elevation, avoidance);
    }
    void ask_heading(float shot) { base_heading = wrap(shot); heading_wanted = turn(avoidance_heading, base_heading, 1.f - avoidance); } // 823BBA90
    void place(const Basis& frame, const V& position, const CameraInput& in) { // 823B9270
        subject = frame;
        subject_position = in.wiping_out ? position : along(position, in.root_y, s.height_offset + stance.position);
    }
    void teleport() { // 823B9358
        avoid_elevation = false;
        snap(heading, heading_wanted);
        snap(elevation, elevation_wanted);
        follow.target = follow.position = subject_position;
        follow.velocity = follow.acceleration = {};
        reference_height = subject_position[1];
        positioner.anchor = subject_position;
        positioner.snap();
        start_time = .1f;
        avoidance_pause = 2.f;
        height_duration = 0.f;
        snap_framing = true;
    }

    V path_velocity() const { // 823BBB08
        V v = velocity;
        if (height_time < height_duration) v[1] = (height_to - height_from) / height_duration;
        return v;
    }
    void avoid(const CameraInput& in) { // 823BB0C8
        if (compass_north == 2 || avoidance_pause > 0.f) { avoidance = 0.f; return; }
        if (avoidance_type == 1) {
            const V d = sub(trail.oldest(), follow.position);
            const float l = length(d);
            if (!(l > 9.99999975e-5f)) return;
            const Angles a = angles_of(scale(d, 1.f / l));
            avoidance_heading = wrap(-a.yaw);
            avoidance_elevation = wrap(a.pitch);
        } else {
            const Angles a = angles_of(in.last_ground_up);
            avoidance_heading = wrap(-a.yaw);
            avoidance_elevation = wrap(a.pitch);
        }
        if (std::isnan(avoidance_elevation)) return;
        const bool air = state == in_air, falls = air && !(height_time < height_duration);
        const V fall = falls ? in.gravity : V{};
        camera_path.update({positioner.camera, path_velocity(), fall, kBallRadius, s.lookahead}, falls, positioner.line);
        const V start = air ? arm_end(subject_position, {}, avoidance_elevation, avoidance_heading, arm_length) : V{subject_position[0], positioner.camera[1], subject_position[2]};
        subject_path.update({start, path_velocity(), fall, .02f, s.lookahead}, falls, positioner.line);
        if (positioner.wants_avoidance) avoidance += .5f * kStep;
        else if (!air && (subject_path.in_air ? subject_path.time * .5f : subject_path.time) > camera_path.time) {
            const float wanted = unit(1.f - camera_path.time / s.lookahead);
            avoidance += (1.f - s.avoidance_smoothing) * (std::max(avoidance, wanted) - avoidance);
        } else if ((0.f > dot(horizontal(velocity), subject.z)) == in.riding_fakie ? speed() > .15f && start_time <= 0.f && !in.wiping_out : false) { // 823BB008
            avoid_elevation = false;
            avoidance -= kStep / s.avoidance_ease_out;
        }
        avoidance = unit(avoidance);
    }
    void follow_height() { // 823B9B90
        if (follow_in_air) height_duration = 0.f;
        const bool blending = !follow_in_air && height_time < height_duration;
        float target = reference_height;
        if (blending) target = lerp(height_from, height_to, height_time / height_duration);
        else {
            if (state != in_air) launch_height = reference_height;
            if (state != in_air || follow_in_air || !(reference_height > subject_position[1])) target = subject_position[1];
        }
        if (reference_height == kMax || blending) reference_height = target;
        else reference_height = std::fma(target - reference_height, state == on_grind ? .05f : .3f, reference_height);
        height_time += kStep;
    }
    float lag(const CameraInput& in) { // 823B9CF0, 823BA368, 823BA498
        push_time -= kStep;
        if (!in.pushing) pushing = false;
        else if (in.pushable_speed) pushing = true;
        if (pushing) push_time = s.push_duration;
        if (push_time <= 0.f) push_time = 0.f;
        const float push = unit(s.push_curve.evaluate(1.f - push_time / s.push_duration)) * s.push_smoothing;
        pump_time -= kStep;
        if (in.pumping_acceleration > s.pumping_minimum) pump_time = s.pump_duration;
        const float pump = unit(s.pump_curve.evaluate(1.f - pump_time / s.pump_duration)) * s.pump_smoothing;
        float value = (push - pump >= 0.f ? push : pump) * unit((3.f - length(sub(positioner.camera, subject_position))) * 2.f);
        if (moving(velocity)) value *= 1.f - unit(-dot(normalize(velocity), framing.z));
        return in.wiping_out ? 0.f : value;
    }
    void update(const CameraInput& in) {
        if (start_time > 0.f) start_time -= kStep;
        if (avoidance_pause > 0.f) avoidance_pause -= kStep;
        stance.update(kStep, stance_wanted, {0.f, 0.f, 8.f, 200.f, 200.f, .9f, .9f, false}); // 823BC5A8
        const unsigned now = in.airborne ? in_air : in.grinding ? on_grind : in.category == 100 ? on_ground : state; // 823BC300
        if (now != state) { previous_state = state; state = now; }
        avoid(in);
        follow_height();
        { // 823B98B0
            const float error = std::fabs(wrap(heading_wanted - heading.position)), full = 1.f - direction_rest, held = .8f - full >= 0.f ? full : .8f;
            const float smoothing = error >= .7853982f ? held : std::fma(held - full, error * 1.2732396f, full), fast = avoidance > 0.f ? 2.f : 1.f;
            if (start_time > 0.f) snap(heading, heading_wanted);
            heading.update_angle(kStep, heading_wanted, {s.heading.umbra, s.heading.penumbra, s.heading.speed, s.heading.accel_min * fast, s.heading.accel_max * fast, smoothing, smoothing, false});
        }
        if (start_time > 0.f) snap(elevation, elevation_wanted); // 823B9A98
        elevation.update_angle(kStep, elevation_wanted, {s.elevation.umbra, s.elevation.penumbra, s.elevation.speed, s.elevation.accel_min, s.elevation.accel_max, 1.f - elevation_rest, 1.f - elevation_rest, false});
        const float smoothing = lag(in);
        const V target{subject_position[0], reference_height, subject_position[2]};
        const V far = sub(target, follow.position);
        if (dot(far, far) > 10.f) teleport();
        else follow.update(kStep, target, {0.f, 0.f, s.subject_speed, s.subject_acceleration, s.subject_acceleration, smoothing, smoothing, false});
        trail.update(follow.position);
        { // 823B9638
            Positioner& p = positioner;
            p.requested = std::isnan(arm_length) ? 1.f : arm_length;
            p.heading = heading.position;
            p.elevation = elevation.position;
            p.avoidance_heading = avoidance_heading;
            p.avoidance_elevation = avoidance_elevation;
            p.anchor = follow.position;
            if (start_time > 0.f) p.snap();
            p.update(s);
            if (!p.continuous) {
                avoidance = 1.f;
                avoidance_heading = p.heading;
                avoidance_elevation = p.elevation;
                trail.places.fill(p.camera);
                ask_heading(p.heading);
                ask_elevation(p.elevation, in);
                snap(heading, heading_wanted);
                snap(elevation, elevation_wanted);
                snap_framing = true;
            }
        }
    }
    void frame() { // 823BA848
        const Angles a = angles_of(back_of(framing_rotation));
        const float wanted_tilt = wrap(-a.pitch), wanted_pan = wrap(a.yaw), error = std::fabs(wrap(wanted_pan - pan.position));
        const float near = error < s.pan_umbra ? 1.f : error < s.pan_penumbra ? 1.f - (error - s.pan_umbra) / (s.pan_penumbra - s.pan_umbra) : 0.f; // 823BA728
        const float rest = 1.f - s.pan_smoothing, minimum = 1.f - rest * rest;
        const auto cap = [](float v) { return v >= 1.f ? 1.f : .9f - v >= 0.f ? v : .9f; };
        const float pan_now = cap(pan_smoothing >= minimum ? (pan_smoothing - minimum) * s.pan_curve.evaluate(near) + minimum : pan_smoothing);
        tilt_smoothing = cap(tilt_smoothing);
        if (snap_framing || start_time > 0.f) { snap(tilt, wanted_tilt); snap(pan, wanted_pan); snap_framing = false; }
        const auto limits = [](const research::AngleSettings& t, float v) {
            return research::TrackerLimits{t.umbra, t.penumbra, kMax, t.accel_min, t.accel_max, v < 1.f ? (t.smoothing_min - v >= 0.f ? v : t.smoothing_min) : 1.f, v < 1.f ? v : 1.f, false};
        };
        tilt.update_angle(kStep, wanted_tilt, limits(s.tilt, tilt_smoothing));
        pan.update_angle(kStep, wanted_pan, limits(s.pan, pan_now));
        const Basis b = basis_of(tilt.position, pan.position, 0.f);
        framing = roll_about(b, b.z, roll * framing_mirror);
    }
};

// ---------------------------------------------------------------- the graph's words
struct Number final : graph::ConditionNode {
    graph::NumericCondition test;
    std::function<float()> value;
    Number(const graph::Attributes& a, std::function<float()> v) : test(graph::parse_numeric_condition(a)), value(std::move(v)) {}
    std::uint32_t activation(const graph::Frame&) override { return test.matches(value()) ? 1u : 0u; }
};
struct Flag final : graph::ConditionNode {
    std::function<bool()> value;
    explicit Flag(std::function<bool()> v) : value(std::move(v)) {}
    std::uint32_t activation(const graph::Frame&) override { return value() ? 1u : 0u; }
};
struct OnEntry final : graph::BehaviourNode {
    std::function<void()> act;
    explicit OnEntry(std::function<void()> a) : act(std::move(a)) {}
    void allocate(std::uint32_t, const graph::Frame&) override {}
    void begin(const graph::Context&, const graph::Frame&) override { if (act) act(); }
    void update(const graph::Context&, const graph::Frame&) override {}
    void end(const graph::Context&, const graph::Frame&) override {}
    void release(std::uint32_t) override {}
};
float number(std::string_view text, const std::string& what) {
    float value{};
    const auto r = std::from_chars(text.data(), text.data() + text.size(), value);
    if (r.ec != std::errc{} || r.ptr != text.data() + text.size() || !std::isfinite(value)) throw std::runtime_error("the camera value " + what + " is damaged");
    return value;
}
} // namespace

// ---------------------------------------------------------------- the player's own files
CameraSettings CameraSettings::load(const anim::StockCollections& own) {
    CameraSettings s;
    const auto tracker = [&](const char* record) {
        const auto angle = [&](const char* field) { return own.real("camera_tracker", record, field) * kDegree; };
        return research::AngleSettings{angle("SpeedClamp"), angle("AccelerationClampMin"), angle("AccelerationClampMax"), angle("DeltaUmbra"), angle("DeltaPenumbra")};
    };
    s.heading = tracker("heading"); s.elevation = tracker("elevation"); s.pan = tracker("pan"); s.tilt = tracker("tilt");
    s.pan.smoothing_min = own.real("camera_tracker", "pan", "SmoothingMin");
    s.tilt.smoothing_min = own.real("camera_tracker", "tilt", "SmoothingMin");
    const auto curve = [](const auto& words) {
        research::CameraPointGraph8 c;
        for (int i = 0; i < 8; ++i) { c.x[i] = std::bit_cast<float>(words[i]); c.y[i] = std::bit_cast<float>(words[8 + i]); }
        return c;
    };
    s.push_curve = curve(own.words<16>("camera_lag_profile", "push", "Curve"));
    s.pump_curve = curve(own.words<16>("camera_lag_profile", "pump", "Curve"));
    s.push_duration = own.real("camera_lag_profile", "push", "Duration");
    s.push_smoothing = own.real("camera_lag_profile", "push", "MaxSmoothing");
    s.pump_duration = own.real("camera_lag_profile", "pump", "Duration");
    s.pump_smoothing = own.real("camera_lag_profile", "pump", "MaxSmoothing");
    // Skate 1's field names are lost where a hash stands; the words behind them are retail's own (camera_attribs 823AB4B0's names in the source).
    const auto camera = [&](const char* record, const char* field) { return own.real("camera", record, field); };
    s.heading_response = camera("dynamics", "HeadingChangeResponseSpeed");
    s.turning_deadzone = camera("dynamics", "TurningCentredDeadzone");
    s.pumping_minimum = camera("dynamics", "0x3682afd42fe0135b"); // PumpingMinAcceleration
    s.lookahead = camera("dynamics", "0xa749eae6f51e9511");
    s.avoidance_smoothing = camera("dynamics", "0x4a8eb4e3cd260a0d");
    s.avoidance_ease_out = camera("dynamics", "0x943f9af441a88160");
    s.roll_speed = camera("dynamics", "0x26af0d719cff8835"); // DutchInterpolationSpeed
    const char* rotation = "rotation";
    s.pan_umbra = camera(rotation, "PanUmbra") * kDegree;
    s.pan_penumbra = camera(rotation, "0xcdb45c977efcc438") * kDegree;
    s.pan_smoothing = camera(rotation, "0x1da680a57a74bafc");
    s.pan_curve = curve(own.words<16>("camera", rotation, "0x05ff4899ad4d3183"));
    s.height_offset = camera("0xef79fff962a2cda7", "0x4134394f31c76c90"); // RigYOffset
    s.subject_speed = camera("0xe17cee78ad9de326", "0xb3ebcaf432a15de4");
    s.subject_acceleration = camera("0xe17cee78ad9de326", "0x129d0bc13116c429");
    const auto compass = [&](const char* field) { return own.real("camera_compass", "default", field); };
    s.lineup_time = compass("TimeBeforeAutoLineup");
    s.lineup_speed = compass("0x031702b4e9a09315");
    s.zone_minimum_speed = compass("0x67f270a05deab1b1");
    s.zone_maximum_speed = compass("0x487ee1906fb195c5");
    s.zone_size = compass("0xb47c48a8496f1a54");
    s.zone_smoothing = compass("0x6bcaa247091cc811");
    s.distance_smoothing = own.real("camera_positioner", "default", "DistanceSmoothing");
    const auto shake = [&](const char* field) { return own.real("camera_shake", "default", field); };
    const auto points = [&](const char* field) {
        const auto words = own.words<16>("camera_shake", "default", field);
        std::array<std::array<float, 4>, 4> p{};
        for (int i = 0; i < 16; ++i) p[i / 4][i % 4] = std::bit_cast<float>(words[i]);
        return p;
    };
    s.amplitude_curve = points("0xf7bc07269cddcf07");
    s.frequency_curve = points("0x3939dc2ee541400a");
    s.grind_shake = shake("GrindMagnitude"); s.impulse = shake("OneShotMagnitude");
    s.impulse_minimum = shake("0x978f0d37de3b5fa6"); s.impulse_maximum = shake("0x83e9879bb1d14f15");
    s.impulse_frequency = shake("0xadb970574de44304"); s.impulse_decay = shake("0x3fc3d96a5da3bd3c");
    s.amplitude_minimum = shake("0x825d702aa9d52d5f"); s.amplitude_maximum = shake("0xbf2d739db24f91b1"); s.amplitude_speed = shake("0x4351d91ed80cfbb7");
    s.frequency_minimum = shake("0x41c27f616a273e01"); s.frequency_maximum = shake("0x2b708973aa83bc69"); s.frequency_speed = shake("0x442eb99ca7f69a0d");
    s.shake_rate = shake("0x44d3974e35e7748a"); s.shake_translation = shake("0x198fedd36ae88f5f");
    s.shake_rotation = shake("0x9ddf8873b3d512db"); s.shake_roll = shake("0xf09ebf4c6e2ff83a");
    s.deck_length = own.real("physicsdeck", "default", "DeckMidLength"); s.deck_width = own.real("physicsdeck", "default", "DeckWidth");
    return s;
}

CameraFiles CameraFiles::read() {
    const auto file = [](const char* archive, const char* name) {
        const auto bytes = skate1_archive(archive)(name);
        if (!bytes) throw std::runtime_error(std::string("Your copy of Skate 1 is damaged or incomplete (no ") + name + ").");
        return std::string(bytes->begin(), bytes->end());
    };
    return {file("miscload.big", "data/script/camera/Default_cameragraph.xml"), file("miscload.big", "data/script/camera/Default_definitions.lua"), file("miscgame.big", "data/camera/1.shk")};
}

// One shot a line: Shot{ name = "BL_Chase", ShotType = 1, ... }. Every line names every value, so the script's own defaults never count.
CameraShots read_camera_shots(std::string_view text) {
    CameraShots shots;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        line.remove_prefix(std::min(line.find_first_not_of(" \t"), line.size()));
        if (!line.starts_with("Shot{")) continue;
        line.remove_prefix(5);
        std::map<std::string, std::string, std::less<>> values;
        while (true) {
            line.remove_prefix(std::min(line.find_first_not_of(" \t,\r"), line.size()));
            const std::size_t equal = line.find('=');
            if (line.empty() || line.front() == '}' || equal == line.npos) break;
            std::string key(line.substr(0, equal));
            key.erase(key.find_last_not_of(" \t") + 1);
            line.remove_prefix(equal + 1);
            line.remove_prefix(std::min(line.find_first_not_of(" \t"), line.size()));
            const bool quoted = line.starts_with('"');
            if (quoted) line.remove_prefix(1);
            const std::size_t stop = std::min(line.find_first_of(quoted ? "\"" : " \t,}\r"), line.size());
            values[std::move(key)] = std::string(line.substr(0, stop));
            line.remove_prefix(std::min(stop + (quoted ? 1 : 0), line.size()));
        }
        CameraShotDefinition d;
        d.name = values["name"];
        const auto word = [&](const std::string& key) -> const std::string& {
            const auto v = values.find(key);
            if (v == values.end()) throw std::runtime_error("the camera shot " + d.name + " has no " + key);
            return v->second;
        };
        const auto real = [&](const std::string& key) { return number(word(key), d.name + "." + key); };
        const auto count = [&](const std::string& key) { return static_cast<unsigned>(real(key)); };
        const auto flag = [&](const std::string& key) { return word(key) == "true"; };
        d.type = count("ShotType"); d.transition_time = real("TransitionTime");
        d.blend_type = count("BlendType"); d.blend_value = real("BlendValue"); d.blend_smoothing = real("BlendSmoothing");
        for (int i = 0; i < 5; ++i) {
            d.children[i] = values["BlendShot" + std::to_string(i + 1)];
            d.points[i] = real("BlendPoint" + std::to_string(i + 1));
        }
        CameraShotValues& v = d.values;
        v.arm_length = real("ArmLength"); v.lens_length = real("LensLength");
        v.smoothing = {real("DirectionSmoothing"), real("ElevationSmoothing"), real("PanSmoothing"), real("TiltSmoothing")};
        for (int i = 0; i < 7; ++i) v.weights[i] = real(kWeightNames[i]);
        v.heading = real("Heading"); v.elevation = real("Elevation"); v.dutch = real("FixedDutch"); v.framing_x = real("FramingX"); v.framing_y = real("FramingY");
        v.follow_in_air = flag("FollowSubjectInAir"); v.mirror_for_stance = flag("MirrorForStance"); v.snap = flag("SnapToReferencePoint"); v.use_previous = flag("UsePreviousShot");
        v.collision = count("Collision"); v.anchor = count("Anchor"); v.compass_north = count("CompassNorth");
        shots.insert_or_assign(d.name, std::move(d));
    }
    if (shots.empty()) throw std::runtime_error("the camera file names no shot");
    return shots;
}

// ---------------------------------------------------------------- the controller
struct Camera::Impl {
    const CameraSettings settings;
    const CameraFiles files;
    const CameraShots shots;
    Compass compass;
    Rig rig{settings};
    Shake shake;
    CameraInput in;

    // ShotManager
    std::unique_ptr<Shot> current;
    CameraShotValues from, interpolated;
    float shot_time{}, shot_duration = -1.f, next_duration = -1.f;

    // GameCameraController
    research::ScalarTracker heading_mirror, framing_mirror;
    enum Anchor { skateboard, hips, air, grind, world };
    struct AnchorPoint { V position{}, velocity{}; };
    std::array<AnchorPoint, 5> anchors;
    V grind_anchor{};
    unsigned anchor = skateboard, previous_anchor = skateboard;
    float anchor_time{};
    V anchor_position{}, anchor_from{}, anchor_velocity{}, velocity_from{}; // 19024, 19040, 19056, 19072
    V launch_normal{0, 1, 0}, previous_velocity{}, takeoff{};
    float teleport_time = 5.f, since_trajectory = FLT_MAX, centred_time{}; // 823B1AD0
    float maximum_height{}, apex_time{}, landing_height{}, height_ratio{}, takeoff_distance{};
    float launch_incline{}, landing_incline{}, incline{}, frontside{}, incline_heading{}, previous_heading{};
    bool mirrored{}, was_on_ground{}, in_trajectory{}, reentry{}, landed_since_teleport{}, just_teleported{};
    unsigned ticks{};
    // PhysOutConditioner_GameCam: the grind target without the jumps from one edge to the next (82650E50)
    V grind_target{}, grind_previous{}, grind_error{}, grind_middle{};
    unsigned grind_type{};
    bool was_grinding{}, ledge_left{}, ledge_right{};
    float dutch{};

    research::CameraView view;
    std::array<CamVec, 3> basis{};
    float fov{};
    graph::LoadedGraph loaded;
    std::unique_ptr<graph::RegisteredGraph> chooser;

    Impl(const CameraSettings& s, const CameraFiles& f)
        : settings(s), files(f), shots(read_camera_shots(files.shots)), shake(files.shake),
          loaded(graph::load_graph(graph::graph_from_xml("Default_cameragraph.xml", [&](const std::string& name) -> std::optional<std::string> {
              return name == "Default_cameragraph.xml" ? std::optional(files.graph) : std::nullopt; }), "Skate 1's camera graph")) {
        heading_mirror.target = heading_mirror.position = framing_mirror.target = framing_mirror.position = 1.f;
        rig.positioner.touches = [this](const V& at) { return in_player(in, at, settings.deck_length, settings.deck_width); };
        graph::OperationRegistry words;
        const auto number = [&](const char* name, std::function<float()> value) {
            words.register_condition(name, [value](const graph::OperationDefinition& d) { return std::make_unique<Number>(d.attributes, value); });
        };
        const auto flag = [&](const char* name, std::function<bool()> value) {
            words.register_condition(name, [value](const graph::OperationDefinition&) { return std::make_unique<Flag>(value); });
        };
        constexpr float degrees = 57.29578f;
        number("PredictedAirTime", [this] { return in.trajectory ? in.total_time : 0.f; });
        number("PredictedMaxHeight", [this] { return maximum_height; });
        number("PredictedLandingHeight", [this] { return landing_height; });
        number("PredictedHeightDistanceRatio", [this] { return height_ratio; });
        number("HeightRelativeToTakeoff", [this] { return in.airborne ? in.deck[1] - ((rig.reference_height - rig.launch_height) + takeoff[1]) : 0.f; });
        number("LaunchInclineAngle", [this] { return launch_incline * degrees; });
        number("LandingInclineAngle", [this] { return landing_incline * degrees; });
        number("PreviousHeading", [this] { return previous_heading * degrees; });
        number("TurningCentredTime", [this] { return centred_time; });
        number("CameraSubjectSpeed", [this] { return subject_speed(); });
        flag("IsWipingOut", [this] { return in.wiping_out; });
        flag("IsReentry", [this] { return reentry; });
        flag("SkaterIsGrinding", [this] { return rig.state == on_grind; });
        flag("SkaterWasGrinding", [this] { return rig.previous_state == on_grind; });
        flag("IsPlayerSkateboardOnGround", [this] { return rig.state == on_ground; });
        flag("IsGrindLedgeLeft", [this] { return ledge_left; });
        flag("IsGrindLedgeRight", [this] { return ledge_right; });
        flag("IsInManual", [this] { return in.manual && !in.kickturning; }); // 823AEE48
        flag("IsPreparingToJump", [this] { return in.preparing_to_jump; });
        flag("SkaterIsOnRoad", [this] { return in.on_road; });
        flag("SkaterIsBeingChased", [] { return false; }); // a challenge's NPC; CE plays none of Skate 1's
        flag("IsInVolume", [] { return false; });          // shortcut: CE's map has none of the camera volumes, when the world hands them out
        words.register_behaviour("SlowMotionController", [](const graph::OperationDefinition&) { return std::make_unique<OnEntry>(nullptr); }); // CE has no slow motion
        words.register_behaviour("CameraChooseShot", [this](const graph::OperationDefinition& d) {
            std::vector<const CameraShotDefinition*> choices;
            for (int i = 1;; ++i) {
                const auto name = d.attributes.text("shot" + std::to_string(i));
                if (!name) break;
                if (const auto shot = shots.find(*name); shot != shots.end()) choices.push_back(&shot->second); // the graph names one the file has not
            }
            const auto out = d.attributes.text("transitionOut");
            const float duration = out ? skate1::number(*out, "transitionOut") : -1.f;
            return std::make_unique<OnEntry>([this, choices, duration] { choose(choices, duration); });
        });
        chooser = std::make_unique<graph::RegisteredGraph>(loaded, words);
    }

    float subject_speed() const { // 823BB008
        const float v = rig.speed();
        return (0.f > dot(horizontal(rig.velocity), rig.subject.z)) == in.riding_fakie ? v : -v;
    }
    bool grounded() const { return rig.state == on_grind || (!in.starting_to_jump && !in.airborne && !((in.trajectory ? in.collision_time : 0.f) > .4f)); } // 823B3900

    // ---- shots
    void orient(CameraShotValues& v) const { // 823B4E08, 823B4F78
        const float north = v.compass_north == 0 ? compass.velocity : v.compass_north == 1 ? compass.incline : 0.f;
        const float h = wrap(v.heading);
        v.world_heading = wrap(turn(h, wrap(-h), (1.f - rig.heading_mirror) * .5f) + north);
        v.arm = quaternion_of(basis_of(v.elevation, v.world_heading, 0.f));
    }
    float turning(bool input_first) const { // 823B4C68, 823B4AA0
        const float stick = std::fabs(in.input_kickturn) > std::fabs(in.input_turn) ? in.input_kickturn : in.input_turn;
        const float first = input_first ? stick : in.animation_turn, second = input_first ? in.animation_turn : stick;
        const auto sign = [](float v) { return v > 0.f ? 1 : v >= 0.f ? 0 : -1; };
        const float v = sign(first) == sign(second) && std::fabs(first) >= std::fabs(second) ? first : second;
        return mirrored != in.riding_fakie ? -v : v;
    }
    float blend_input(const CameraShotDefinition& d, float dt) const { // 823C0750
        constexpr float degrees = 57.29578f;
        switch (d.blend_type) {
        case 0: return d.blend_value;
        case 1: return std::fabs(subject_speed());
        case 2: return dot(rig.velocity_change, rig.subject.z);
        case 3: return -rig.angular_velocity[1] * rig.heading_mirror;
        case 4: return maximum_height;
        case 5: // 823B2418
            if (grounded()) return 1.f;
            return !(maximum_height > 0.f) ? 0.f : unit(in.total_time <= 0.f ? 1.f : (in.total_time - in.collision_time) / in.total_time);
        case 6: return incline * degrees;
        case 7: return current ? from.arm_length : 1.f;
        case 8: { // 823B24E8
            if (grounded()) return was_on_ground ? 0.f : 1.f;
            const float total = in.trajectory ? in.total_time : 0.f, twice = apex_time * 2.f;
            if (!(maximum_height > 0.f) || !(total >= apex_time)) return 0.f;
            return in.air_time > twice ? clamp((in.air_time - twice) / (total - twice) + 1.f, 1.f, 2.f) : in.air_time / twice;
        }
        case 9: return std::fabs(incline) * degrees;
        case 10: return landing_incline * degrees;
        case 11: return mirrored ? -in.animation_turn : in.animation_turn;
        case 12: return turning(false);
        case 13: return turning(true);
        case 14: return dt == 0.f ? 0.f : kMax;
        case 15: return frontside;
        case 16: return in.trajectory ? in.total_time : 0.f;
        default: return .5f;
        }
    }
    void update(Shot& shot, float dt) const { // 823C00F8
        orient(shot.values);
        const CameraShotDefinition& d = *shot.definition;
        if (d.type != 1) return;
        std::size_t count = 0;
        while (count < 5 && shot.children[count]) ++count;
        const float raw = blend_input(d, dt), rest = 1.f - d.blend_smoothing; // 823C0608
        shot.amount = clamp((raw - shot.amount) * (rest * rest) + shot.amount, d.points[0], d.points[count ? count - 1 : 0]);
        if (count == 0) return;
        std::size_t to = 0; // 823C0478
        while (to < count && d.points[to] <= shot.amount) ++to;
        std::size_t left = to ? to - 1 : 0;
        float t = 1.f;
        if (to == count) { --to; left = to ? to - 1 : 0; }
        else if (to) t = (shot.amount - d.points[left]) / (d.points[to] - d.points[left]);
        Shot &a = *shot.children[left], &b = *shot.children[to]; // 823C0250
        update(a, dt);
        update(b, dt);
        mix(shot.values, a.values, b.values, t);
        shot.values.follow_in_air |= a.values.follow_in_air || b.values.follow_in_air;
        shot.values.mirror_for_stance |= a.values.mirror_for_stance || b.values.mirror_for_stance;
        shot.values.snap |= a.values.snap || b.values.snap;
        shot.values.use_previous |= a.values.use_previous || b.values.use_previous;
        if (b.values.snap) shot.values.weights = b.values.weights; // 823C0DF0
    }
    static float at_least_a_moment(float duration) { return duration == 0.f ? .001f : duration; }
    float transition() const { return shot_duration > 0.f ? sine_blend(shot_time / shot_duration) : 1.f; }
    bool update_shots(float dt) { // 823C1588, 823C0C38
        if (!current) return false;
        const float t = sine_blend(shot_time / shot_duration);
        shot_time += dt;
        update(*current, dt);
        const CameraShotValues& to = current->values;
        mix(interpolated, from, to, t);
        interpolated.heading = from.heading;
        if (to.smoothing[3] > .999f) interpolated.smoothing[3] = to.smoothing[3];
        interpolated.follow_in_air = to.follow_in_air; interpolated.mirror_for_stance = to.mirror_for_stance;
        interpolated.snap = to.snap; interpolated.use_previous = to.use_previous;
        if (to.snap) interpolated.weights = to.weights;
        return shot_time < shot_duration;
    }
    float score(const CameraShotDefinition& d) const { // 823B4808, 823BBD18
        Shot shot(d, shots, current ? current->values : interpolated);
        update(shot, 0.f);
        const CameraShotValues& v = shot.values;
        const float heading = mirrored && v.mirror_for_stance ? wrap(-v.heading) : wrap(v.heading);
        const float north = v.compass_north == 0 ? compass.velocity : v.compass_north == 1 ? compass.incline : 0.f;
        const auto place = [&](float e, float h, float distance) { return arm_end(rig.subject_position, {}, e, h, distance); }; // 823BA690
        V way = normalize(sub(place(0.f, wrap(north + kPi), 10.f), place(0.f, north, 10.f)));
        if (0.f > dot(way, rig.velocity)) way = scale(way, -1.f);
        const V camera = place(wrap(rig.arm_elevation(wrap(v.elevation), v.arm_length, in)), wrap(heading + north), v.arm_length);
        const V next = along(camera, way, length(rig.velocity));
        float result = std::min(1000.f, length(sub(camera, rig.positioner.camera)));
        const auto sign = [](float a) { return a > 0.f ? 1 : a >= 0.f ? 0 : -1; };
        if (sign(heading) != sign(wrap(rig.heading.position - north))) result += 1000.f;
        const auto& line = rig.positioner.line;
        if (line && line(rig.positioner.camera, camera, .1f)) result += 10000.f;
        if (line && Positioner::moving_far(sub(camera, next)))
            if (const auto hit = line(camera, next, .1f)) result += 10000.f * unit((100.f - length(sub(hit->position, camera))) * 100.f);
        return result;
    }
    void choose(const std::vector<const CameraShotDefinition*>& choices, float duration) { // 823C14A0
        const CameraShotDefinition* best = nullptr;
        float lowest = kMax;
        for (const auto* choice : choices) {
            const float value = choices.size() == 1 ? 0.f : score(*choice);
            if (value < lowest) { lowest = value; best = choice; }
        }
        if (!best) return;
        if (!current || current->definition != best) cut_to(*best);
        if (duration > 0.f) next_duration = duration;
    }
    void cut_to(const CameraShotDefinition& d) { // 823C1230
        bool instant = teleport_time > 0.f;
        if (current) {
            from = interpolated;
            const float h = wrap(rig.heading.position - wrap(compass.incline + wrap(kPi))); // 823B5498
            previous_heading = mirrored ? wrap(-h) : h;
        } else {
            from = d.values;
            instant = true;
        }
        current = std::make_unique<Shot>(d, shots, interpolated);
        shot_time = instant ? at_least_a_moment(d.transition_time) : 0.f;
        shot_duration = next_duration >= 0.f ? next_duration : at_least_a_moment(d.transition_time);
        next_duration = -1.f;
        update_shots(0.f);
    }

    // ---- what the subject does
    void condition() { // 82650E50, 826551A0, 823B5970
        if (in.grinding) {
            const bool pop = was_grinding && (in.grind_type != grind_type || in.grind_middle != grind_middle);
            if (!was_grinding) { grind_error = {}; grind_target = grind_previous = in.grind_position; }
            if (pop) grind_error = sub(add(grind_target, sub(grind_target, grind_previous)), in.grind_position);
            grind_error = scale(grind_error, .95f);
            grind_previous = grind_target;
            grind_target = add(in.grind_position, grind_error);
            grind_type = in.grind_type;
            grind_middle = in.grind_middle;
        }
        if (in.grinding && !was_grinding) { // the side is decided as the grind begins, and kept until the next one
            if (!in.ledge) ledge_left = ledge_right = false;
            else if (!(.09f > dot(in.velocity, in.velocity))) {
                const V way = -1.f > dot(in.grind_direction, in.velocity) ? scale(in.grind_direction, -1.f) : in.grind_direction;
                ledge_left = cross(way, in.ledge_high)[1] > 0.f;
                ledge_right = !ledge_left;
            }
        }
        was_grinding = in.grinding;
    }
    void point_compass(float dt) { // 823B3560
        since_trajectory = in.trajectory ? 0.f : since_trajectory + kStep;
        CompassInput c;
        c.launch_normal = launch_normal;
        c.landing_normal = in.trajectory ? in.landing_normal : launch_normal;
        c.forward = in.wiping_out ? normalize(in.hips_look) : in.deck_z;
        c.position = in.wiping_out ? in.hips : in.deck;
        c.grind_direction = in.grind_direction;
        c.heading = in.grinding ? in.grind_direction : in.trajectory ? in.air_heading : normalize(in.velocity);
        if (in.trajectory) { c.start = in.start; c.landing = in.landing; c.fraction = unit(in.air_time / (in.air_time + in.collision_time)); }
        c.trajectory = in.trajectory;
        c.hold = in.state == 103 || since_trajectory < .3f;
        c.teleported = teleport_time > 0.f;
        c.wiping_out = in.wiping_out;
        c.grinding = in.grinding;
        compass.update(c, settings, dt);
    }
    bool flight_blocked(const V& from_place, float radius) const { // 823B5538, 823B5618
        return rig.positioner.line && rig.positioner.line(from_place, add(sub(from_place, in.deck), in.landing), radius);
    }
    static float slope_in(const V& normal, const V& z) { // 823B3AC0, 8239F7A8: the normal's lean along the way the board points
        const V flat = moving(z) ? normalize(z) : V{0, 0, 1};
        return -std::asin(clamp(dot(normal, flat), -1.f, 1.f));
    }
    void predict() { // 823B1C60
        landing_height = in.landing[1] - in.last_ground[1];
        maximum_height = in.apex[1] - in.start[1];
        apex_time = in.apex_time;
        takeoff = in.start;
        height_ratio = takeoff_distance == 0.f ? 0.f : maximum_height / takeoff_distance;
        launch_incline = wrap(std::acos(clamp(in.last_ground_up[1], -1.f, 1.f)));
        reentry = false;
        if (grounded() || !in.trajectory) in_trajectory = false;
        else {
            if (!in_trajectory) takeoff_distance = length(sub(rig.positioner.camera, in.deck));
            in_trajectory = true;
            landing_incline = wrap(std::acos(clamp(in.landing_normal[1], -1.f, 1.f)));
            reentry = launch_incline > 1.2217305f && landing_incline > .5235988f;
        }
        rig.follow_in_air = interpolated.follow_in_air;
        const bool ground = grounded();
        if (ground) {
            if (!was_on_ground && !rig.positioner.colliding) { shake.land(settings, in.landing_normal, previous_velocity); landing_height = 0.f; }
        } else if (rig.height_time >= rig.height_duration && in.trajectory && landing_height > -3.f) {
            if (!landed_since_teleport || rig.previous_state == on_grind || flight_blocked(rig.positioner.camera, kBallRadius) || flight_blocked(rig.follow.position, kBallRadius * 3.f)) rig.follow_in_air = true;
            else if (rig.launch_height != kMax && rig.reference_height != kMax) {
                rig.height_from = rig.reference_height;
                rig.height_to = rig.launch_height + landing_height;
                rig.height_duration = in.collision_time;
                rig.height_time = 0.f;
            }
        }
        was_on_ground = ground;
        previous_velocity = rig.velocity;
    }
    void measure_slope() { // 823B3C68
        launch_normal = in.ground_up;
        if (in.last_ground_up[1] > .99999f) { incline = frontside = incline_heading = 0.f; return; }
        incline = slope_in(in.last_ground_up, horizontal(in.deck_z));
        incline_heading = wrap(angles_of(in.ground_up).yaw);
        if (!grounded()) return;
        const V up = in.last_ground_up, way = moving(anchor_velocity) ? normalize(anchor_velocity) : V{0, 1, 0};
        const V z = normalize(sub({0, 1, 0}, scale(up, up[1]))), x = cross(up, z); // 823B3BD8
        frontside = wrap(arc_tangent(dot(way, x), dot(way, z)));
        frontside_size = std::fabs(frontside);
        if (mirrored) frontside = wrap(-frontside);
    }
    float frontside_size{};

    // ---- where the camera hangs
    void hang() { // 823B3330, 823B4388
        const unsigned kind = current->values.anchor; // the shot's own, not the blended one
        const unsigned now = kind == 1 ? hips : kind == 2 ? world : rig.state == on_grind ? grind : in.trajectory ? air : skateboard;
        if (kind < 3 && now != anchor) { previous_anchor = anchor; anchor = now; anchor_time = 0.f; anchor_from = anchor_position; velocity_from = anchor_velocity; } // 823B47C0
        const float crouch = in.com_to_deck - .9f;
        rig.crouched = crouch <= -.25f;
        if (!in.wiping_out && !in.trajectory) rig.stance_wanted = rig.crouched ? crouch : 0.f;
        const auto set = [&](unsigned i, const V& p) { // 823AC138
            anchors[i].velocity = in.teleported ? V{} : scale(sub(p, anchors[i].position), 1.f / kStep);
            anchors[i].position = p;
        };
        set(skateboard, along(in.deck, in.up, .5f));
        set(hips, along(compass.position, {0, 1, 0}, .2f));
        set(air, along(in.com, in.root_y, -.33f));
        if (in.teleported) grind_anchor = along(in.deck, in.up, .5f); // 823AC350
        else if (in.grinding) grind_anchor = along(grind_target, in.up, .5f);
        else grind_anchor = along(grind_anchor, in.velocity, kStep);
        set(grind, grind_anchor);
        set(world, {});
        static constexpr float times[5][5] = {{0, 0, .5f, .5f, 0}, {.1f, 0, .5f, .5f, 0}, {.5f, 0, 0, .5f, 0}, {.5f, 0, .5f, 0, 0}, {0, 0, 0, 0, 0}};
        const float duration = times[previous_anchor][anchor];
        const AnchorPoint& a = anchors[anchor];
        float weight = 1.f;
        if (in.teleported || teleport_time > 0.f) { anchor_time = kMax; anchor_from = a.position; }
        else weight = sine_blend(anchor_time / duration);
        if (rig.positioner.anchor_colliding) { anchor_time = duration; weight = 1.f; }
        if (!in.teleported && anchor != hips) {
            V way = add(velocity_from, scale(sub(a.velocity, velocity_from), weight));
            way[1] = a.velocity[1];
            anchor_from = along(anchor_from, way, kStep);
        }
        const V before = anchor_position;
        anchor_position = add(anchor_from, scale(sub(a.position, anchor_from), weight));
        if (!in.teleported) anchor_velocity = scale(sub(anchor_position, before), 59.999996f);
        anchor_time += kStep;
        rig.velocity_change = sub(anchor_velocity, rig.velocity);
        rig.velocity = anchor_velocity;
        rig.angular_velocity = kind == 0 ? in.angular_velocity : V{};
        rig.place({in.deck_x, in.deck_y, in.deck_z}, anchor_position, in);
    }
    // ---- what it looks at
    Q aim(const CameraShotValues& shot, const V& fallback) const { // 823B0A08, 823B0730
        V board = in.deck;
        if (!in.trajectory) board[1] = in.last_ground[1] - board[1] >= 0.f ? board[1] : in.last_ground[1];
        const std::array<V, 7> places{in.head, in.hips, in.grinding ? grind_target : board, in.com, board, in.com, fallback};
        V sum{};
        float weights = 0.f;
        for (int i = 0; i < 7; ++i) { sum = along(sum, places[i], shot.weights[i]); weights += shot.weights[i]; }
        const V middle = 1e-4f > std::fabs(weights) ? rig.subject_position : scale(sum, 1.f / weights);
        const V away = sub(middle, rig.positioner.camera);
        const V back = length(away) > 1e-5f ? normalize(away) : V{0, 0, 1};
        const V framed = transform(looking(back), basis_of(-shot.framing_y, shot.framing_x * rig.framing_mirror, 0.f).z);
        return quaternion_of(looking(framed));
    }

    void update_rig() { // 823B2940
        if (rig.state == on_grind && rig.previous_state != on_grind && !rig.positioner.colliding) shake.impulse = std::max(shake.impulse, settings.grind_shake * settings.impulse);
        update_shots(kStep);
        hang();
        const V fallback = rig.follow.position;
        const Angles a = angles_of(back_of(interpolated.arm));
        const bool steep = std::fabs(incline) > .7853982f, across = frontside_size > .7853982f && frontside_size < 2.3561945f;
        rig.avoidance_type = steep && across ? 2 : 1; // 823B57D0
        rig.compass_north = interpolated.compass_north;
        rig.ask_elevation(-a.pitch, in);
        rig.ask_heading(a.yaw);
        rig.arm_length = interpolated.arm_length;
        rig.heading_mirror = rig.compass_north == 2 ? 1.f : heading_mirror.position;
        rig.framing_mirror = rig.compass_north == 2 ? 1.f : framing_mirror.position;
        rig.positioner.collides = interpolated.collision != 2;
        const auto square = [](float v) { return (1.f - v) * (1.f - v); };
        rig.direction_rest = square(interpolated.smoothing[0]);
        rig.elevation_rest = square(interpolated.smoothing[1]);
        rig.pan_smoothing = 1.f - square(interpolated.smoothing[2]);
        rig.tilt_smoothing = 1.f - square(interpolated.smoothing[3]);
        rig.roll = dutch;
        rig.update(in);
        const float degrees = std::atan(35.f / (interpolated.lens_length * 2.f)) * 114.59156f; // 823AB168
        fov = std::sqrt(degrees * degrees / (16.f / 9.f + 1.f));
        rig.framing_rotation = slerp(aim(from, fallback), aim(current->values, fallback), transition()); // 823B0B70
        dutch = std::fma((current->values.dutch - dutch) * settings.roll_speed, kStep, dutch);
        rig.frame();
        const float distance = length(sub(rig.subject_position, rig.positioner.camera));
        const Basis shaken = shake.apply(settings, rig.speed(), distance, rig.framing, !in.wiping_out && !rig.positioner.colliding);
        rig.positioner.offset = scale(shake.translation, rig.positioner.clear_time < 5.f ? rig.positioner.clear_time * .2f : 1.f); // 823BC450
        basis = {shaken.x, shaken.y, shaken.z};
        view.position = rig.positioner.camera;
        const float flat = std::sqrt(shaken.z[0] * shaken.z[0] + shaken.z[2] * shaken.z[2]);
        view.yaw = std::atan2(shaken.z[0], shaken.z[2]);
        view.pitch = std::atan2(shaken.z[1], flat);
        const Basis level = basis_of(-view.pitch, view.yaw, 0.f);
        view.roll = std::atan2(dot(shaken.x, level.y), dot(shaken.x, level.x));
        view.fov_y = 2.f * std::atan(fov / 90.f); // 8274F1B0: the game draws radians * 2 / pi to either side of the middle, not the tangent of the half angle
    }

    void update(const CameraInput& input) { // 823B2630
        in = input;
        condition();
        ++ticks;
        point_compass(in.teleported ? 0.f : kStep);
        just_teleported |= in.teleported; // kept until there is a shot
        if ((ticks & 1u) == 0) chooser->update(kStep);
        if (!current) return;
        centred_time = std::fabs(turning(true)) >= settings.turning_deadzone ? 0.f : centred_time + kStep; // 823B49A0
        mirrored = in.riding_fakie != in.mirrored; // 823B4208
        if (anchor == world) { // 823B3960
            Rig::snap(heading_mirror, 1.f);
            Rig::snap(framing_mirror, 1.f);
        } else if (grounded()) {
            const float side = current->values.mirror_for_stance && mirrored ? -1.f : 1.f;
            heading_mirror.update(kStep, side, {0.f, 0.f, 100.f, 500.f, 500.f, .85f, .85f, false});
            framing_mirror.update(kStep, side, {0.f, 0.f, 15.f, 50.f, 50.f, .85f, .85f, false});
        }
        predict();
        measure_slope();
        teleport_time = std::max(0.f, teleport_time - kStep);
        update_rig();
        if (just_teleported) { // 823B32C0
            teleport_time = .3f;
            point_compass(in.teleported ? 0.f : kStep);
            from = interpolated = current->values; // 823C1710
            shot_time = at_least_a_moment(current->definition->transition_time);
            rig.teleport();
            landed_since_teleport = just_teleported = false;
        } else if (grounded()) landed_since_teleport = true;
    }
};

CameraInput camera_input(const research::CameraSubject& s) {
    CameraInput in;
    in.deck_x = s.deck_x; in.deck_y = s.deck_y; in.deck_z = s.deck_z; in.deck = s.deck_position;
    in.velocity = s.velocity; in.angular_velocity = s.angular_velocity;
    in.up = s.up; in.com = s.com; in.head = s.head; in.hips = s.hips; in.root_y = s.root_y;
    in.ground_up = in.last_ground_up = s.ground_normal; // 826589F0 writes both from the same vector
    in.trajectory = s.trajectory_valid;
    in.start = s.launch_position; in.apex = s.apex_position; in.landing = s.landing_position; in.landing_normal = s.landing_normal; in.air_heading = s.trajectory_heading;
    in.air_time = s.trajectory_time; in.total_time = s.trajectory_duration; in.collision_time = s.trajectory_duration - s.trajectory_time; in.apex_time = s.apex_time; // 8268AFB0
    in.grinding = s.grinding; in.ledge = s.grind_ledge; in.grind_direction = s.grind_direction; in.ledge_high = s.grind_high_side;
    in.pushing = s.pushing; in.pushable_speed = s.pushable_speed; in.manual = s.manual; in.wiping_out = s.wiping_out; in.teleported = s.reset; in.on_road = s.on_road;
    in.pumping_acceleration = s.pumping_acceleration;
    in.animation_turn = s.steering[1]; in.input_turn = s.steering[2]; in.input_kickturn = s.steering[3];
    in.com_to_deck = dot(sub(s.com, s.deck_position), s.up);
    in.riding_fakie = s.riding_fakie; in.mirrored = s.mirrored_stance; in.gravity = s.gravity;
    return in;
}

Camera::Camera(const CameraSettings& settings, const CameraFiles& files) : impl_(std::make_unique<Impl>(settings, files)) {}
Camera::~Camera() = default;
Camera::Camera(Camera&&) noexcept = default;
void Camera::set_collision(research::CameraCollisionFn line) { impl_->rig.positioner.line = std::move(line); }
void Camera::start_clean() {
    auto line = std::move(impl_->rig.positioner.line);
    impl_ = std::make_unique<Impl>(impl_->settings, impl_->files);
    impl_->rig.positioner.line = std::move(line);
}
void Camera::update(const CameraInput& input) { impl_->update(input); }
void Camera::tick(const CameraInput& input) {
    if (!impl_->current) { // The game draws nothing before the camera's 31st update (823B28F4, AllowSubmissions): they are run at once.
        CameraInput standing = input; // HOST: our start drops him from a little height, and an air shot takes its lens and distance from the shot before it
        standing.airborne = standing.starting_to_jump = standing.trajectory = standing.grinding = standing.wiping_out = false;
        standing.category = standing.state = 100;
        standing.last_ground = input.deck; // a demo's clean start has none yet
        for (int i = 0; i < 31; ++i) { standing.teleported = i < 2; impl_->update(standing); } // the first has no shot yet, and the second would see him come from the world's origin
        return;
    }
    // HOST: we draw between two ticks, so what is one wrong picture in the game would be a sweep through the scene. In Teleporting he is no longer
    // falling and not yet moved: the picture stands. The camera is behind him one update after the teleport's (823B32C0): both are run.
    if (input.state == 702 && !input.teleported) return;
    impl_->update(input);
    if (!input.teleported) return;
    CameraInput after = input;
    after.teleported = false;
    impl_->update(after);
}
const research::CameraView& Camera::view() const { return impl_->view; }
const std::array<CamVec, 3>& Camera::basis() const { return impl_->basis; }
float Camera::fov_degrees() const { return impl_->fov; }
std::string Camera::shot() const { return impl_->current ? impl_->current->definition->name : std::string(); }
std::string Camera::describe() const {
    const Impl& m = *impl_;
    const auto current = m.chooser->frame().current;
    const auto& p = m.rig.positioner;
    char text[400];
    std::snprintf(text, sizeof text, "CAMERA1 %s state=%s dist=%.3f elev=%.1f head=%.1f pos=(%.3f %.3f %.3f) yaw=%.2f pitch=%.2f roll=%.2f fov=%.1f anchor=%u%s%s", shot().c_str(),
                  current ? std::string(m.loaded.binding.states[*current].name).c_str() : "", p.distance.position, p.elevation / kDegree, p.heading / kDegree, m.view.position[0],
                  m.view.position[1], m.view.position[2], m.view.yaw / kDegree, m.view.pitch / kDegree, m.view.roll / kDegree, m.fov, m.anchor, p.colliding ? " touching" : "",
                  p.using_avoidance ? " avoiding" : "");
    return text;
}

} // namespace skate3::viewer::skate1
