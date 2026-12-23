#pragma once
// Skate 1's pumping: retail Pumping::Update 826A00F8 and Calculate 826A0390 (research/SKATE1_PHYSICS.md, "Pumping").
// It writes the same PumpingState Skate 3's (82D8F228 / 82D8F470, riding_reference.hpp) does, so everything that reads one reads the other.
#include "riding_reference.hpp"

namespace skate3::viewer::skate1 {
namespace ref = skate3::viewer::reference;

struct PumpingSettings {
    ref::PointGraph<8> min_crouch_vs_ground_angle, compression_vs_ground_angle, compression_vs_deck_angle;
    float average_height{}, minimum_factor{}, height_change_damping{}, maximum_deceleration{}, ground_compression_scale{}, pump_angle{},
        angular_speed_damping{}, effect_factor{}, deck_compression_scale{}, maximum_acceleration{}, minimum_height_change{},
        effect_factor_absorption{}, maximum_velocity{}, maximum_height_change{};
    // `own`: Skate 1's records (physics_data::PhysicsData::own).
    static PumpingSettings load(const anim::StockCollections& own) {
        const char* c = "physics_pumping";
        const auto real = [&](const char* field) { return own.real(c, "default", field); };
        PumpingSettings s;
        s.min_crouch_vs_ground_angle = ref::curve8(own, c, "MinCrouchVsGroundAngle");
        s.compression_vs_ground_angle = ref::curve8(own, c, "CompressionVsGroundAngle");
        s.compression_vs_deck_angle = ref::curve8(own, c, "CompressionVsDeckAngle");
        s.average_height = real("AverageHeightOfCentreOfMass");
        s.minimum_factor = real("PumpMinFactor");
        s.height_change_damping = real("PumpEffectDamping");
        s.maximum_deceleration = real("MaxDeceleration");
        s.ground_compression_scale = real("CompressionGroundScalar");
        s.pump_angle = real("PumpAngle");
        s.angular_speed_damping = real("AngularSpeedDamping");
        s.effect_factor = real("PumpEffectFactor");
        s.deck_compression_scale = real("CompressionDeckScalar");
        s.maximum_acceleration = real("MaxAcceleration");
        s.minimum_height_change = real("MinChangeInCOMBeforePumping");
        s.effect_factor_absorption = real("PumpEffectFactorAbsorption");
        s.maximum_velocity = real("PumpMaxVelocityForPumping");
        s.maximum_height_change = real("MaxDeltaHeightAllowedPerFrame");
        return s;
    }
};

// Code constants of 826A0390.
inline constexpr float kPumpMinRadius = 0.5f;  // 8211E1F4: a tighter curve, or a hump, gives no pump
inline constexpr float kPumpMaxRadius = 20.f;  // 8211E18C: a flatter one neither
inline constexpr float kPumpMinTurnRate = 1e-8f; // 8211DB80

struct Pumping {
    ref::PumpingState state;
    // What the pose may crouch by itself (FillPhysOut: Skeleton mPumpingCompression, read by the motion graph's Pumping behaviour).
    float ideal_compression{};

    // 826A0390. Returns the pump strength: speed / radius of the curve the board rides, from the turn of the ground normal in one tick.
    float calculate(const PumpingSettings& s, const ref::PumpingSample& sample, float timestep) {
        auto& p = state;
        const float inverse_dt = ref::reciprocal2(timestep);
        const ref::V4 delta = ref::sub(sample.position, p.previous_position);
        const ref::V4 velocity = ref::scale(delta, inverse_dt);
        const float squared_speed = ref::dot3(velocity, velocity);
        const float speed = squared_speed == 0.f ? 0.f : squared_speed * ref::inverse_length_squared(squared_speed, 2);
        const ref::V4 across = ref::cross(delta, sample.normal);
        const float as = ref::dot3(across, across);
        const float tolerance = 1e-6f; // 831A99B0
        const ref::V4 axis = as - tolerance * tolerance > 0.f ? ref::scale(across, ref::inverse_length_squared(as, 2)) : ref::V4{}; // 823CDB40
        const float turn_rate = ref::dot3(ref::scale(ref::cross(p.previous_normal, sample.normal), inverse_dt), axis);
        p.angular_speed = std::fma(s.angular_speed_damping, turn_rate, (1.f - s.angular_speed_damping) * p.angular_speed);
        p.absorption = -(p.angular_speed * speed);
        const float quarter = ref::bits(0x3F22F983u); // 82190CB0, 2 / pi
        const float ground_angle = ref::unit(quarter * ref::native_acos(ref::unit(p.previous_normal[1])));
        p.ground_normal_absorption = s.compression_vs_ground_angle.evaluate(ground_angle) * s.ground_compression_scale;
        p.minimum_crouch = s.min_crouch_vs_ground_angle.evaluate(ground_angle);
        p.deck_angle_absorption = s.compression_vs_deck_angle.evaluate(sample.deck_angle * quarter);
        const float deck_compression = s.deck_compression_scale * p.deck_angle_absorption;
        if (deck_compression * deck_compression > p.ground_normal_absorption * p.ground_normal_absorption) p.ground_normal_absorption = deck_compression;
        const float ideal = p.angular_speed / s.pump_angle;
        ideal_compression = ideal < s.minimum_factor ? 0.f : ideal;
        const float radius = (std::fabs(turn_rate) > kPumpMinTurnRate ? speed / turn_rate : 0.f) - s.average_height;
        return radius < kPumpMinRadius || radius > kPumpMaxRadius ? 0.f : speed / radius;
    }

    // 826A00F8. `forward_velocity`: the board's velocity along its Z axis (ProcessedPhysIn +304).
    void update(const PumpingSettings& s, const ref::PumpingSample& sample, const ref::V4& forward_velocity, float timestep) {
        auto& p = state;
        p.pump_acceleration = 0.f;
        const float height = ref::dot3(sample.normal, sample.com_to_deck_world);
        float change = height - p.previous_height;
        if (std::fabs(change) < s.minimum_height_change) change = 0.f;
        if (std::fabs(change) > s.maximum_height_change) change = (change >= 0.f ? (change > 0.f ? 1.f : 0.f) : -1.f) * s.maximum_height_change;
        if (p.record_valid) {
            p.pumping = calculate(s, sample, timestep);
            // The change of this tick and of the last one: Skate 1 keeps no longer memory. Sinking counts too, Skate 3 only uses rising.
            const float effect = std::fma(1.f - s.height_change_damping, p.smoothed_height_change, s.height_change_damping * change);
            const float factor = p.pumping * effect > 0.f ? s.effect_factor : s.effect_factor_absorption;
            const float raw = (p.pumping * factor) * effect;
            const float lower = -(s.maximum_deceleration * timestep), upper = s.maximum_acceleration * timestep;
            const float clamped = lower - raw >= 0.f ? lower : raw;
            const bool too_fast = ref::dot3(forward_velocity, forward_velocity) - s.maximum_velocity * s.maximum_velocity >= 0.f;
            p.pump_acceleration = too_fast ? 0.f : upper - clamped >= 0.f ? clamped : upper;
        }
        p.previous_position = sample.position;
        p.previous_normal = sample.normal;
        p.previous_height = height;
        p.record_valid = true;
        p.smoothed_height_change = change;
    }
};

} // namespace skate3::viewer::skate1
