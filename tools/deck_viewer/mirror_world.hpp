// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== mirrored world ==== Mirrored World (HOST, Community Edition; plugins/mirrored-world, docs/MODDING.md): every map as its mirror
// image, left and right swapped, the player's skater as ever. The world's data and the simulation stay as they are:
//   - the finished 3D picture is turned over (renderer record_flip), so what is drawn is the mirror image of what is simulated;
//   - the player's skater and board are drawn from mirrored meshes (assets::mirror_model), so on that picture they read the right way;
//   - the game skates in the other natural stance with the pad's sides swapped (below), so on that picture it is the player's own; the
//     flicks it knows the right stick by are turned over with it, as TU3's were drawn by hand and lean to one side.
// Collision, grind edges, spawns, triggers, lamps, shadows and so on are the normal ones: the picture shows them where they are.
// On or off for a whole map load (main.cpp mirror_world): a demo's own, else the mod's switch, never in an online game.
#include "skate3/anim/input/gesture.hpp"
#include "skate3/io/long_path.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace skate3::viewer::mirrored_world {

inline constexpr const char* mod_id = "mirrored-world";

// A mod's switch as the last game left it (local\mods.txt, modding/src/builtin_mods.cpp save_choices: the mods that are not as they come),
// for what needs it before the mod manager is up: this one for a map load, Custom Logos for the player's skater.
inline bool saved_on(const std::filesystem::path& data_dir, const std::string& id = mod_id, bool by_default = false) {
    io::ifstream f(data_dir / "mods.txt");
    for (std::string line; std::getline(f, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "on " + id) return true;
        if (line == "off " + id) return false;
    }
    return by_default;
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

// The flick that is `name`'s mirror image: what TU3's GestureTrickMapping makes of it in the other stance (Kickflip / Heelflip,
// PopShuvit / FSPopShuvit, ...), the late, one-foot and slide flicks its table does not hold, and the board turned the other way (90 / N90).
inline std::string other_flick(std::string_view name) {
    namespace in = anim::input;
    if (name.starts_with("N90_")) return "90_" + other_flick(name.substr(4));
    if (name.starts_with("90_")) return "N90_" + other_flick(name.substr(3));
    for (const auto& row : in::gesture_mapping_table(in::GestureGroup::Square))
        if (row.gesture == name) return std::string(row.mirrored);
    static constexpr std::array<std::array<std::string_view, 2>, 5> sides{{{"L_F_Kickflip", "L_F_Heelflip"}, {"L_B_Kickflip", "L_B_Heelflip"},
        {"L_FS_Shuvit", "L_BS_Shuvit"}, {"FS_Varial", "BS_Varial"}, {"SlideFs180", "SlideBs180"}}};
    for (const auto& s : sides)
        for (int i = 0; i < 2; ++i)
            if (s[i] == name) return std::string(s[1 - i]);
    return std::string(name); // Fingerflip, FrontFlip, StepForward, ...: no side
}

// The flicks turned over, in their order: the mirrored stick matches the one the player's own stick matches in the normal world.
inline std::vector<anim::input::GesturePattern> flipped_flicks(std::vector<anim::input::GesturePattern> flicks) {
    for (auto& f : flicks) {
        f.name = other_flick(f.name);
        for (auto& p : f.points) p[0] = -p[0];
    }
    return flicks;
}

} // namespace skate3::viewer::mirrored_world
