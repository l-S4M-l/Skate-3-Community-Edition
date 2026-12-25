#pragma once
// The force of the feet on the board in Skate 1 (research/SKATE1_PHYSICS.md, "Ground"): 8265B390 with 8265B578 (front) and 8265B630 (rear).
// Against Skate 3's 82D931E8: straight along the skater's up of this tick, nothing taken off along the way the board goes; and the part that
// comes from the body is how fast the body rises off the board in the clip, only for a foot whose wheels are off the ground (Skate 3: the
// absorption of the pump, always).
#include "ground_riding.hpp"
#include "skeleton_root.hpp"

namespace skate3::viewer::skate1 {
namespace ref = skate3::viewer::reference;

// SkeletonState::UpdateAnimRecord 826853D8: how far the clip's body is from its board, in the world, by this tick's clip pose and the
// skeleton root of the tick before (Skeleton+13088). How the physical board lies plays no part: a flipping board must not swing it.
inline ref::V4 com_to_deck(const ref::Frame& root, const ref::V4& com, const ref::V4& board) {
    const ref::V4 a = ref::transform_point(root, com), b = ref::transform_point(root, board);
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2], 0.f};
}

// The skeleton root Skate 2 turns it with is one of its own (Skeleton+0x2D40, read at 8298EDD4). Only 82994830 writes it: in the states 100 to 105,
// 701, the grinds, a reset, and in 200 while the board leads (82B5BB1C). In 201, in 200 on the body's own arc, off the board, in a plant and in a
// fall it stays, so the landing tick still has the one of the take-off.
struct Skate2BodyFrame {
    std::optional<ref::Frame> kept; // empty after a reset
    // `state`: the state of the tick that left `root`.
    void tick(const ref::Frame& root, std::uint32_t state, bool on_own_arc) {
        if (!kept || state < 200u || (state == 200u && !on_own_arc) || state / 100u == 4u || state == 701u || state == 702u) kept = root;
    }
};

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
