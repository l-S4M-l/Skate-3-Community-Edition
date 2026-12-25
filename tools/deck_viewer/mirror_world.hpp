// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== mirrored world ==== Mirrored World (HOST, Community Edition; plugins/mirrored-world, docs/MODDING.md): every map as its mirror
// image, left and right swapped, the player's skater as ever. The world's data and the simulation stay as they are:
//   - the finished 3D picture is turned over (renderer record_flip), so what is drawn is the mirror image of what is simulated;
//   - the player's skater and board are drawn from mirrored meshes (assets::mirror_model), so on that picture they read the right way;
//   - the game skates in the other natural stance with the pad's sides swapped (below), so on that picture it is the player's own.
// Collision, grind edges, spawns, triggers, lamps, shadows and so on are the normal ones: the picture shows them where they are.
// On or off for a whole map load (main.cpp mirror_world): a demo's own, else the mod's switch, never in an online game.
#include "skate3/io/long_path.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>

namespace skate3::viewer::mirrored_world {

inline constexpr const char* mod_id = "mirrored-world";

// The mod's switch as the last game left it (local\mods.txt, modding/src/builtin_mods.cpp save_choices): a map load needs it before the
// mod manager is up. The mod is off by default, so only a line that switches it on counts.
inline bool saved_on(const std::filesystem::path& data_dir) {
    io::ifstream f(data_dir / "mods.txt");
    for (std::string line; std::getline(f, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == std::string("on ") + mod_id) return true;
    }
    return false;
}

inline std::int16_t flipped(std::int16_t stick) { return stick == -32768 ? std::int16_t{32767} : static_cast<std::int16_t>(-stick); }

// The pad with its sides swapped: both sticks' X, and on the board what belongs to one side of the body: the grabs (LT / RT are the
// left / right hand) and the push (X / A are the left / right foot). On foot those are not sides (sprint, jump).
template <class Pad>
Pad flipped_pad(Pad p, bool on_board) {
    p.left_x = flipped(p.left_x);
    p.right_x = flipped(p.right_x);
    if (on_board) {
        std::swap(p.left_trigger, p.right_trigger);
        constexpr unsigned a = 0x1000, x = 0x4000;
        if (((p.buttons & a) != 0) != ((p.buttons & x) != 0)) p.buttons = static_cast<std::uint16_t>(p.buttons ^ (a | x));
    }
    return p;
}

} // namespace skate3::viewer::mirrored_world
