// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// The sticks of a live tick.
#include <cstdint>

namespace skate3::replay {

// Stick value `v` of a run's tick; `axis` 0..3: left x, left y, right x, right y. Its own inverse. Rest and full tilt stay as they are.
inline std::int16_t live_stick(std::int16_t v, std::uint64_t seed, std::uint64_t tick, unsigned axis) {
    constexpr int step = 512;
    const int size = v < 0 ? -v : v;
    if (!seed || size < step || size >= 32768 - step) return v;
    std::uint64_t x = seed + (tick * 4 + axis) * 0x9E3779B97F4A7C15ull; // (splitmix64)
    x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ x >> 27) * 0x94D049BB133111EBull;
    const int out = size ^ static_cast<int>((x ^ x >> 31) & (step - 1));
    return static_cast<std::int16_t>(v < 0 ? -out : out);
}

} // namespace skate3::replay
