// SPDX-License-Identifier: GPL-3.0-only
// ==== HUD Style ==== the HUD game the mod asks for (hud_style.hpp).
#include "skate3/assets/hud_style.hpp"
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_world.hpp"
#include <algorithm>
#include <optional>

namespace skate3::assets {
namespace {
HudStyleRequest& state() { static HudStyleRequest s; return s; }
} // namespace

const HudStyleRequest& hud_style_request() { return state(); }
void set_hud_style(HudGame game) {
    auto& s = state();
    if (s.game == game) return;
    s.game = game;
    ++s.revision;
}

bool hud_game_available(HudGame game) {
    // looked up once (Skate 1's disc image is mounted by the lookup)
    static std::optional<bool> skate2, skate1;
    switch (game) {
    case HudGame::skate2:
        if (!skate2) skate2 = find_skate2_data().has_value();
        return *skate2;
    case HudGame::skate1:
        if (!skate1) skate1 = find_skate1_data().has_value();
        return *skate1;
    default: return true;
    }
}

const char* hud_game_name(HudGame game) {
    switch (game) {
    case HudGame::skate2: return "Skate 2";
    case HudGame::skate1: return "Skate 1";
    default: return "Skate 3";
    }
}

void tilt_skate2_hud(std::string_view source, std::vector<render::UiVertex>& vertices, std::size_t first, double edge_offset) {
    static constexpr std::string_view left[] = {"hud2/trickdisplay2.apt", "hud2/hudabd.apt", "hud2/hud_online_eventlog2.apt"};
    static constexpr std::string_view right[] = {"hud2/hudobjective2.apt", "hud2/leaderboardhud.apt", "hud2/hudtutorial.apt", "hud2/dpo.apt",
                                                 "hud2/hudonlinevoting.apt"};
    const auto is = [&](std::string_view movie) { return source.ends_with(movie); };
    const float side = std::ranges::any_of(left, is) ? 1.f : std::ranges::any_of(right, is) ? -1.f : 0.f;
    if (side == 0.f) return;
    const float x_scale = render::frame_x_scale(apt_screen());
    // HOST: on a screen wider than 16:9 the movie moves itself out by a negative offset (left ones add it, right ones take it away); it is
    // turned where a 16:9 screen has it, or the outer edge would come too near and leave the screen.
    const float moved = side * std::min(0.f, static_cast<float>(edge_offset));
    for (std::size_t i = first; i < vertices.size(); ++i) {
        auto& v = vertices[i];
        const float x = v.position[0] / x_scale * 640.f - moved;                  // stage units from the middle
        const float distance = std::max(624.f + side * .19509032f * x, 1.f);      // sin 11.25; never behind the eye
        const float shrink = 540.f / distance;
        v.position[0] = (x * .98078528f * shrink + moved) / 640.f * x_scale;       // cos 11.25
        v.position[1] *= shrink;
        v.w = distance / 624.f;
    }
}

} // namespace skate3::assets
