#pragma once
// Skate 1's steering smoothing: its numbers, from physics_animation/default of the player's own copy (the logic is in
// skate3/anim/input/skate1_turning.hpp).
#include "riding_reference.hpp"
#include "skate3/anim/input/skate1_turning.hpp"

namespace skate3::viewer::skate1 {
namespace ref = skate3::viewer::reference;

inline anim::input::skate1::TurnSettings load_turn_settings(const anim::StockCollections& own) {
    const char* c = "physics_animation";
    const auto real = [&](const char* name) { return own.real(c, "default", name); };
    const auto filter = [&](const char* name) { return ref::floats<4>(own, c, "default", name); };
    anim::input::skate1::TurnSettings s;
    s.direction_slow = filter("AnimationTurnDirFilterSlow");
    s.lean_slow = filter("AnimationTurnLeanFilterSlow");
    s.direction = filter("AnimationTurnDirFilter");
    s.lean = filter("AnimationTurnLeanFilter");
    s.turn_by_speed = ref::graph16(own, c, "AnimationTurnSpeedGraph");
    s.quickness = ref::graph16(own, c, "QuicknessVsQuickness");
    s.quickness_step = ref::graph16(own, c, "QuicknessMaxDeltaVsLeanDelta");
    const auto wobble = ref::floats<12>(own, c, "default", "SpeedWobbleTurnBlend"); // 16-byte head, 4 x, 4 y
    for (std::size_t i = 0; i < 4; ++i) { s.wobble_blend.x[i] = wobble[4 + i]; s.wobble_blend.y[i] = wobble[8 + i]; }
    s.quickness_max_delta = real("QuicknessMaxDelta");
    s.max_lean = real("AnimationTurnMaxLean");
    s.quickness_max_lean_delta = real("QuicknessMaxLeanDelta");
    s.holding_down = real("HoldingBlendDown");
    s.holding_minimum = real("HoldingMinVal");
    s.holding_up = real("HoldingBlendUp");
    s.physics_weight = real("AnimationTurnPhysicsWeight");
    s.input_quickness_max = real("InputQuicknessMax");
    s.input_quickness_blend = real("InputQuicknessBlendVal");
    s.holding_integral = real("HoldingIntegralBlend");
    s.direction_max = real("AnimationTurnDirMax");
    s.wobble_scalar = real("AnimationTurnWobbleScalar");
    s.holding_acceleration = real("HoldingMaxAcceleration");
    s.full_speed = real("AnimationTurnGraphX");
    return s;
}

} // namespace skate3::viewer::skate1
