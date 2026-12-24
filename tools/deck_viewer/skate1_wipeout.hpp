#pragma once
// Skate 1's fall (research/SKATE1_PHYSICS.md, "Falling"): WipeoutGround Update 8268E220, ManageRecovery 8268E368,
// UpdatePostPhysics 8268E4D8, SkeletonDrives::UpdateRagdoll 82684468.
// The body goes limp and that is all: no push from the stick, no bail poses, no settling drag, no run-out.
#include "skate3/skate1_drives.hpp"
#include "wipeout.hpp"

namespace skate3::viewer::skate1 {
namespace wo = skate3::viewer::reference::wipeout;
using research::skate1::soft_channel;
using research::skate1::soft_drive;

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

// 8268E368: the button works at once after the body has lain still or after 1.6 s (8211E01C), and the longest fall ends by itself.
// No settling timer, no fade, no two more ticks. 2468 bit 0 and 2472 bit 20 are Skate 1's processed 1316 bits 0x20000000 and 0x00080000.
inline void manage_recovery(wo::State& s, std::uint32_t flags_2468, std::uint32_t flags_2472, const wo::RecoverySettings& settings) {
    s.prevent_manual |= (flags_2468 & 1u) != 0u;
    s.reset_ever |= (flags_2472 & 0x0010'0000u) != 0u;
    s.ever_settled |= s.over;
    s.recovery_eligible |= s.ever_settled || s.time > 1.6f;
    if (((s.recovery_eligible && s.reset_ever) || s.time > settings.maximum_time) && !s.prevent_manual) s.request_teleport = true;
}

} // namespace skate3::viewer::skate1
