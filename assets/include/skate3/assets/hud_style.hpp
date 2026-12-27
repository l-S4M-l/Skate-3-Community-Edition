// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== HUD Style ==== (the HUD Style mod in HUD Options; research/modding/HUD_STYLE.md) which game's HUD the gameplay HUD is: Skate 3's
// own, Skate 2's or Skate 1's. User, 2026-12-09: "insode hud mods add a section to switch between skate 3/2/1 uis, keep the pause menu
// skate 3 just the HUD".
//
// The mod sets the game; the front end host (PauseMenuHost::update_hud_style) builds the HUD screens again from that game's own HUD
// movies, read in place from the player's Skate 2 / Skate 1 front end (data/fe/screens.big of config.ini skate2_data / skate1_data).
// A HUD element that game has no movie for (Skate 3's trick analyser, Skate 1's 1-Up ...) stays Skate 3's. Menus are never changed.
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/skate_map.hpp"
#include "skate3/render/ui.hpp"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

enum class HudGame : int { skate3 = 3, skate2 = 2, skate1 = 1 };

struct HudStyleRequest {
    HudGame game = HudGame::skate3;
    std::uint64_t revision = 0; // bumped on each change
};
const HudStyleRequest& hud_style_request();
void set_hud_style(HudGame); // the revision is bumped here when the game changes

// The player's data of that game is set up (Skate 3: always). Skate 2: config.ini skate2_data or a "skate 2 data\data" folder up the
// tree (find_skate2_data); Skate 1: skate1_data (find_skate1_data).
bool hud_game_available(HudGame);
const char* hud_game_name(HudGame); // "Skate 3", "Skate 2", "Skate 1"

// ==== Classic Look ==== Skate 1's own HUD fonts (data/fonts/*.gfn of its miscboot.big) by the names its movies call them: the typewriter
// letters of its trick names and the condensed ones of its scores. Throws std::runtime_error when one cannot be read.
struct HudFont { std::string name; AptBitmapFont metrics; AptFontLayout layout; SkateTexture atlas; };
std::vector<HudFont> read_skate1_fonts(const std::filesystem::path& data_dir);
// Skate 2's (data/fe/fonts of its miscboot.big, named and scaled by its FontManager's fe_fonts rows, as Skate 3's are). Two names may share a
// picture: the same atlas name then.
std::vector<HudFont> read_skate2_fonts(const std::filesystem::path& data_dir);

// Skate 2 draws its corner HUD pieces as panels turned 11.25 degrees in depth, their outer edge nearer (RECOVERED from its default.xex:
// research/modding/HUD_STYLE.md, "The tilt"); its middle pieces, Skate 1's HUD and Skate 3's are flat. Turns what Skate 2's movie
// `source` drew (the vertices from `first` on, as AptPlayer::render makes them). `edge_offset`: the Screen_EdgeOffset its host gave it.
void tilt_skate2_hud(std::string_view source, std::vector<render::UiVertex>& vertices, std::size_t first, double edge_offset);

} // namespace skate3::assets
