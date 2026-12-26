#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

namespace skate3::render {

// ==== map sets ==== (research/SHADER_LEAN.md 39) local/cache/map-sets-2.txt: for each map the player was on, everything its shader set is
// compiled from, so that the set can be compiled without the map: the last map's from the first moment of a start (it has the whole load
// to finish), and every other one's in the background after an update of the game or the driver threw the compiled ones away.
// (map-sets.txt, before it, holds the mask alone: the map's programs are known only once it has loaded.)
struct MapSetRecipe {
    std::uint32_t map = 0;                   // a hash of the map's programs (vk_renderer.cpp map_census_key)
    std::uint32_t off = 0;                   // the mask its frames settled on
    std::array<std::uint32_t, 8> programs{}; // the map's programs under that mask
    std::array<std::uint32_t, 5> slim{};     // the programs with a pipeline of their own
    bool operator==(const MapSetRecipe&) const = default;
};
struct MapSetList {
    std::array<double, 2> took_ms{};    // how long the last compile of a map's set / of the whole base set took here (0: none yet)
    std::vector<MapSetRecipe> recipes; // the last map first, one a map
};
inline constexpr std::size_t kMapSetsKept = 12;

// True: the list changed (it is worth writing).
inline bool remember_map_set(MapSetList& list, const MapSetRecipe& recipe) {
    if (!list.recipes.empty() && list.recipes.front() == recipe) return false;
    std::erase_if(list.recipes, [&](const MapSetRecipe& r) { return r.map == recipe.map; });
    list.recipes.insert(list.recipes.begin(), recipe);
    if (list.recipes.size() > kMapSetsKept) list.recipes.resize(kMapSetsKept);
    return true;
}

// "took <set ms> <base ms>", then a line of 15 hex numbers a map. A line that is not whole is passed over.
inline void write_map_sets(std::ostream& out, const MapSetList& list) {
    out << "took " << static_cast<std::uint64_t>(list.took_ms[0]) << ' ' << static_cast<std::uint64_t>(list.took_ms[1]) << '\n' << std::hex;
    for (const auto& r : list.recipes) {
        out << r.map << ' ' << r.off;
        for (const auto word : r.programs) out << ' ' << word;
        for (const auto id : r.slim) out << ' ' << id;
        out << '\n';
    }
}
inline MapSetList read_map_sets(std::istream& in) {
    MapSetList list;
    for (std::string line; std::getline(in, line) && list.recipes.size() < kMapSetsKept;) {
        std::istringstream words(line);
        if (line.starts_with("took ")) {
            std::uint32_t set = 0, base = 0;
            words.ignore(5);
            if (words >> set >> base) list.took_ms = {static_cast<double>(set), static_cast<double>(base)};
            continue;
        }
        MapSetRecipe r;
        words >> std::hex >> r.map >> r.off;
        for (auto& word : r.programs) words >> word;
        for (auto& id : r.slim) words >> id;
        if (words && r.off && std::none_of(list.recipes.begin(), list.recipes.end(), [&](const MapSetRecipe& k) { return k.map == r.map; })) list.recipes.push_back(r);
    }
    return list;
}

} // namespace skate3::render
