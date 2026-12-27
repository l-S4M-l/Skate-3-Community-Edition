// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== Classic Look ==== (the Classic Look mod; docs/MODDING.md "Classic Look") which game's HUD, colours and screen effects are drawn:
// the map's own game's, or a picked one's, with that game's camera. User, 2026-12-26: "depending on what map you're on, it will change to that HUD. and the
// color settings that it doesn't already use, and the screen effects".
//
// The mod sets its rows, the game says which game the loaded map is from, HUD Style says its own pick; resolve_look puts them together.
// A game whose files the player has not set up falls back to Skate 3's, each part by itself.
// The screen effects have a switch of their own, Video Settings > Classic Effects (user, 2026-12-27: "add the effects as a toggle in video
// settings"): on, each map gets its own game's, or with the mod the row's; off, Skate 3's everywhere.
#include "skate3/assets/hud_style.hpp"

#include <cstdint>

namespace skate3::assets {

enum class LookPick : int { same_as_look = 0, skate1 = 1, skate2 = 2, skate3 = 3, match_map = 4, off = 5 };

// The mod's rows. `look`: match_map or a game. `hud`, `colours`, `camera`: same_as_look or a game. `effects`: those or off.
struct ClassicLook {
    bool on = false; // the mod runs; off: everything is as without it
    LookPick look = LookPick::match_map, hud = LookPick::same_as_look, colours = LookPick::same_as_look, effects = LookPick::same_as_look;
    LookPick camera = LookPick::same_as_look; // as hud: same_as_look or a game
};

struct LookNow {
    HudGame hud = HudGame::skate3;
    HudGame colours = HudGame::skate3; // the map's own game's while the mod is off (as the game does without it)
    HudGame effects = HudGame::skate3; // skate3: the game's own bloom, as with the switch off
    bool effects_off = false;          // no bloom, lens, grunge or blur
    HudGame camera = HudGame::skate3;  // whose gameplay camera
    bool operator==(const LookNow&) const = default;
};

// `hud_pick`: HUD Style's row, used while Classic Look is off. `has_skate1` / `has_skate2`: hud_game_available. `effects`: the switch.
LookNow resolve_look(const ClassicLook&, HudGame map, HudGame hud_pick, bool has_skate1, bool has_skate2, bool effects);

void set_classic_look(const ClassicLook&); // the mod
void set_classic_effects(bool);            // config.ini classic_effects, Video Settings
void set_map_game(HudGame);                // the game, each time a world loads
void set_hud_style_pick(HudGame);          // HUD Style
const ClassicLook& classic_look();
bool classic_effects();
HudGame map_game();
const LookNow& look_now();                 // resolved; also publishes `hud` through set_hud_style
std::uint64_t look_revision();             // bumped when look_now changes

} // namespace skate3::assets
