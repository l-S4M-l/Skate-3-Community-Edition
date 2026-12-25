#pragma once
// Skate 2's board in the hand: what is its own next to Skate 3's controller (offboard_possession.hpp). Holding, hiding and calling back are
// the same code in both games; when a held board is knocked out of the hand and how it is thrown are not.
// Skate 2: the guard 82B98560 with the test 82982F44..82982FB8, the throw 82B98788, its turns 82B98C38, both once in 82B976C8.
// Order of the throw: Wispp's Skate 2 port (skateboard_controller_throw.rs, skateboard_controller_righting.rs).
#include "foot_ik.hpp"
#include "riding_reference.hpp"
#include "skate3/anim/input/native_math.hpp"
#include "skate3/anim/input/turning.hpp"
#include "skate3/anim/stock_collections.hpp"
#include <array>

namespace skate3::viewer::reference::skate2_board {

struct Settings {
    float guard{};    // how far round the board, from the side of his hand and body, a knock still does nothing, degrees
    float sideways{}; // the board's own way across, in the throw

    static Settings load(const anim::StockCollections& skate2) {
        const char* const mine = "physics_skatecontroller";
        return {skate2.real(mine, "default", "Hash_57007609F4D4F733"), skate2.real(mine, "default", "Hash_21490BC7264F1FA8")};
    }
};

inline constexpr V4 kUp{0.f, 1.f, 0.f, 0.f};
inline float radians(float degrees) { return degrees * bits(0x3C8EFA35u); }

// 82B98560: from the board halfway between his hand and, level, his body.
inline V4 guard(const V4& hand, const V4& body, const V4& board) {
    const V4 to_body = sub(body, board);
    const V4 between = scale(add(normalize_safe(sub(hand, board), {}), normalize_safe({to_body[0], 0.f, to_body[2], 0.f}, {})), 0.5f);
    return normalize_safe(normalize_safe(between, {}), kUp);
}

// 82982FB0: a contact whose normal has less than this along the guard knocks the board out of his hand.
inline float knocked(float degrees) { return anim::input::turn_remap_cosine(radians(degrees)); }

struct Throw {
    V4 ahead{};       // his
    V4 velocity{};    // of his middle
    V4 board{};       // the board's velocity
    V4 ground{};      // its normal under the board
    Frame shown{};    // the board as the clip has it
    float mass{};     // the board's
};
// 82B98788: the force on the deck for one tick. The game divides by the arc tangent of the angle, not by its tangent.
inline V4 push(const Throw& t, const anim::input::PointGraph<8>& speeds, float degrees, float sideways_share) {
    const V4 ahead = normalize({t.ahead[0], 0.f, t.ahead[2], 0.f}), side = normalize(cross(kUp, ahead));
    const V4 board{t.board[0], 0.f, t.board[2], 0.f};
    const float angle = radians(degrees), speed = dot3({t.velocity[0], 0.f, t.velocity[2], 0.f}, ahead);
    const V4 sideways = scale(side, dot3(board, side));
    const float wanted = speeds.evaluate(speed) - (length(sub(board, sideways)) - speed);
    const V4 way = rotate(foot_ik::axis_rotation(side, -angle), ahead);
    const float ticks = reciprocal2(bits(0x3C888889u));
    const V4 force = scale(scale(scale(way, reciprocal2(anim::input::native_atan(angle)) * wanted), t.mass), ticks);
    return madd(scale(scale(sideways, t.mass), ticks), sideways_share, force);
}
// 82B98C38: the turns that lay it along his way with its nose up: round the ground's normal, across, along.
inline std::array<V4, 3> righting(const Throw& t, float nose_up, float yaw, float pitch, float roll) {
    const V4& up = t.ground;
    const auto level = [&](const V4& v) { return sub(v, scale(up, dot3(v, up))); };
    const auto turn = [](const V4& axis, float angle, float share) { return scale(scale(axis, anim::input::native_sin(angle)), share); };
    const V4 ahead = normalize(level(t.ahead));
    V4 right = t.shown[0], nose = t.shown[2];
    if (0.f > dot3(nose, ahead)) right = scale(right, -1.f), nose = scale(nose, -1.f);
    const V4 flat = level(nose), across = normalize(cross(up, nose));
    return {turn(up, wrap_fraction(signed_angle(flat, ahead, up)), yaw),
            turn(across, wrap_fraction(signed_angle(nose, flat, across)) - radians(nose_up), pitch),
            turn(nose, wrap_fraction(signed_angle(right, across, nose)), roll)};
}

} // namespace skate3::viewer::reference::skate2_board
