// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== hotkeys ==== HOST: the keyboard keys and controller buttons of play that a player can change (the launcher's Settings > Game >
// Hotkeys). config.ini `hotkeys` holds the changed ones only ("chat:Y pad_restart:RB+X"); everything else has its default. The
// launcher has the same tables (launcher/backend/hotkeys.py; its tests compare them with this file).
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <functional>
#include <sstream>
#include <string>
#include <string_view>

namespace skate3::assets {

enum class Hotkey { free_camera, record_clip, save_last_run, chat, pb_leaderboard, online_games, realistic_window, controller_setup,
                    bounce_pop, frame_cap, brighter, darker,
                    pad_free_camera, pad_restart, pad_watch_next, pad_spawn_on }; // from here on: buttons held together on a controller
inline constexpr auto first_pad_hotkey = static_cast<std::size_t>(Hotkey::pad_free_camera);
struct HotkeyBinding { std::string id; int key; std::string name; }; // its word in config.ini, the Windows virtual key (or the buttons), what texts call it
using Hotkeys = std::array<HotkeyBinding, 16>;                       // in Hotkey's order

inline Hotkeys default_hotkeys() {
    return {{{"free_camera", 0x71, "F2"}, {"record_clip", 0x78, "F9"}, {"save_last_run", 0x79, "F10"}, {"chat", 0x54, "T"},
             {"pb_leaderboard", 0x09, "Tab"}, {"online_games", 0x75, "F6"}, {"realistic_window", 0x7B, "F12"}, {"controller_setup", 0x77, "F8"},
             {"bounce_pop", 0x74, "F5"}, {"frame_cap", 0x72, "F3"}, {"brighter", 0x26, "Up"}, {"darker", 0x28, "Down"},
             {"pad_free_camera", 0x84, "D-pad Left + RS"}, {"pad_restart", 0x101, "LB + D-pad Up"}, {"pad_watch_next", 0x2100, "LB + B"},
             {"pad_spawn_on", 0x4100, "LB + X"}}};
}

// Keys no hotkey can have: the mouse, the modifiers, the keys the game's screens use themselves, and the punctuation keys that are another
// character on another country's keyboard.
inline constexpr std::array fixed_keys{
    0x01, 0x02, 0x04, 0x05, 0x06, 0x08, 0x0D, 0x10, 0x11, 0x12, 0x1B, 0x21, 0x22, 0x24, 0x2C, 0x2D, 0x2E, 0x31, 0x32, 0x33, 0x34, 0x5B, 0x5C, 0x5D,
    0x70, 0x73, 0x76, 0x7A, 0x90, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xBA, 0xBF, 0xC0, 0xDB, 0xDC, 0xDD, 0xDE};

// ==== controller hotkeys ==== The buttons a controller hotkey can have: XInput's wButtons bits, and a bit of ours for each trigger. (Start and
// Back open the game's menus.)
inline constexpr int pad_lb = 0x100, pad_lt = 0x10000, pad_rt = 0x20000;
struct PadButton { std::string_view id; int bit; std::string_view name; };
inline constexpr std::array<PadButton, 14> pad_button_table{{
    {"LB", 0x100, "LB"}, {"RB", 0x200, "RB"}, {"LT", 0x10000, "LT"}, {"RT", 0x20000, "RT"}, {"Up", 0x1, "D-pad Up"}, {"Down", 0x2, "D-pad Down"},
    {"Left", 0x4, "D-pad Left"}, {"Right", 0x8, "D-pad Right"}, {"LS", 0x40, "LS"}, {"RS", 0x80, "RS"}, {"A", 0x1000, "A"}, {"B", 0x2000, "B"},
    {"X", 0x4000, "X"}, {"Y", 0x8000, "Y"}}};

// "LB+Up" -> its buttons; 0 when one of them is none, or when it is one button only (each does something in the game by itself).
inline int pad_buttons(std::string_view text) {
    int bits = 0;
    for (std::size_t at = 0; at <= text.size();) {
        const auto end = std::min(text.find('+', at), text.size());
        const auto b = std::find_if(pad_button_table.begin(), pad_button_table.end(), [&](const PadButton& p) { return p.id == text.substr(at, end - at); });
        if (b == pad_button_table.end()) return 0;
        bits |= b->bit;
        at = end + 1;
    }
    return std::popcount(static_cast<unsigned>(bits)) > 1 ? bits : 0;
}
inline std::string pad_buttons_name(int buttons) {
    std::string out;
    for (const auto& b : pad_button_table) if (buttons & b.bit) (out += out.empty() ? "" : " + ") += b.name;
    return out;
}
// LB opens the game's quick menu: LB with the D-pad, A, B or Y is its marker, music, dropper or reset.
inline constexpr bool pad_quick_menu(int buttons) { return (buttons & pad_lb) && (buttons & 0xB00F); }
// Held together, on the frame the last of them goes down. LB goes first (a B held before LB is the skater's).
inline constexpr bool pad_buttons_pressed(int buttons, int now, int before) {
    return (now & buttons) == buttons && (buttons & ~pad_lb & ~before) != 0;
}
// A controller hotkey whose buttons no other reader may see: `held` = those of them to take out of the pad, each until it is let go
// (LB stays: the quick menu's).
struct PadCombo {
    int before = 0, held = 0;
    bool update(int buttons, int now, bool allowed) {
        const bool pressed = allowed && pad_buttons_pressed(buttons, now, before);
        before = now;
        if (pressed) held = buttons & ~pad_lb;
        held &= now;
        return pressed;
    }
};

// `text` = config.ini's hotkeys, key_code = a key's name -> its virtual key (0: no such key). A word that is no "action:key" and a
// key or buttons the game keeps change nothing; of two actions that one press would set off, the first goes back to its default.
inline Hotkeys parse_hotkeys(std::string_view text, const std::function<int(const std::string&)>& key_code) {
    const Hotkeys defaults = default_hotkeys();
    Hotkeys keys = defaults;
    std::istringstream words{std::string(text)};
    for (std::string word; words >> word;) {
        const auto colon = word.find(':');
        if (colon == std::string::npos) continue;
        const std::string name = word.substr(colon + 1);
        const auto found = std::find_if(keys.begin(), keys.end(), [&](const auto& k) { return k.id == word.substr(0, colon); });
        if (found == keys.end()) continue;
        if (static_cast<std::size_t>(found - keys.begin()) >= first_pad_hotkey) {
            if (const int buttons = pad_buttons(name); buttons && !pad_quick_menu(buttons)) found->key = buttons, found->name = pad_buttons_name(buttons);
            continue;
        }
        const int key = key_code(name);
        if (key <= 0 || key > 0xFF || std::find(fixed_keys.begin(), fixed_keys.end(), key) != fixed_keys.end()) continue;
        found->key = key, found->name = name;
    }
    const auto meet = [&](std::size_t i, std::size_t j) { // (LB+RB sets off with LB+RB+X too)
        const int a = keys[i].key, b = keys[j].key;
        if ((i < first_pad_hotkey) != (j < first_pad_hotkey)) return false;
        return i < first_pad_hotkey ? a == b : (a & b) == a || (a & b) == b;
    };
    const auto shared = [&](std::size_t i) {
        if (keys[i].key == defaults[i].key) return false;
        for (std::size_t j = 0; j < keys.size(); ++j) if (j != i && meet(i, j)) return true;
        return false;
    };
    for (std::size_t i = 0; i < keys.size();) // from the top again after each: an action put back can meet another's new key
        if (shared(i)) { keys[i] = defaults[i]; i = 0; } else ++i;
    return keys;
}

// The keys of this run (main.cpp sets them once, from the first config.ini it reads).
inline Hotkeys& hotkeys() { static Hotkeys keys = default_hotkeys(); return keys; }
inline int hotkey_key(Hotkey h) { return hotkeys()[static_cast<std::size_t>(h)].key; }
inline const std::string& hotkey_name(Hotkey h) { return hotkeys()[static_cast<std::size_t>(h)].name; }

} // namespace skate3::assets
