#pragma once
// Skate 1's steering smoothing (research/SKATE1_PHYSICS.md, "Riding"): PhysOutConditioner_Animation 826501E0 and the start of SetTurning
// 828093A0. The body's lean mixes a fast and a slow filter by how quickly the stick moves; the stick is not reshaped.
#include "skate3/anim/input/turning.hpp"

namespace skate3::anim::input::skate1 {

struct TurnSettings { // physics_animation/default, by Skate 1's offsets
    std::array<float, 4> direction_slow{}, lean_slow{}, direction{}, lean{};      // 480, 496, 512, 528
    PointGraph<8> turn_by_speed, quickness, quickness_step;                       // 0, 64, 192
    PointGraph<4> wobble_blend;                                                   // 304
    float quickness_max_delta{}, max_lean{}, quickness_max_lean_delta{};          // 576, 588, 600
    float holding_down{}, holding_minimum{}, holding_up{}, physics_weight{};      // 616, 644, 648, 664
    float input_quickness_max{}, input_quickness_blend{}, holding_integral{};     // 676, 680, 692
    float direction_max{}, wobble_scalar{}, holding_acceleration{}, full_speed{}; // 704, 724, 728, 748
};
struct TurnFilter {
    float value{}, input{}, integral{}, change{}, input_change{};
    float step(const std::array<float, 4>& c, float next) { // proportional, integral, derivative, blend
        const float gap = next - value, before = value;
        input_change = std::fma(next - input, c[3], input_change * (1.f - c[3]));
        integral = std::fma(gap, c[3], integral * (1.f - c[3]));
        input = next;
        value = std::fma(gap, c[0], std::fma(input_change - change, c[2], c[1] * integral)) + value;
        change = value - before;
        return value;
    }
};
struct TurnState {
    float stick{}, lean{}, input_quickness{}, quickness{}, holding{}, holding_change{}, holding_integral{}, turn{};
    TurnFilter fast, slow, direction, direction_slow;
};
struct TurnInput {
    float speed{}, wobble{}, reckoning_lean{}, stick{}; // body +160, +176, reckoning +112, ground turn +144
};
struct Turning { // PhysOut_Animation +32 .. +52
    float turn{}, target{}, stick{}, quickness{}, direction{}, holding{};
};
inline Turning condition_turn(TurnState& s, const TurnInput& in, const TurnSettings& p) {
    const auto clamp = [](float v, float low, float high) { return std::min(std::max(v, low), high); };
    const float stick = p.turn_by_speed.evaluate(clamp(in.speed / p.full_speed, 0.f, 1.f)) * in.stick;
    const float lean = std::fma(-(1.f - p.wobble_scalar), in.wobble, 1.f) * clamp(in.reckoning_lean / p.max_lean, -1.f, 1.f);
    const float target = std::fma(lean, p.physics_weight, (1.f - p.physics_weight) * stick);
    const auto cut = [](float v) { return std::fabs(v) > 0.01f ? v : 0.f; }; // 820D2098
    const float fast = cut(s.fast.step(p.lean, target)), slow = cut(s.slow.step(p.lean_slow, target));
    const float beyond = (target - fast) / p.direction_max;
    const float direction = s.direction.step(p.direction, beyond), direction_slow = s.direction_slow.step(p.direction_slow, beyond);

    const float lean_change = std::fabs(fast - s.lean), stick_change = std::fabs(in.stick - s.stick);
    s.lean = fast;
    s.stick = in.stick;
    const float step = p.quickness_step.evaluate(lean_change / p.quickness_max_lean_delta) * p.quickness_max_delta;
    s.input_quickness = std::fma(stick_change, p.input_quickness_blend, (1.f - p.input_quickness_blend) * s.input_quickness);
    const float ratio = s.input_quickness / p.input_quickness_max;
    s.quickness = clamp(std::min(ratio * ratio, 1.f), s.quickness - step, s.quickness + step);
    const float quick = clamp(p.quickness.evaluate(s.quickness), 0.f, 1.f);

    s.holding_integral = std::fma(1.f - p.holding_integral, s.holding_integral, p.holding_integral * lean_change);
    const float held = s.holding_integral < p.holding_minimum ? 1.f : 0.f;
    const float blend = std::fma(1.f - held, p.holding_down, p.holding_up * held);
    const float change = std::fma(1.f - blend, s.holding, blend * held) - s.holding;
    s.holding_change = clamp(change, s.holding_change - p.holding_acceleration, s.holding_change + p.holding_acceleration);
    s.holding = clamp(s.holding + s.holding_change, 0.f, 1.f);

    const float follow = p.wobble_blend.evaluate(in.wobble);
    s.turn = std::fma(std::fma(1.f - quick, slow, quick * fast), follow, (1.f - follow) * s.turn);
    return {clamp(s.turn, -1.f, 1.f), clamp(target, -1.f, 1.f), stick, quick,
            clamp(std::fma(direction, quick, (1.f - quick) * direction_slow), -1.f, 1.f), s.holding};
}

// The angle and direction SetTurning starts from, in place of its two stick maps. After a switch between forwards and fakie the lean
// follows the bare target in small steps for 40 ticks, so the body does not jump to the other side.
struct TurnHandOver {
    float ticks = 40.f, held{};
    bool fakie{};
    void begin(const Turning& t, bool now_fakie, bool mirrored) { // 828092A0
        ticks = 40.f;
        held = mirrored ? t.turn : -t.turn;
        fakie = now_fakie;
    }
    // `mirrored`: the stance flag that turns SetTurning's slide side round (its stance.second).
    std::array<float, 2> update(const Turning& t, bool now_fakie, bool mirrored) {
        const float side = mirrored ? 1.f : -1.f;
        const float turn = side * t.turn, target = side * t.target;
        ticks = fakie == now_fakie ? ticks + 1.f : 0.f;
        fakie = now_fakie;
        const float last = held;
        held = turn;
        if (ticks < 40.f) {
            held = std::min(std::max(target, last - 0.015f), last + 0.015f); // 820C8FF8
            if (ticks > 30.f) {
                const float back = (ticks - 30.f) * 0.1f;
                held = std::fma(1.f - back, held, back * turn);
            }
        }
        return {held, side * t.direction};
    }
};

} // namespace skate3::anim::input::skate1
