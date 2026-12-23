#pragma once
// The force of the feet on the board in Skate 1 (research/SKATE1_PHYSICS.md, "Ground"): 8265B390 with 8265B578 (front) and 8265B630 (rear).
// Against Skate 3's 82D931E8: straight along the skater's up of this tick, nothing taken off along the way the board goes; and the part that
// comes from the body is how fast the body rises off the board in the clip, only for a foot whose wheels are off the ground (Skate 3: the
// absorption of the pump, always).
#include "ground_riding.hpp"

namespace skate3::viewer::skate1 {
namespace ref = skate3::viewer::reference;

struct FootForceSettings {
    float offset{}, landing_time{}, landing_force{}, riding_force{}, body_scalar{};
    // `own`: Skate 1's records (physics_data::PhysicsData::own).
    static FootForceSettings load(const anim::StockCollections& own) {
        const auto f = [&](const char* name) { return own.real("physics_feet", "default", name); };
        return {f("FootForceOffset"), f("LandingForceTime"), f("MaxLandingForce"), f("MinForce"), f("ComDeltaScalar")};
    }
};
struct FootForceInput {
    float time_on_ground{}, balance{}, surface_speed{}; // Skate 3's Processed2752, 2720, 2656
    bool front_wheels_down{}, rear_wheels_down{};       // Processed2472 bits 26 and 27
    ref::V4 up{};                                       // Reckoning1152, this tick's
    ref::V4 body_rise{};                                // the clip's centre of mass minus the deck, now less the tick before; 0 after a reset
};
// Front and rear, laid out as ref::ground::ground_force: force in the world, point on the board.
inline std::array<std::array<float, 8>, 2> foot_forces(const FootForceSettings& s, const FootForceInput& in) {
    const float landed = std::clamp(in.time_on_ground / s.landing_time, 0.f, 1.f);
    const float landing = (1.f - landed) * s.landing_force * (in.balance != 0.f || in.time_on_ground != 0.f ? 1.f : 0.f);
    const float standing = std::fma(in.surface_speed * 0.125f * s.riding_force, landed, landing); // 82190A20
    const auto foot = [&](bool wheels_down, float balance, float offset) {
        const float body = ref::dot3(in.up, in.body_rise) * (wheels_down ? 0.f : s.body_scalar);
        const float weight = balance < 0.f ? 2.f : balance == 0.f ? 1.f : 0.f; // in a manual one foot takes it all
        const float force = -((standing + std::clamp(body, 0.f, 100.f)) * weight); // 8209058C
        return std::array<float, 8>{in.up[0] * force, in.up[1] * force, in.up[2] * force, in.up[3] * force, 0.f, 0.f, offset, 0.f};
    };
    return {foot(in.front_wheels_down, in.balance, s.offset), foot(in.rear_wheels_down, -in.balance, -s.offset)};
}

} // namespace skate3::viewer::skate1
