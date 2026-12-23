#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_set>
#include <vector>

namespace skate3::render {

// ==== non-uniform textures ==== (2026-12-23, research/SHADER_LEAN.md 37) A texture picked by a per-pixel index (textures[nonuniformEXT(id)])
// is read through the sampled image made of it and a sampler, and Vulkan wants the NonUniform decoration on the operand of the read:
// that sampled image (VUID-RuntimeSpirv-subgroupSize-10149). glslang decorates the index and the image but not the OpSampledImage of
// sampler2D(textures[..], samplers[..]), nor the OpImage a texelFetch / textureSize takes out of it: every texture read of the map
// shaders lacked it. Without it a driver may take one pixel's texture for the whole group of pixels. GLSL can only add it through an
// OpCopyObject of the sampled image, which SPIR-V forbids, so it is added here, to the words every module is made from.
// The words with the missing decorations; empty: none missing (use the words as they are).
inline std::vector<std::uint32_t> mark_nonuniform_samples(std::span<const std::uint32_t> words) {
    constexpr std::uint32_t op_decorate = 71, op_sampled_image = 86, op_image = 100, nonuniform = 5300;
    constexpr std::size_t header = 5;
    std::unordered_set<std::uint32_t> marked;
    std::vector<std::uint32_t> missing;
    std::size_t insert_at = 0; // before the first NonUniform decoration
    for (std::size_t at = header; at < words.size();) {
        const std::uint32_t op = words[at] & 0xFFFFu, count = words[at] >> 16;
        if (count == 0 || at + count > words.size()) return {}; // not SPIR-V: left to the driver
        if (op == op_decorate && count == 3 && words[at + 2] == nonuniform) {
            if (!insert_at) insert_at = at;
            marked.insert(words[at + 1]);
        } else if ((op == op_sampled_image && count == 5 && (marked.contains(words[at + 3]) || marked.contains(words[at + 4]))) ||
                   (op == op_image && count == 4 && marked.contains(words[at + 3]))) {
            if (marked.insert(words[at + 2]).second) missing.push_back(words[at + 2]);
        }
        at += count;
    }
    if (missing.empty()) return {};
    std::vector<std::uint32_t> out;
    out.reserve(words.size() + missing.size() * 3);
    out.insert(out.end(), words.begin(), words.begin() + static_cast<std::ptrdiff_t>(insert_at));
    for (const std::uint32_t id : missing) out.insert(out.end(), {(3u << 16) | op_decorate, id, nonuniform});
    out.insert(out.end(), words.begin() + static_cast<std::ptrdiff_t>(insert_at), words.end());
    return out;
}

} // namespace skate3::render
