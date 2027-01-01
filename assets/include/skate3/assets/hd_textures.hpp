// SPDX-License-Identifier: GPL-3.0-only
// ==== HD textures ==== (HOST, Community Edition; research/modding/HD_TEXTURES.md) larger copies of the game's textures from a mod pack
// (an `hd_textures` .sce, launcher/backend/hd_textures.py).
//
// The lock is the TAS lock's file (tas/seal.hpp: AES-256-GCM through Windows' bcrypt), as for the sealed shaders: each picture is sealed
// under   SHA-256("skate 3 community edition hd textures\0" + the shape + the bytes of the game's own texture it stands for)
// so only the player's own game files open it, whatever dump they come from, and there is no secret to keep. A texture the pack does
// not have, one whose bytes differ and a damaged picture all keep the game's own.
//
// A pack file (*.s3hd, little endian): "S3HDTEX1", u32 count, u32 0, u64 list offset, the sealed pictures, then at the list offset (the
// end of the file) count entries {u8 id[8] (tas::key_id), u64 offset, u64 size} sorted by id. A sealed picture's plain text: u32 format
// (GpuTextureFormat), width, height, levels, then the levels as GpuTexture::data holds them (rows as stored).
#pragma once
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/xenos_texture.hpp"
#include "skate3/tas/seal.hpp"

#include <filesystem>
#include <memory>
#include <span>
#include <string>

namespace skate3::assets::hd {

// `original`: as extract_xenos_texture gives it (rows not flipped).
tas::Key texture_key(const GpuTexture& original);
// Of a picture the game lays out itself from a texture (Skate 2's / Skate 1's clothes on Skate 3's skater): RGBA8, rows top-down.
tas::Key picture_key(std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> rgba);
std::string id_text(const tas::Key&); // the key's public id (tas::key_id), 16 hex digits: says nothing of the key

// A 2D block-compressed texture with an empty, laid-out `data` (the builder fills it). Throws for a shape no pack may hold.
GpuTexture blank(GpuTextureFormat, std::uint32_t width, std::uint32_t height, std::uint32_t levels);

// RGBA8, rows top-down, as a pack holds a picture: BC1 (BC3 when its alpha says something) with every level.
GpuTexture encode_picture(std::vector<std::uint8_t> rgba, std::uint32_t width, std::uint32_t height);

// Writes a pack file. Not a pack until finish(). Throws when a picture cannot be sealed or written.
class PackWriter {
public:
    explicit PackWriter(const std::filesystem::path&);
    ~PackWriter();
    void add(const tas::Key&, const GpuTexture& picture); // from any thread; a key's second picture is left out
    std::size_t finish();                                 // the number of pictures
private:
    struct State;
    std::unique_ptr<State> s_;
};

// The packs in play: every <dir>/<mod>/mod/*.s3hd (the first one that has a texture wins), in place of those before. Called before
// anything loads: not while best() runs. An unreadable file is left out with a log line.
void open_packs(const std::filesystem::path& dir);

// The texture to use in place of `original` (as extract_xenos_texture gives it): the pack's picture, else `original` itself. From any thread.
std::shared_ptr<GpuTexture> best(GpuTexture original);
// The same for a picture (picture_key); null when no pack has it.
std::shared_ptr<GpuTexture> best_picture(std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> rgba);

} // namespace skate3::assets::hd
