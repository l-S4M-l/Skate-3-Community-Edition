#pragma once
// An RGBA8 image for VulkanRenderer::stream_map_texture: B8G8R8A8 (the stream's 8-bit format: R and B trade bytes) with its mips (a box
// filter), by rows over the cores. Pure CPU, any thread: a face / hand tattoo's charts are megabytes and change with every step of the
// sticks, so Edit Skater's worker makes theirs (tools/deck_viewer/cas_live_skater.hpp).
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/xenos_texture.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <execution>
#include <memory>
#include <numeric>
#include <vector>

namespace skate3::render {

inline std::shared_ptr<const assets::GpuTexture> stream_image(const assets::SkateTexture& image) {
    auto gpu = std::make_shared<assets::GpuTexture>();
    gpu->format = assets::GpuTextureFormat::b8g8r8a8;
    gpu->width = image.width;
    gpu->height = image.height;
    const auto rows = [](std::uint32_t count, const auto& row) {
        std::vector<std::uint32_t> y(count);
        std::iota(y.begin(), y.end(), 0u);
        std::for_each(std::execution::par, y.begin(), y.end(), row);
    };
    std::size_t end = 0;
    for (std::uint32_t w = image.width, h = image.height;; w = std::max(1u, w / 2), h = std::max(1u, h / 2)) {
        const std::size_t offset = (end + 15) & ~std::size_t(15), bytes = std::size_t(w) * h * 4;
        gpu->levels.push_back({w, h, offset, bytes});
        end = offset + bytes;
        if (w == 1 && h == 1) break;
    }
    gpu->data.resize(end);
    rows(image.height, [&](std::uint32_t y) {
        const auto* src = image.rgba.data() + std::size_t(y) * image.width * 4;
        auto* dst = gpu->data.data() + std::size_t(y) * image.width * 4;
        for (std::uint32_t x = 0; x < image.width; ++x, src += 4, dst += 4) dst[0] = src[2], dst[1] = src[1], dst[2] = src[0], dst[3] = src[3];
    });
    for (std::size_t level = 1; level < gpu->levels.size(); ++level) {
        const auto from = gpu->levels[level - 1], to = gpu->levels[level];
        rows(to.height, [&](std::uint32_t y) {
            const auto* src = gpu->data.data() + from.offset;
            auto* dst = gpu->data.data() + to.offset + std::size_t(y) * to.width * 4;
            const std::size_t y0 = std::size_t(y * 2) * from.width, y1 = std::size_t(std::min(y * 2 + 1, from.height - 1)) * from.width;
            for (std::uint32_t x = 0; x < to.width; ++x) {
                const std::size_t x0 = x * 2, x1 = std::min(x * 2 + 1, from.width - 1);
                for (std::size_t c = 0; c < 4; ++c)
                    *dst++ = static_cast<std::uint8_t>((src[(y0 + x0) * 4 + c] + src[(y0 + x1) * 4 + c] + src[(y1 + x0) * 4 + c] + src[(y1 + x1) * 4 + c] + 2) / 4);
            }
        });
    }
    return gpu;
}

} // namespace skate3::render
