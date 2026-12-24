#pragma once
// Skate 1's soft drive, for a limb that gives way (research/SKATE1_PHYSICS.md row 47; 82685AD8, solver 82B39818 / 82B39BA4).
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>

namespace skate3::research::skate1 {
// Skate 1 closes `strength` of the gap in each tick and stops the rest of the joint's own movement (min(3600 * strength * dt^2, 1) and
// min(62.4 * dt, 1) = 1). Skate 3 spreads both over many ticks. Its solver does Skate 1's sum for a drive of type 0, which divides by
// 1 + damping * dt. `force`: the drive's greatest push in Skate 1's ticks at full strength.
inline std::array<std::uint32_t, 4> soft_drive(float strength, float dt, float force = 100.f) {
    const float closed = std::min(3600.f * strength * dt * dt, 1.f);
    if (!(closed > 0.f)) return {0u, 0u, 0u, 1u};
    return {0u, std::bit_cast<std::uint32_t>((1.f / closed - 1.f) / dt), std::bit_cast<std::uint32_t>(force * strength / (dt * dt)), 0u};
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
} // namespace skate3::research::skate1
