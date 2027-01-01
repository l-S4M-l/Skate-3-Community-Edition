// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== demo mod options ==== the Mods > Other switches that change a run, as a demo keeps them (research/DEMO_FILES.md "Mods > Other"):
// a set of bits. The header's "set mod_options <key,key|->" is what the run started with, "e <tick> mod_options <key,key|->" each
// change. A file without the header's line (before 2026-12-22, or from a TAS project of then): OptionSearch finds what it plays back with.
// ==== plants ==== The new trees' trunks (the Plants pack) are one too: they are solid, and a file without them plays without them.
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace skate3::replay::demo {

namespace mod_option {
inline constexpr unsigned out_of_bounds = 1, no_walls = 2, no_magnetism = 4, plant_trunks = 32; // (8 and 16: online_play.hpp RIDE_OPTIONS)
struct Entry {
    unsigned bit;
    std::string_view key, name; // config.ini's key, the menu row's name
    bool tag = false;           // ==== skater tags ==== its name stands over the skater while it is on
};
inline std::vector<Entry> list{{out_of_bounds, "skate_out_of_bounds", "Skate Out of Bounds"},
                              {no_walls, "no_invisible_walls", "No Invisible Walls"},
                              {no_magnetism, "no_board_magnetism", "No Board Magnetism"},
                              {plant_trunks, "plant_trunks", "Plants' Tree Trunks"}};
// The file's text ("-": none), and back (a key this build does not know is left out).
inline std::string text(unsigned options) {
    std::string out;
    for (const auto& o : list) if (options & o.bit) out.append(out.empty() ? "" : ",").append(o.key);
    return out.empty() ? "-" : out;
}
inline unsigned from_text(std::string_view text) {
    unsigned options = 0;
    while (!text.empty()) {
        const auto comma = text.find(',');
        for (const auto& o : list) if (text.substr(0, comma) == o.key) options |= o.bit;
        text = comma == std::string_view::npos ? std::string_view() : text.substr(comma + 1);
    }
    return options;
}
// ==== skater tags ==== the options of these that have a tag, and the tag's words: "NAME + NAME".
inline unsigned tagged(unsigned options) {
    unsigned out = 0;
    for (const auto& o : list) if (o.tag) out |= options & o.bit;
    return out;
}
inline std::string tag_text(unsigned options) {
    std::string out;
    for (const auto& o : list) if (o.tag && (options & o.bit)) {
        out.append(out.empty() ? "" : " + ");
        for (const char c : o.name) out += c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    }
    return out;
}
// For the player: ", with Skate Out of Bounds, No Invisible Walls on" (none: nothing).
inline std::string with_text(unsigned options) {
    std::string out;
    for (const auto& o : list) if (options & o.bit) out.append(out.empty() ? ", with " : ", ").append(o.name);
    return out.empty() ? out : out + " on";
}
} // namespace mod_option

// An older file's options: it is played with none of them, and where that differs from the recording it is played again from its
// start with the ones that could have made the difference, the fewest first, until a set gives the recorded run or none is left.
class OptionSearch {
public:
    unsigned options() const { return options_; } // what to play with
    // This play differs from the recording at `tick`; `acted`: the options whose rule did something shortly before it. True: play
    // the file again, with the new options(). False: play on, nothing is left to try and this is the set that matched longest.
    bool again(std::uint64_t tick, unsigned acted) {
        using namespace mod_option;
        if (done_) return false;
        if (tick > best_tick_) { best_tick_ = tick; best_ = options_; }
        static constexpr unsigned sets[]{no_walls, out_of_bounds, no_magnetism, no_walls | out_of_bounds, no_walls | no_magnetism,
                                         out_of_bounds | no_magnetism, no_walls | out_of_bounds | no_magnetism};
        played_ |= 1u << options_;
        for (const unsigned set : sets) if ((set & options_) == options_ && !(set & ~(options_ | acted))) found_ |= 1u << set;
        unsigned next = 0;
        for (const unsigned with : {best_, 0u}) // what adds to the best set goes first
            for (const unsigned set : sets) if (!next && (set & with) == with && (((found_ & ~played_) >> set) & 1u)) next = set;
        if (!next) { done_ = true; next = best_; }
        return std::exchange(options_, next) != next;
    }

private:
    unsigned options_ = 0, best_ = 0;
    unsigned found_ = 0, played_ = 0; // bit n = the set n: worth a play, had one
    std::uint64_t best_tick_ = 0;
    bool done_ = false;
};

} // namespace skate3::replay::demo
