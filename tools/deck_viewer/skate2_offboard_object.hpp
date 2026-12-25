#pragma once
// Skate 2 moves an object about (its state 501): what is its own next to Skate 3's 502 (offboard_pushing.hpp). The hands on the edge,
// where they put his body and what the graphs are told are the same code in both games; how the object is pushed, when he keeps hold
// and how he changes to another edge are not.
// Skate 2: reset 82B69138, update 82B69D00, the box before his hands 82B6A458, still in reach 82B6A790, another edge 82B72E70 and
// 82B6A608, the push 82B6A8E0. Order of the push: Wispp's Skate 2 port (physical_player_pushing_move.rs).
#include "offboard_possession.hpp"
#include "offboard_pushing.hpp"

namespace skate3::viewer::reference::skate2_object {

namespace grabs = offboard::grab_scene;
namespace push = offboard_pushing;

struct Settings {
    float straighten{};       // the turn that keeps the object square to him while he does not turn it
    push::Graph let_up;       // the push over the time without a wish
    float hands_speed{};      // of the hands on their way to another edge, m/s
    float wait{}, wait_hit{}; // before he can take hold again: after letting go, after something pushed him off

    static Settings load(const anim::StockCollections& skate2) {
        const char* const mine = "physics_state_offboard_pushing";
        Settings s;
        s.straighten = skate2.real(mine, "default", "Hash_D9821C963B1AF858");
        const auto curve = skate2.words<20>(mine, "default", "Hash_456327819B750B4E");
        for (std::size_t i = 0; i < 8; ++i) s.let_up.x[i] = bits(curve[4 + i]), s.let_up.y[i] = bits(curve[12 + i]);
        s.hands_speed = skate2.real("physics_state_offboard", "default", "Hash_1B8F17A8DA7B75AA");
        s.wait = skate2.real(mine, "default", "Hash_B6730894F9DFE0B3");
        s.wait_hit = skate2.real(mine, "default", "Hash_F081CA3EC9E51BFB");
        return s;
    }
};

// What Skate 3's state does not keep.
struct Mover {
    float limp{};     // how long he has been half a ragdoll
    float told{};     // the wait this tick's state 501 asks for
    float waits{};    // left of it
    bool other_edge{}; // this tick's hands go on another edge

    float wait(float dt) { // 82BBD1AC, on foot and on the board
        if (told > 0.f) waits = told;
        told = 0.f;
        if (waits > 0.f) waits -= dt;
        return waits;
    }
};

// 82B6A458: before the middle of the hands as the animation has them, level.
inline offboard::ground_sync::Bounds hand_box(const Frame& effective, const V4& left, const V4& right, const offboard::ground_sync::BoardSettings& settings) {
    const V4 ahead = normalize_safe(cross(sub(left, right), effective[1]), {});
    return offboard::ground_sync::board_bounds({effective[0], effective[1], ahead, effective[3]}, settings.offset_32, settings.extent_0);
}
inline offboard::ground_sync::BoardLimits limits(const offboard::ground_sync::BoardSettings& s) { return offboard::grab::limits(s.margin_444, s.angle_452, s.angle_436); }
// 82B6A790: the place he holds is still in the box. `edge` as the object lies, `s` may have it the other way round.
inline bool still_in_reach(const push::State& s, grabs::Record edge, const offboard::ground_sync::Bounds& box, const offboard::ground_sync::BoardSettings& settings) {
    if (s.swapped) {
        const auto ends = edge.endpoints();
        edge.set_vector(64, ends[1]);
        edge.set_vector(80, ends[0]);
        edge.words[50] ^= 0x2000'0000u;
    }
    return grabs::skate2_can_grab_at(edge, s.reach_base, s.grip_offset, box, limits(settings));
}
// 82B6A060: when it is not, the nearest other edge, if he can take hold of that one.
inline std::optional<grabs::Descriptor> other_edge(const push::State& s, const offboard::grab_runtime::Owner& found, const grabs::Descriptor& held,
                                                   const offboard::ground_sync::Bounds& box, const offboard::ground_sync::BoardSettings& settings) {
    if ((found.flags_12836 & 0x40u) == 0) return std::nullopt;
    const grabs::Record* edge = grabs::skate2_nearest(found.validated, s.reach_base, &held);
    if (!edge || !grabs::skate2_can_grab(*edge, s.reach_base, box, limits(settings))) return std::nullopt;
    return edge->descriptor();
}
// 82B6A0E4: the hands go over to it.
// shortcut: the place nearest to him is taken on the line between the edge's ends (so does update_spline), use the points when an object with a bent edge shows up.
inline void take(push::State& s, const Settings& own, push::Spline& edge, const V4& hips, float mass, float tensor, const V4& left, const V4& right, const V4& side) {
    s.update_spline(edge, hips, true, mass, tensor);
    s.time_grabbing = 0.f;
    s.compute_target_hand_ik(edge, left, right, side);
    s.approximate_skeleton_position = madd(s.target_push_normal, s.tuning.skeleton_distance, grabs::closest_point(hips, {edge.p1, edge.p2}));
    s.approximate_skeleton_position[1] = 0.f;
    s.approximate_skeleton_speed = {};
    if (s.grab_object) s.start_target_hand_ik_blend(own.hands_speed);
    s.grab_object = true;
}

// 82B6A8E0: the force on the object, where, and the turn. `ground`: the height he stands at.
inline push::ApplyForce move(push::State& s, const Settings& own, const push::Spline& edge, const push::Controls& wish, float ground) {
    using push::fsel, push::neg, push::scale, push::sub, push::add, push::madd;
    const push::Tuning& t = s.tuning;
    ++s.updates;
    const float lever = push::dot(neg(s.spline_dir), sub(edge.body_position, s.hands_position));
    const float side = fsel(lever, 1.f, -1.f), arm = lever * side;
    float turn = std::fma(t.rotation_from_push(arm) * side, wish.move_z, wish.move_rot);
    turn = fsel(1.f - turn, turn, 1.f);
    const float turn_speed = -((t.rotation_speed(arm) * turn) * s.max_rot_speed);
    float ahead = wish.move_z * (wish.move_z > 0.f ? t.forward_limit : t.backward_limit); // the mass does not slow him, only the object
    ahead = -std::fma(s.cvars.push_from_turn, lever * turn_speed, -ahead);
    const V4 normal = neg(s.current_hands[2]);
    V4 straighten{};
    const bool turning = !(std::fabs(turn_speed) < 0.1f);
    const auto follow = [&] {
        s.target_push_normal = normal;
        s.target_x_direction = neg(s.current_hands[0]);
    };
    if (turning) follow();
    else if (t.normal_tolerance > std::fabs(push::wrap(signed_angle(normal, s.target_push_normal, kUp))))
        straighten[1] = cross(s.target_push_normal, normal)[1] * (own.straighten * s.force_mass_scale);
    else follow();
    V4 speed = madd(neg(s.target_push_normal), ahead, scale(s.target_x_direction, wish.move_x * t.sideways_limit));
    float share = 1.f;
    if (turning || !(bits(0x38d1b717u) > push::dot(speed, speed))) s.time_without_forces = 0.f;
    else share = own.let_up(s.time_without_forces += push::kUpdateTime);
    if (s.collision_offset_active) {
        const V4 off = scale(s.skeleton_collision_offset, 0.5f), way = push::normalize_safe(off, {});
        const float along = push::dot(speed, way);
        speed = madd(way, std::max(along, push::dot(off, way)), sub(speed, scale(way, along)));
        speed[1] = 0.f;
    }
    V4 force = s.pid_object_vel.update(sub(speed, edge.velocity));
    force[1] = 0.f;
    force = scale(push::clamp_length(force, t.maximum_force), share);
    V4& speeding = s.applied_force; // Skate 2 keeps the acceleration here, and lets that change slowly
    speeding = add(speeding, push::clamp_length(sub(scale(scale(force, s.force_mass_scale), 1.f / s.object_mass), speeding), s.cvars.max_jerk_per_frame));
    force = scale(scale(speeding, s.object_mass), wipeout::math::reciprocal(s.force_mass_scale));
    s.smoothed_force = madd(force, s.cvars.force_smoothing, scale(s.smoothed_force, 1.f - s.cvars.force_smoothing));
    s.pid_object_vel.output = force;
    const V4 at{0.f, (ground - edge.body_position[1]) * t.height_scale, 0.f, 0.f};
    const float turned = push::wrap(signed_angle(s.last_push_normal, normal, kUp));
    s.last_push_normal = normal;
    push::ScalarPid& pid = s.pid_object_angular_vel;
    const float error = -std::fma(turned, push::kUpdateRate, -turn_speed);
    pid.derivative = error - pid.last_error;
    pid.last_error = error;
    pid.integral = std::fma(1.f - pid.control[3], pid.integral, pid.control[3] * error);
    pid.output = std::fma(pid.control[0], error, std::fma(pid.control[2], pid.derivative, pid.control[1] * pid.integral)) + pid.output;
    const float least = fsel(-t.maximum_torque - pid.output, -t.maximum_torque, pid.output);
    pid.output = fsel(t.maximum_torque - least, least, t.maximum_torque) * share;
    const V4 torque = push::clamp_length(add({0.f, pid.output, 0.f, 0.f}, scale(straighten, share)), t.maximum_torque);
    s.time_grabbing += push::kUpdateTime;
    return {scale(force, s.force_mass_scale), at, scale(torque, s.torque_scale)};
}

} // namespace skate3::viewer::reference::skate2_object
