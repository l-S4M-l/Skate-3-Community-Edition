// SPDX-License-Identifier: GPL-3.0-only
// ==== Classic Look ==== which game each part of the look is drawn from (classic_look.hpp).
#include "skate3/assets/classic_look.hpp"

namespace skate3::assets {

LookNow resolve_look(const ClassicLook& mod, HudGame map, HudGame hud_pick, bool has_skate1, bool has_skate2, bool effects) {
    // Skate 3's where the player has not set that game's files up (each part by itself)
    const auto found = [&](HudGame game) {
        return (game == HudGame::skate1 && !has_skate1) || (game == HudGame::skate2 && !has_skate2) ? HudGame::skate3 : game;
    };
    if (!mod.on) return {hud_pick, map, effects ? found(map) : HudGame::skate3, false};
    const HudGame look = mod.look == LookPick::match_map ? map : static_cast<HudGame>(mod.look);
    const auto part = [&](LookPick pick) { // a row's game
        return found(pick == LookPick::same_as_look ? look : pick == LookPick::off ? HudGame::skate3 : static_cast<HudGame>(pick));
    };
    return {part(mod.hud), part(mod.colours), effects ? part(mod.effects) : HudGame::skate3, effects && mod.effects == LookPick::off, part(mod.camera)};
}

namespace {
struct State {
    ClassicLook mod;
    bool effects = false;
    HudGame map = HudGame::skate3, hud_pick = HudGame::skate3;
    LookNow now;
    std::uint64_t revision = 0;
};
State& state() { static State s; return s; }

void update() {
    auto& s = state();
    // the disc lookup only while the mod runs or the effects are on: off, nothing is looked up that the game would not look up without them
    const bool used = s.mod.on || s.effects;
    const LookNow now = resolve_look(s.mod, s.map, s.hud_pick, used && hud_game_available(HudGame::skate1),
                                     used && hud_game_available(HudGame::skate2), s.effects);
    if (now != s.now) {
        s.now = now;
        ++s.revision;
    }
    set_hud_style(now.hud);
}
} // namespace

void set_classic_look(const ClassicLook& mod) { state().mod = mod; update(); }
void set_classic_effects(bool on) { state().effects = on; update(); }
void set_map_game(HudGame game) { state().map = game; update(); }
void set_hud_style_pick(HudGame game) { state().hud_pick = game; update(); }
const ClassicLook& classic_look() { return state().mod; }
bool classic_effects() { return state().effects; }
HudGame map_game() { return state().map; }
const LookNow& look_now() { return state().now; }
std::uint64_t look_revision() { return state().revision; }

} // namespace skate3::assets
