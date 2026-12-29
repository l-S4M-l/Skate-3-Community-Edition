// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition): Unity's "Crunched" textures (Skater XL maps, research/SKATERXL_MAPS.md) back to DXT blocks with
// Unity's own crunch transcoder (third_party/crunch, zlib licence), at load. unity_bundle.hpp crunch_unpack.
#include "skate3/assets/unity_bundle.hpp"
#include <algorithm>
#include <cstddef>
#include <stdexcept>
// The library checks what it reads with its asserts alone, and a map comes from anybody: a failed one ends the texture.
#define CRND_ASSERT(x) ((x) ? (void)0 : throw std::runtime_error("unity: damaged texture"))
#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable : 4005 4100 4127 4189 4244 4245 4267 4456 4457 4458 4701 4702 4706 4996)
#endif
#include "crn_decomp.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace skate3::assets::unity {

std::optional<CrunchTexture> crunch_unpack(std::span<const std::uint8_t> crn) {
    if (crn.empty() || crn.size() > 0xFFFFFFFFu) return std::nullopt;
    const auto size = static_cast<crnd::uint32>(crn.size());
    crnd::crn_texture_info info;
    info.m_struct_size = sizeof(info);
    if (!crnd::crnd_get_texture_info(crn.data(), size, &info) || info.m_faces != 1 || !info.m_width || !info.m_height) return std::nullopt;
    // the library takes the header at its word: every part it names lies in the data, the levels one after another
    const auto& header = *crnd::crnd_get_header(crn.data(), size);
    const auto inside = [&](std::uint64_t at, std::uint64_t bytes) { return at + bytes <= size; };
    if (info.m_width > kMaxTextureSize || info.m_height > kMaxTextureSize || !info.m_levels ||
        info.m_levels > crnd::utils::compute_max_mips(info.m_width, info.m_height) ||
        !inside(offsetof(crnd::crn_header, m_level_ofs), std::uint64_t{info.m_levels} * 4) || !inside(header.m_tables_ofs, header.m_tables_size))
        return std::nullopt;
    for (const auto* part : {&header.m_color_endpoints, &header.m_color_selectors, &header.m_alpha_endpoints, &header.m_alpha_selectors})
        if (!inside(part->m_ofs, part->m_size)) return std::nullopt;
    for (std::uint32_t level = 0; level < info.m_levels; ++level) {
        const std::uint32_t begin = header.m_level_ofs[level], end = level + 1 < info.m_levels ? std::uint32_t{header.m_level_ofs[level + 1]} : size;
        if (begin >= end) return std::nullopt;
    }
    CrunchTexture out;
    switch (info.m_format) {
    case cCRNFmtDXT1: out.format = CrunchTexture::Format::bc1; break;
    case cCRNFmtDXT5: out.format = CrunchTexture::Format::bc3; break;
    case cCRNFmtDXT5A: out.format = CrunchTexture::Format::bc4; break;
    case cCRNFmtDXN_XY: out.format = CrunchTexture::Format::bc5; break;
    default: return std::nullopt;
    }
    const std::uint32_t block_bytes = crnd::crnd_get_bytes_per_dxt_block(info.m_format);
    try {
        crnd::crn_unpacker unpacker; // (not the library's context calls: this one frees its memory when a CRND_ASSERT throws)
        if (!unpacker.init(crn.data(), size)) return std::nullopt;
        for (std::uint32_t level = 0; level < info.m_levels; ++level) {
            CrunchTexture::Level l;
            l.width = std::max(1u, info.m_width >> level);
            l.height = std::max(1u, info.m_height >> level);
            const std::uint32_t blocks_x = std::max(1u, (l.width + 3) / 4), blocks_y = std::max(1u, (l.height + 3) / 4);
            const std::uint32_t pitch = blocks_x * block_bytes;
            l.blocks.resize(std::size_t{pitch} * blocks_y);
            void* faces[1] = {l.blocks.data()};
            if (!unpacker.unpack_level(faces, static_cast<crnd::uint32>(l.blocks.size()), pitch, level)) return std::nullopt;
            out.levels.push_back(std::move(l));
        }
    } catch (const std::exception&) { return std::nullopt; }
    return out;
}

} // namespace skate3::assets::unity
