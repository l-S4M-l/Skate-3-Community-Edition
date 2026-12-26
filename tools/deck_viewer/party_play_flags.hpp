// SPDX-License-Identifier: GPL-3.0-only
// ==== Better Party Play ==== the switches a re-run demo pins (--party-flag KEY=0|1, over the player's own), and how long they last.
#pragma once
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace party_play {

// The pins a party demo's header asks for, as KEY=0|1. `setting(name)`: the header's line, nullptr where it has none. The 1-Up ready
// screens are pinned off for a file recorded before they were there (2026-12-08; after a round reset 2026-12-25): it has no A for them.
template <class Setting>
std::vector<std::string> demo_party_flags(const Setting& setting) {
    std::vector<std::string> out;
    for (const char* key : {"cutscenes", "countdown", "press_a", "barrier_break"})
        if (const std::string* v = setting(std::string("party_") + key)) out.push_back(std::string(key) + "=" + *v);
    for (const char* key : {"ready_1up", "ready_1up_reset"}) {
        const std::string* v = setting(std::string("party_") + key);
        out.push_back(std::string(key) + "=" + (v ? *v : std::string("0")));
    }
    return out;
}

// One load's pins, from its own arguments alone: run_viewer puts them in place of the last load's, so none outlives its demo (an old
// party demo kept every later 1-Up without its ready screens until the game was closed).
inline std::map<std::string, bool> party_pins(int argc, const char* const* argv) {
    std::map<std::string, bool> out;
    for (int i = 3; i + 1 < argc; ++i)
        if (std::string_view(argv[i]) == "--party-flag") {
            const std::string v = argv[++i];
            if (const auto eq = v.find('='); eq != std::string::npos) out[v.substr(0, eq)] = v.substr(eq + 1) != "0";
        }
    return out;
}

} // namespace party_play
