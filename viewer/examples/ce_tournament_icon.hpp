#pragma once

// ==== tournament ==== HOST: the Tournament crossbar row's icon: the PBs row's tile (ce_pbs_icon.hpp) with a bracket of four cut out.

#include "ce_pbs_icon.hpp"

namespace skate3::viewer::host::ce_tournament_icon {

inline constexpr std::uint32_t size = ce_pbs_icon::size;

inline bool in_symbol(float u, float v) {
    constexpr float half = 0.024f;
    const auto across = [&](float from, float to, float y) { return u >= from && u < to && std::abs(v - y) < half; };
    const auto down = [&](float x, float from, float to) { return std::abs(u - x) < half && v >= from - half && v < to + half; };
    for (const float y : {0.23f, 0.41f, 0.59f, 0.77f})
        if (across(0.19f, 0.38f, y)) return true;
    return down(0.38f, 0.23f, 0.41f) || down(0.38f, 0.59f, 0.77f) || across(0.38f, 0.59f, 0.32f) || across(0.38f, 0.59f, 0.68f) ||
           down(0.59f, 0.32f, 0.68f) || across(0.59f, 0.81f, 0.50f);
}

inline assets::SkateTexture make_texture() { return ce_pbs_icon::make_texture("ce:tournament-icon", in_symbol); }

} // namespace skate3::viewer::host::ce_tournament_icon
