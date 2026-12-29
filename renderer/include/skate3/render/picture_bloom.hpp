// SPDX-License-Identifier: GPL-3.0-only
// ==== picture bloom ==== (HOST, Community Edition) the Graphics Overhaul's Bloom: its chain of halved pictures and what each one counts
// for (vk_renderer.cpp record_picture_bloom, picture_bloom.frag; research/OVERHAUL_BLOOM.md). No GPU here: tests/rendering/picture_bloom_tests.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace skate3::render {
struct PictureBloomLevel { std::uint32_t width = 1, height = 1; float weight = 0.f; };
struct PictureBloomLevels {
    static constexpr std::size_t most = 10; // (8640 lines, Render Video's 4 x 4K, end at 8)
    std::array<PictureBloomLevel, most> level{};
    std::size_t count = 0;
};
// Level 0 is half the picture, each next one half the one before, down to about eight lines. A level's weight goes by the size its blur has in
// the picture (its texel over the picture's height), not by its number, so the glow is as wide at 720 lines as in a 4K video. The weights add up to 1.
inline PictureBloomLevels picture_bloom_levels(std::uint32_t width, std::uint32_t height) {
    constexpr float falloff = 0.6f; // HOST, by eye: 0 = every width of glow as strong, higher = tighter
    PictureBloomLevels out;
    std::uint32_t w = width, h = height;
    float sum = 0.f;
    do {
        w = std::max(1u, (w + 1) / 2);
        h = std::max(1u, (h + 1) / 2);
        const float lines = static_cast<float>(h), fine = std::min(1.f, 540.f / lines); // (finer than 540 lines: a larger picture's extra levels hardly count)
        const float weight = std::pow(lines, falloff) * fine * fine;                    // ((texel / height)^-falloff)
        out.level[out.count++] = {w, h, weight};
        sum += weight;
    } while (h >= 16 && w >= 2 && out.count < PictureBloomLevels::most);
    for (std::size_t i = 0; i < out.count; ++i) out.level[i].weight /= sum;
    return out;
}
} // namespace skate3::render
