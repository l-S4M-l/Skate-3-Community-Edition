#pragma once
// Skate 1's fall and how stiff its body is (research/SKATE1_PHYSICS.md, "Falling"): WipeoutGround Update 8268E220, ManageRecovery 8268E368,
// UpdatePostPhysics 8268E4D8, SkeletonDrives::UpdateRagdoll 82684468, BoneDrives::EnableDrive 82685AD8.
// The body goes limp and that is all: no push from the stick, no bail poses, no settling drag, no run-out.
#include "skate3/skater_drives.hpp"
#include "wipeout.hpp"

namespace skate3::viewer::skate1 {
namespace wo = skate3::viewer::reference::wipeout;

inline float time_left(float duration, float time) { return std::clamp((duration - time) / (duration == 0.f ? 1.f : duration), 0.f, 1.f); }

// 82684468: the bones follow the bail clip less and less. bone[0] / bone[1] = the strength at the start and at the end
// (physics_data puts Skate 1's two numbers there); the drive to the root has nothing left at the end.
inline wo::RagdollStrengths fall_strengths(const wo::RagdollDriveSettings& s, float remove_drives_time, float time) {
    const float left = time_left(remove_drives_time, time), weight = left * left * left;
    wo::RagdollStrengths out;
    out.residual = 1.f - weight;
    for (std::size_t part = 1; part < 23; ++part) {
        const float start = s.bone[part][0], end = s.bone[part][1];
        out.bones[part] = {4, {std::fma(start - end, weight, end) * s.strength[0], start * weight * s.strength[1]}};
    }
    return out;
}

// A soft drive (a limb that gives way: collisions, bails; mode 3 and 4). Skate 1 closes `strength` of the gap in each tick and stops the
// rest of the joint's own movement (solver 82B39BA4: min(3600 * strength * dt^2, 1) and min(62.4 * dt, 1) = 1). Skate 3 spreads both
// over many ticks. Its solver does Skate 1's sum for a drive of type 0, which divides by 1 + damping * dt.
inline std::array<std::uint32_t, 4> soft_drive(float strength, float dt) {
    const float closed = std::min(3600.f * strength * dt * dt, 1.f);
    if (!(closed > 0.f)) return {0u, 0u, 0u, 1u};
    return {0u, std::bit_cast<std::uint32_t>((1.f / closed - 1.f) / dt), std::bit_cast<std::uint32_t>(100.f * strength / (dt * dt)), 0u};
}
// The channel's eight words (linear, angular) in mode 3 or 4; a limp joint also holds its place above half strength, half as firmly.
inline std::array<std::uint32_t, 8> soft_channel(unsigned mode, float strength, float dt) {
    const auto angular = soft_drive(strength, dt);
    auto linear = soft_drive(mode == 4 && strength > 0.5f ? strength * 0.5f : 0.f, dt);
    if (linear[3] == 0u) linear[2] = angular[2]; // 1800 * strength, but the full 100 * strength
    std::array<std::uint32_t, 8> out;
    std::copy(linear.begin(), linear.end(), out.begin());
    std::copy(angular.begin(), angular.end(), out.begin() + 4);
    return out;
}

// The fall is over in a tick in which hips and neck are both slow; unlike Skate 3 it is not over for good. WipeoutOverSpeed, WipeoutOverMinTime.
inline bool lies_still(float hips_speed, float neck_speed, float time, float over_speed, float over_time) {
    return hips_speed < over_speed && neck_speed < over_speed && time > over_time;
}
struct FallRecovery {
    bool prevented{}, asked{}, has_lain_still{}, allowed{};
    // True on a tick that asks for the teleport. `prevent`, `ask`: Skate 1's processed 1316 bits 0x20000000 and 0x00080000.
    bool update(bool prevent, bool ask, bool still, float time, float teleport_max_time) {
        prevented |= prevent;
        asked |= ask;
        has_lain_still |= still;
        allowed |= has_lain_still || time > 1.6f; // 8211E01C
        return ((allowed && asked) || time > teleport_max_time) && !prevented;
    }
};

} // namespace skate3::viewer::skate1
