#pragma once
// Skate 2 on foot on the ground: standing and turning on the spot (state 500) and walking where its footsteps take the body (504).
// Skate 3 has one state for both, with a body that is steered (offboard_controller.hpp). Skate 2: 500 enter 82B676C0 / 82B682B0,
// update 82B67860 (82B67E28, 82B67D08), 504 enter 82B687E0, update 82B68840; the pose's root 829957A0 standing and 82995588 walking,
// the room to walk 82B9C100 / 82B9C438, the next state 82BA2178.
#include "offboard_pushing_skeleton.hpp"
#include "skate2_offboard_feet.hpp"

namespace skate3::viewer::reference::skate2_ground {

inline V4 flat(V4 v) { v[1] = 0.f; return v; }
inline V4 rotated(const Frame& m, const V4& v) { return madd(m[2], v[2], madd(m[1], v[1], scale(m[0], v[0]))); }

// ---- the root of the pose ----
struct RootMove {
    float turn{};        // radians this tick
    float height{};      // of the root over the ground
    V4 correction{};     // off bad ground
    V4 speed{};          // left over from before
    bool upright = true;
    V4 push{};           // out of a wall, this tick
    V4 middle{}, body{}; // the body's middle in the animation and in the world
};
inline void stand_root(SkeletonRootFrames& roots, const Frame& trajectory, const RootMove& m) { // 829957A0
    offboard_pushing_skeleton::update_root(roots, trajectory, m.turn, m.push, m.upright);
    Frame& root = roots.animation_to_world;
    const V4 step = scale(m.speed, 1.f / 60.f);
    if (dot3(step, step) > bits(0x37800000u)) {
        const float gone = length(step);
        const V4 way = scale(step, wipeout::math::reciprocal(gone));
        const float along = dot3(way, sub(add(rotated(root, m.middle), root[3]), m.body));
        if (gone > along) root[3] = madd(way, gone - along, root[3]);
    }
    const float rise = std::min(std::max(m.height * -0.2f, -0.04f), 0.04f);
    root[3] = add(add(V4{0.f, rise, 0.f, 0.f}, m.correction), root[3]);
    roots.world_to_animation = inverse_rigid(root);
}
inline void walk_root(SkeletonRootFrames& roots, const Frame& trajectory, const V4& middle, const V4& body) { // 82995588
    Frame& root = roots.animation_to_world;
    root = orthonormalize(compose_affine(offboard_pushing_skeleton::world_up_correction(root), trajectory));
    root[3] = add(sub(root[3], madd(root[2], middle[2], madd(root[1], middle[1], madd(root[0], middle[0], root[3])))), body);
    roots.world_to_animation = inverse_rigid(root);
}

// ---- room to walk ----
struct RoomWorld { // the normal of what a round line hits; of the ground where a straight path ends
    std::function<std::optional<V4>(const V4& start, const V4& end, float radius)> line, path;
};
struct Room { bool blocked{}; float turn{}; }; // turn: along a wall, away from it
inline Room look_for_room(const V4& ground, const V4& ahead, const RoomWorld& world) { // 82B9C100, 82B9C438
    constexpr float kRadius = 0.165f;
    Room out;
    const V4 low = add(ground, {0.f, 0.7f, 0.f, 0.f}), way = scale(ahead, 0.55f);
    for (int i = 0; i < 3; ++i) {
        const V4 start = madd(V4{0.f, 0.33f, 0.f, 0.f}, static_cast<float>(i), low);
        const auto hit = world.line(start, add(start, way), kRadius);
        if (!hit) continue;
        out.blocked = true;
        if (!(0.3f > std::fabs((*hit)[1]))) continue;
        const V4 wall = normalize(flat(*hit));
        const float facing = dot3(wall, ahead);
        if (facing > -0.9f && facing < 0.f) out.turn = cross(wall, ahead)[1] > 0.f ? -2.f : 2.f;
    }
    const auto step = world.path(add(ground, {0.f, 1.5f, 0.f, 0.f}), add(madd(ahead, 0.8f, ground), {0.f, 0.5f, 0.f, 0.f}), kRadius);
    if (step && 0.8f > (*step)[1]) out.blocked = true;
    return out;
}

// ---- standing ----
struct StandInput {
    V4 velocity{};       // of the body
    V4 step{};           // the clip's own movement this tick
    V4 push{};           // out of a wall
    V4 off_bad_ground{}; // the feet's
    float height{}, turn{}, turn_rate{}, time{}; // the feet's; -OB_Turn; degrees a second; since the state began
    bool mounting{};
    bool steered{};      // OBL_SteerMagnitude over 0.2
    V4 ground{}, ahead{};
    V4 middle{}, body{};
};
struct Standing {
    V4 wall{};           // 80: the way out of the last wall
    V4 slide{};          // 96: the speed it began with, gone after a sixth of a second
    bool at_wall{}, may_walk{}, leans{}, too_fast{}; // 112, 114, 115, 116
    float along_wall{};  // 132
    std::optional<Room> room; // looked for in this tick, read in the next

    void enter(std::uint32_t before, const V4& velocity, float up, float fastest) {
        *this = Standing{};
        if (before != 504) slide = clamp_length(velocity, 10.f);
        if (before == 502) {
            too_fast = length(flat(velocity)) > fastest;
            leans = 0.9f > up;
        }
    }
    RootMove update(const StandInput& in, const RoomWorld& world) {
        constexpr float kSlide = 1.f / 6.f;
        RootMove out;
        out.correction = off_ground(in);
        out.height = in.mounting ? std::min(in.height, 0.f) : in.height;
        along_wall = 0.f;
        if (room) {
            along_wall = room->turn;
            may_walk = !room->blocked;
        }
        room.reset();
        if (in.steered) room = look_for_room(in.ground, in.ahead, world);
        else may_walk = false;
        const float turn = std::fabs(in.turn) < 0.01f ? along_wall + in.turn : in.turn;
        out.turn = in.turn_rate * bits(0x3C8EFA35u) * turn * (1.f / 60.f);
        if (in.time < kSlide) out.speed = flat(scale(scale(slide, kSlide - in.time), wipeout::math::reciprocal(kSlide)));
        out.upright = !too_fast && !leans;
        out.push = in.push;
        out.middle = in.middle;
        out.body = in.body;
        return out;
    }

private:
    V4 off_ground(const StandInput& in) { // 82B67E28: never back into the wall he was pushed out of
        if (dot3(in.step, in.step) > bits(0x37D1B717u)) at_wall = false;
        if (dot3(in.push, in.push) > bits(0x38D1B717u)) {
            wall = normalize_safe(in.push, {});
            at_wall = true;
        }
        return at_wall && 0.f > dot3(wall, in.off_bad_ground) ? V4{} : in.off_bad_ground;
    }
};

// ---- which state is next ----
struct Wishes {
    bool wipes_out{};
    bool lost{};        // the walk lost its body
    bool grabs{}, walks{}, stands{}, air{}, jumps{}, on_deck{}; // an object in hand, OB_Com, OB_Traj, OB_Air, a jump is ready, DoLandOnBoard
    bool holds_board{}, may_mount{};
    bool landed{};      // on the deck, last tick
};
inline std::uint32_t next_state(std::uint32_t state, const Wishes& w) { // 82BA2178, the off-board states
    const std::uint32_t fall = 300;
    switch (state) {
    case 500:
        return w.wipes_out ? fall : w.grabs ? 501 : w.walks ? 504 : w.jumps ? 503 : w.stands ? 500 : w.holds_board && w.may_mount ? 200 : fall;
    case 501: return w.wipes_out ? fall : w.grabs ? 501 : 500;
    case 504:
        return w.wipes_out || w.lost ? fall : w.grabs ? 501 : w.stands ? 500 : w.air ? 502 : w.on_deck ? 505 : w.walks ? 504 : w.holds_board ? 100 : fall;
    case 502:
        return w.wipes_out ? fall : w.walks ? 504 : w.stands ? 500 : w.on_deck ? 505 : w.air ? 502 : w.may_mount ? 200 : fall;
    case 505: return w.wipes_out ? fall : w.landed ? 100 : w.air ? 502 : 505;
    case 503: return w.wipes_out ? fall : w.walks ? 504 : w.stands ? 500 : w.on_deck ? 505 : w.air ? 503 : 200;
    default: return w.stands ? 500 : w.walks ? 504 : w.air ? 502 : state; // from the board
    }
}

} // namespace skate3::viewer::reference::skate2_ground
