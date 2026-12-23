#pragma once
// Skate 1's turning in the air (research/SKATE1_PHYSICS.md, "Air"). Skate 3 answers a flick of the stick with a controller of its own
// (BodySpin::Update 82D8BF58); Skate 1 has none: the stick asks for a speed and the skater's speed follows it a tenth per tick.
//   manual_spin      82688BE8 (falling) and the head of 8268A7F8 (known air)
//   known_air_spin   8268A7F8 CalculateBodySpinSpeed: no stick = turn to where the skater will roll after landing
//   follow_spin      8269F748 UpdateBodySpin, called by the air reckoning 8269DF58
//   relaunch_velocity 82688868: where the path of a fall that began as a planned jump starts again
//   followed_board   8268ABC8 with 82695960: in the known air the board follows the path; the skater is then placed over it as in a fall
// The spin goes into air_reckoning_update as `target_spin` with `direct_spin` set.
#include "known_air.hpp"

namespace skate3::viewer::skate1 {
namespace ref = skate3::viewer::reference;

struct BodySpinSettings {
    ref::PointGraph<8> input_filter, maximum_change;
    float maximum_speed{}, maximum_auto_speed{}, minimum_auto_speed{}, maximum_heading_adjust{}, smoothing{};
    // `own`: Skate 1's records (physics_data::PhysicsData::own).
    static BodySpinSettings load(const anim::StockCollections& own) {
        const char *air = "physics_airstates", *reckoning = "physics_reckoning";
        BodySpinSettings s;
        s.input_filter = ref::graph16(own, air, "BodySpinInputFilter");
        s.maximum_change = ref::graph20(own, reckoning, "SpinSpeedMaxDelta");
        s.maximum_speed = own.real(air, "default", "MaxSpinSpeed"); // degrees / s
        s.maximum_auto_speed = own.real(air, "default", "MaxAutoBodySpinSpeed");
        s.minimum_auto_speed = own.real(air, "default", "MinAutoBodySpeed");
        s.maximum_heading_adjust = own.real(air, "default", "MaxHeadingAdjustAngle"); // degrees
        s.smoothing = own.real(reckoning, "default", "SpinSpeedSmoothingFactor");
        return s;
    }
};

// Code constants: how fast the stick's curve is run through (820D209C, 8211E1F4).
inline constexpr float kFallingFilterRate = 2.f;
inline constexpr float kKnownAirFilterRate = 0.5f;

// `body_spin_input`: minus the BodySpin attribute (S1 processed 1440, Skate 3's Processed2640).
inline float manual_spin(const BodySpinSettings& s, float body_spin_input, float time_in_state, float filter_rate) {
    return (body_spin_input * s.maximum_speed * ref::bits(0x3C8EFA35u)) * s.input_filter.evaluate(time_in_state * filter_rate);
}

inline float known_air_spin(const BodySpinSettings& s, const ref::known_air::State& air, const ref::known_air::ReckoningFields& reckoning, float body_spin_input,
                            bool flipped, float dt) {
    using namespace ref::known_air::math;
    using ref::known_air::detail::select;
    constexpr float kPi = 3.14159274f;
    if (body_spin_input * s.maximum_speed != 0.f || !air.landing_heading_valid_209)
        return manual_spin(s, body_spin_input, air.time_in_state_180, kKnownAirFilterRate);
    ref::V4 heading = reckoning.heading_axis_1200;
    if (flipped != air.start_flipped_210) heading = ref::known_air::detail::flip_sign_bits(heading);
    float away = 0.f;
    if (dot(reckoning.landing_normal_1152, air.landing_normal_64) > 0.001f) {
        away = signed_angle_about_axis(heading, air.landing_heading_80, reckoning.landing_normal_1152);
        if (flipped) away += kPi;
    }
    float turn = wrap_angle_8258db98(away);
    if (std::fabs(turn * ref::bits(0x42652EE1u)) > s.maximum_heading_adjust) turn = wrap_angle_8258db98(wrap_angle_8258db98(kPi) + turn);
    const float speed = reckoning.body_spin_speed_1572;
    const float remaining = air.collision_time_196 - air.time_in_state_180;
    const float rate = 1.f / select(remaining - 0.0320000015f, remaining, 0.0320000015f);
    float target = rate * turn * 1.20000005f;
    if (speed * target < 0.f) { // already turning the other way: go on round when that is short
        const float other = wrap_angle_8258db98(away + kPi);
        if (45.f * ref::bits(0x3C8EFA35u) > std::fabs(other) && rate * other * speed > 0.f) target = rate * other;
    }
    target = select(-s.maximum_auto_speed - target, -s.maximum_auto_speed, target);
    target = select(s.maximum_auto_speed - target, target, s.maximum_auto_speed);
    if (std::fabs(target) < s.minimum_auto_speed) target *= 0.5f;
    if (std::fabs(away) < s.minimum_auto_speed) target = away / dt * 0.5f;
    if (target * speed < 0.f) return target * 0.00499999989f;
    return std::fabs(speed) > std::fabs(target) ? target * 0.75f : target;
}

// The skater's turning speed this tick. `state_timer`: how long the physics state has run (S1 processed 1460, Skate 3's Processed2664).
inline float follow_spin(const BodySpinSettings& s, float speed, float target, float state_timer) {
    using ref::known_air::detail::select;
    const float limit = s.maximum_change.evaluate(state_timer);
    float change = (target - speed) * s.smoothing;
    change = select(-limit - change, -limit, change);
    change = select(limit - change, change, limit);
    return change + speed;
}

// From the 12th tick after take-off on, while falling out of the known air: the next path is one line, not a fan, from this velocity.
inline ref::V4 relaunch_velocity(const ref::V4& centre_of_mass_velocity) {
    ref::V4 out = centre_of_mass_velocity;
    out[1] += -0.163333341f;
    for (float& lane : out) lane *= 0.959999979f;
    return out;
}

// Where the board must be this tick. `air` after its index went up; `com_to_deck`: the clip's centre of mass minus the deck, of the last
// tick (S1 skeleton 10752, Skate 3's Processed752). The caller sets the board's velocity to (this - deck) / dt before the skater is placed.
inline ref::V4 followed_board(const ref::known_air::State& air, float blend_away_time, const ref::trajectory::Trajectory& com_path, const ref::V4& com_to_deck) {
    using ref::known_air::detail::select;
    const float left = (blend_away_time - air.time_in_state_180) / blend_away_time;
    const float low = select(-left, 0.f, left);
    const float weight = select(1.f - low, low, 1.f);
    const float t = static_cast<float>(std::max(air.trajectory_index_216, 1)) * 0.0166666675f;
    ref::V4 board = ref::known_air::detail::trajectory_position(com_path, t);
    for (std::size_t i = 0; i < 4; ++i) board[i] = air.trajectory_follow_offset_144[i] * weight + (board[i] - com_to_deck[i]);
    return board;
}

} // namespace skate3::viewer::skate1
