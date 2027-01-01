#pragma once

#include "skate3/io/long_path.hpp"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace skate3::render {

// ==== lost card ==== (2026-12-23, two testers on RTX 50 cards: the picture went black and the game ended with VkResult -4 within a few
// frames of the first frame drawn with a compiled map shader set, at every start; the base set before it had drawn without fault.
// research/SHADER_LEAN.md 37) The crash guard (vk_renderer.cpp shader_guard_enter) covers the compile alone. When the card is
// lost within kMapSetLossSeconds of the switch to a compiled set, local/cache/map-set-lost.txt keeps `key` (the pipeline cache's name:
// map shaders, card, driver, features) and the set; while it names the same key the game stays on the base set, as SKATE3_MAP_VARIANTS=0
// does. Another driver or another build of the map shaders has another key and tries the sets again (the file goes).
// The window: from the switch to the last frame handed to the card, for Windows may take ten seconds to say that it is lost (GitHub
// issue 44); a loss later than that is not put down to the set.
inline constexpr double kMapSetLossSeconds = 5.0;
inline bool map_set_loss(std::uint32_t set_in_use, double seconds_since_switch) {
    return set_in_use != 0 && seconds_since_switch >= 0.0 && seconds_since_switch < kMapSetLossSeconds;
}

// NVIDIA's RTX 50 cards (the GB20x ids of the GeForce 5090 to 5050, laptops too): map.frag s3_early_mips, constant_id 14.
constexpr bool needs_early_mips(std::uint32_t vendor, std::uint32_t device) { return vendor == 0x10DEu && device >= 0x2B00u && device < 0x3000u; }

inline void write_map_set_loss(const std::filesystem::path& file, std::string_view key, std::uint32_t set) {
    std::error_code ec;
    skate3::io::create_directories(file.parent_path(), ec);
    skate3::io::ofstream out(file);
    out << key << '\n' << std::hex << set << '\n'
        << "the graphics card was lost right after the switch to this map shader set: the base set only, for this card, driver and game build (delete this file to try again)\n";
}

// The set the card was lost with under this key; none: no such file, or one for another key (removed).
inline std::optional<std::uint32_t> read_map_set_loss(const std::filesystem::path& file, std::string_view key) {
    std::string saved, set;
    {
        skate3::io::ifstream in(file);
        if (!in || !std::getline(in, saved)) return std::nullopt;
        std::getline(in, set);
    }
    if (saved == key) return static_cast<std::uint32_t>(std::strtoul(set.c_str(), nullptr, 16));
    std::error_code ec;
    skate3::io::remove(file, ec);
    return std::nullopt;
}

} // namespace skate3::render
