// SPDX-License-Identifier: GPL-3.0-only
// ==== online ==== (HOST) The other players' boards roll their wheels (user, 2026-12-09: "other clients wheels dont roll in online") and
// lean their trucks (user, 2026-12-22: "trucks dont animate online with the other players they just stick").
// A remote board is the retail board bundle drawn as an extra actor: seven rigid bodies (0..3 the wheels, 4 / 5 the trucks, 6 the
// deck: DebugViewer's rigid board order), every one given the board's one matrix (online_play::to_puppet's SKATEBOARD_ROOT), so the
// wheels never turned. The wire carries no wheel angle (online/frames.hpp: the root, the pose, the board's speed), so each wheel is
// turned here about its own axle by how far the board moved along its length since the last drawn frame: rolling, angle += d / r.
// The trucks' lean does come over the wire (online_play::to_puppet's trucks); the wheels go with their truck. A build before 2026-12-22
// sends its trucks level: for its players, and for all it does not send, the lean is worked out here from the wheels (below).
// The axes come from the bundle itself (each body's bounds): the length is the axis the wheels are spread along most, up the one from
// the wheels to the deck, the axle the third (up x forward, so a forward roll turns the bottom of the wheel backwards).
// The trucks (user, 2026-12-22: "the trucks and wheels dont move for people online when u spectate them"): TU3 draws a truck at the
// tilt of the line between its two wheels, seen in the deck's space (82DB993C; render::board_skin_poses for the player's own board).
// Another player's wheels are in its audio record (wheel_pos), so its trucks take the same tilt about the same bones here.
#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace board_wheel_spin {

using Mat4 = std::array<float, 16>; // column-major, translation in [12..14]
using Vec3 = std::array<float, 3>;

struct Rig {
    bool valid = false;
    std::array<std::size_t, 4> wheel{0, 1, 2, 3}; // the wheels' pose slots: two at the front, two at the back
    std::array<std::size_t, 2> truck{4, 5};       // the trucks': front, back
    std::array<Vec3, 4> centre{}; // the wheels' centres, model space
    Vec3 axle{}, forward{};       // unit, model space
    float radius = 0.f;           // model units
    // set_trucks: the trucks' bones' places and local X axes (front, back), the engine's hinge axes (deck space), and
    // TU3's TruckTiltScalar / TruckTiltMaxAngle
    bool steers = false;
    std::array<Vec3, 2> pivot{}, steer_axis{}, hinge{};
    float tilt_scalar = 0.f, tilt_max = 0.f;
};

// From the bundle's bounds per pose slot (min x y z, max x y z: DebugViewer::extra_actor_body_bounds), the four wheels' slots and the
// trucks' and the deck's (a rigid board: bodies 0..3, 4 / 5 and 6; a skinned one: its Right_WheelFront .. Left_WheelBack, Truck_Front /
// Truck_Back and Skateboard_Root joints, slots_of). Not valid for anything that is not a board with four wheel-sized parts.
inline Rig make(const std::vector<std::array<float, 6>>& bounds, std::array<std::size_t, 4> wheels = {0, 1, 2, 3}, std::array<std::size_t, 2> trucks = {4, 5},
                std::size_t deck_slot = 6) {
    Rig rig;
    rig.wheel = wheels;
    rig.truck = trucks;
    if (deck_slot >= bounds.size()) return rig;
    for (const auto w : wheels) if (w >= bounds.size()) return rig;
    const auto centre_of = [](const std::array<float, 6>& b) { return Vec3{(b[0] + b[3]) * .5f, (b[1] + b[4]) * .5f, (b[2] + b[5]) * .5f}; };
    for (std::size_t w = 0; w < 4; ++w) {
        if (bounds[wheels[w]][3] < bounds[wheels[w]][0]) return rig; // a part with no vertices
        rig.centre[w] = centre_of(bounds[wheels[w]]);
    }
    // the length: the axis the wheel centres spread along most
    int length = 0;
    float spread_best = -1.f;
    for (int k = 0; k < 3; ++k) {
        float lo = 1e30f, hi = -1e30f;
        for (const auto& c : rig.centre) { lo = std::min(lo, c[static_cast<std::size_t>(k)]); hi = std::max(hi, c[static_cast<std::size_t>(k)]); }
        if (hi - lo > spread_best) { spread_best = hi - lo; length = k; }
    }
    // up: of the two others, the one the deck sits furthest above the wheels along
    if (bounds[deck_slot][3] < bounds[deck_slot][0]) return rig;
    const Vec3 deck = centre_of(bounds[deck_slot]);
    Vec3 mean{};
    for (const auto& c : rig.centre) for (std::size_t k = 0; k < 3; ++k) mean[k] += c[k] * .25f;
    int up = -1;
    float lift = 0.f;
    for (int k = 0; k < 3; ++k) {
        if (k == length) continue;
        const float d = deck[static_cast<std::size_t>(k)] - mean[static_cast<std::size_t>(k)];
        if (up < 0 || std::abs(d) > std::abs(lift)) { up = k; lift = d; }
    }
    if (up < 0 || std::abs(lift) < 1e-4f || spread_best <= 0.f) return rig;
    Vec3 u{}, f{};
    u[static_cast<std::size_t>(up)] = lift > 0.f ? 1.f : -1.f;
    f[static_cast<std::size_t>(length)] = 1.f;
    rig.forward = f;
    rig.axle = {u[1] * f[2] - u[2] * f[1], u[2] * f[0] - u[0] * f[2], u[0] * f[1] - u[1] * f[0]}; // up x forward
    // the radius: half the wheel's extent along up and the length (its round sides), averaged over the four
    float r = 0.f;
    for (const auto w : wheels)
        r += ((bounds[w][3 + static_cast<std::size_t>(up)] - bounds[w][static_cast<std::size_t>(up)]) +
              (bounds[w][3 + static_cast<std::size_t>(length)] - bounds[w][static_cast<std::size_t>(length)])) * .25f * .25f;
    rig.radius = r;
    rig.valid = r > 1e-4f;
    return rig;
}

// The wheels', the trucks' and the deck's slots from the bundle's joint names (DebugViewer::extra_actor_joint_names): a rigid board's
// "body0".."body6" (0..3, 4 / 5, 6), else the retail board joints by name, any case (research/BOARD_RENDER_ASSETS.md). False when absent.
inline bool slots_of(const std::vector<std::string>& names, std::array<std::size_t, 4>& wheels, std::array<std::size_t, 2>& trucks, std::size_t& deck_slot) {
    const auto lower = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    if (!names.empty() && lower(names.front()).rfind("body", 0) == 0) { wheels = {0, 1, 2, 3}; trucks = {4, 5}; deck_slot = 6; return names.size() >= 7; }
    const std::array<const char*, 7> want{"right_wheelfront", "left_wheelfront", "right_wheelback", "left_wheelback", "truck_front", "truck_back", "skateboard_root"};
    std::array<std::size_t, 7> found{};
    for (std::size_t k = 0; k < want.size(); ++k) {
        found[k] = names.size();
        for (std::size_t i = 0; i < names.size(); ++i) if (lower(names[i]) == want[k]) { found[k] = i; break; }
        if (found[k] == names.size()) return false;
    }
    wheels = {found[0], found[1], found[2], found[3]};
    trucks = {found[4], found[5]};
    deck_slot = found[6];
    return true;
}

// The trucks of a rig, from the board bundle's own bones (assets::SkaterModel::BoardRig: `bind` in the seven bodies' order, 4 / 5 the
// trucks; `settings` TU3's physics_skeleton values) and the engine's truck frames (board_skin_poses' truck_frames: X is the hinge,
// the back truck's first; MEASURED on a rider's wheels, 34 degrees off level and leaning as the bone does).
// Left out, or a board without truck joints: the trucks ride the deck.
inline void set_trucks(Rig& rig, const std::vector<std::string>& names, const std::array<Mat4, 7>& bind, const std::array<float, 4>& settings,
                       const std::array<Mat4, 2>& truck_frames) {
    const auto lower = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    const bool rigid = !names.empty() && lower(names.front()).rfind("body", 0) == 0; // "body0".."body6" (slots_of)
    const std::array<const char*, 2> want{rigid ? "body4" : "truck_front", rigid ? "body5" : "truck_back"};
    for (std::size_t end = 0; end < 2; ++end) {
        const auto at = std::find_if(names.begin(), names.end(), [&](const std::string& n) { return lower(n) == want[end]; });
        const Mat4& h = truck_frames[1 - end];
        if (at == names.end() || h[0] * h[0] + h[1] * h[1] + h[2] * h[2] < .5f) return;
        rig.hinge[end] = {-h[0], -h[1], -h[2]}; // the way the bone's X points
        const Mat4& b = bind[4 + end];
        rig.truck[end] = static_cast<std::size_t>(at - names.begin());
        rig.pivot[end] = {b[12], b[13], b[14]};
        rig.steer_axis[end] = {b[0], b[1], b[2]};
    }
    rig.tilt_scalar = settings[0];
    rig.tilt_max = settings[1];
    rig.steers = rig.valid;
}

struct State {
    float angle = 0.f;
    bool has_previous = false;
    Vec3 previous{};
    std::array<float, 2> tilt{}; // the trucks' (front, back), radians about steer_axis
};

// The deck of the tick the audio record's wheels are from, for truck_tilt: `board` turned to the record's own up and nose. A watched
// player's pose is up to two ticks newer than its record's floats (Session::send_local), and wheels measured against a deck that has
// turned on would shake the trucks in every carve. The Rust port's nose may be the travelling end: the drawn deck's side of each axis
// is taken. Vectors that are not this deck's: `board` as it is.
inline Mat4 deck_of_record(const Mat4& board, Vec3 up, Vec3 nose) {
    const auto agree = [&](Vec3& v, std::size_t column) {
        const float along = v[0] * board[column * 4] + v[1] * board[column * 4 + 1] + v[2] * board[column * 4 + 2];
        const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (!(std::abs(along) > .9f && length < 1.1f)) return false;
        for (float& x : v) x /= along < 0.f ? -length : length;
        return true;
    };
    if (!agree(up, 1) || !agree(nose, 2)) return board;
    Mat4 deck = board;
    const Vec3 side{up[1] * nose[2] - up[2] * nose[1], up[2] * nose[0] - up[0] * nose[2], up[0] * nose[1] - up[1] * nose[0]};
    for (std::size_t r = 0; r < 3; ++r) { deck[r] = side[r]; deck[4 + r] = up[r]; deck[8 + r] = nose[r]; }
    return deck;
}

// The tilt TU3 draws truck `end` at when its two wheels are at `a` and `b` in the world (either order; only the line between them
// counts, so their contact points on the ground do as well as their centres). None when they are one place (a wheel not known), or when
// the line is off the plane the truck's hinge lets it turn in by more than the record's rounding (0.0085 rad rms): that is no turn of
// the truck but a contact point off the bottom of its wheel, on a crack or an edge. What is left along the hinge is taken out.
inline std::optional<float> truck_tilt(const Rig& rig, std::size_t end, const Mat4& board, const Vec3& a, const Vec3& b) {
    Vec3 axle{};
    for (std::size_t c = 0; c < 3; ++c)
        for (std::size_t r = 0; r < 3; ++r) axle[c] += board[c * 4 + r] * (a[r] - b[r]); // in the deck's space
    const auto dot = [](const Vec3& u, const Vec3& v) { return u[0] * v[0] + u[1] * v[1] + u[2] * v[2]; };
    const Vec3& hinge = rig.hinge[end];
    const float along = dot(axle, hinge);
    for (std::size_t k = 0; k < 3; ++k) axle[k] -= along * hinge[k];
    const float length = std::sqrt(dot(axle, axle));
    if (!rig.steers || !(length > .05f) || std::abs(along) > .05f * length) return std::nullopt;
    const float side = dot(axle, rig.axle) < 0.f ? -1.f : 1.f;
    for (float& v : axle) v *= side / length;
    const Vec3& from = rig.axle;
    const Vec3 turn{from[1] * axle[2] - from[2] * axle[1], from[2] * axle[0] - from[0] * axle[2], from[0] * axle[1] - from[1] * axle[0]};
    const float angle = std::acos(std::clamp(dot(from, axle), -1.f, 1.f));
    return std::clamp(rig.tilt_scalar * (dot(turn, hinge) < 0.f ? -angle : angle), -rig.tilt_max, rig.tilt_max);
}

inline Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 out{};
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) {
            float s = 0.f;
            for (int k = 0; k < 4; ++k) s += a[static_cast<std::size_t>(k * 4 + r)] * b[static_cast<std::size_t>(c * 4 + k)];
            out[static_cast<std::size_t>(c * 4 + r)] = s;
        }
    return out;
}

// translate(c) * rotate(axis, angle) * translate(-c), column-major
inline Mat4 turn_about(const Vec3& c, const Vec3& a, float angle) {
    const float s = std::sin(angle), co = std::cos(angle), t = 1.f - co;
    const float x = a[0], y = a[1], z = a[2];
    Mat4 m{t * x * x + co,     t * x * y + s * z, t * x * z - s * y, 0.f,
           t * x * y - s * z, t * y * y + co,     t * y * z + s * x, 0.f,
           t * x * z + s * y, t * y * z - s * x, t * z * z + co,     0.f,
           0.f, 0.f, 0.f, 1.f};
    for (int r = 0; r < 3; ++r) {
        float moved = 0.f;
        for (int k = 0; k < 3; ++k) moved += m[static_cast<std::size_t>(k * 4 + r)] * c[static_cast<std::size_t>(k)];
        m[static_cast<std::size_t>(12 + r)] = c[static_cast<std::size_t>(r)] - moved;
    }
    return m;
}

// The deck's matrix in a palette palette() made, or a replay recorded of one (none: no board).
inline const Mat4* deck_of(const Rig& rig, const std::vector<Mat4>& palette) {
    for (std::size_t k = 0; k < palette.size(); ++k)
        if (std::find(rig.wheel.begin(), rig.wheel.end(), k) == rig.wheel.end() && std::find(rig.truck.begin(), rig.truck.end(), k) == rig.truck.end()) return &palette[k];
    return nullptr;
}

// The board bundle's palette (`slots` entries): the deck on `board`, the trucks leaned in its space by `trucks` (front, back), the four
// wheels on their truck, turned by the roll since the last call. A jump of more than `teleport` (world units: a respawn, a new player on
// the slot) turns nothing. Without a valid rig: `board` for all.
inline std::vector<Mat4> palette(const Rig& rig, const Mat4& board, const std::array<Mat4, 2>& trucks, State& state, std::size_t slots,
                                 float teleport = 3.f) {
    std::vector<Mat4> out(slots, board);
    if (!rig.valid) { state.has_previous = false; return out; }
    for (const auto w : rig.wheel) if (w >= slots) { state.has_previous = false; return out; }
    for (const auto t : rig.truck) if (t >= slots) { state.has_previous = false; return out; }
    const Vec3 at{board[12], board[13], board[14]};
    // the board's length in the world (its matrix may carry a scale: the roll is in model units)
    Vec3 along{};
    for (std::size_t k = 0; k < 3; ++k) along[k] = board[k] * rig.forward[0] + board[4 + k] * rig.forward[1] + board[8 + k] * rig.forward[2];
    const float scale = std::sqrt(along[0] * along[0] + along[1] * along[1] + along[2] * along[2]);
    if (state.has_previous && scale > 1e-6f) {
        const Vec3 d{at[0] - state.previous[0], at[1] - state.previous[1], at[2] - state.previous[2]};
        if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] < teleport * teleport) {
            const float rolled = (d[0] * along[0] + d[1] * along[1] + d[2] * along[2]) / scale; // world distance along the length
            state.angle = std::fmod(state.angle + rolled / (rig.radius * scale), 6.28318530718f);
        }
    }
    state.previous = at;
    state.has_previous = true;
    for (std::size_t t = 0; t < 2; ++t) out[rig.truck[t]] = multiply(board, trucks[t]);
    for (std::size_t w = 0; w < 4; ++w) out[rig.wheel[w]] = multiply(out[rig.truck[w / 2]], turn_about(rig.centre[w], rig.axle, state.angle));
    return out;
}

// The trucks' lean in the deck's space for state.tilt (truck_tilt): level without set_trucks.
inline std::array<Mat4, 2> tilted_trucks(const Rig& rig, const State& state) {
    std::array<Mat4, 2> out;
    for (std::size_t end = 0; end < 2; ++end) out[end] = turn_about(rig.pivot[end], rig.steer_axis[end], rig.steers ? state.tilt[end] : 0.f);
    return out;
}

} // namespace board_wheel_spin
