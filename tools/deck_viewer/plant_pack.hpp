// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== plants ==== The Plants pack: a plain .sce mod of type "plants" with the new trees, bushes, flowers and grass, as the Clouds pack
// (cloud_pack.hpp):
//
//   info.json        "type": "plants"
//   mod/             plants.bin, rules.txt, <map>.txt, trunks-<map>.txt (viewer/src/grown_plants.hpp)
//
// The game reads the first folder in --plants-dir (the playtest layout: gamedata\plants) whose info.json says "plants", and lists the mod on Game Settings > Mods while
// it is there.
#include <skate3/io/long_path.hpp>
#include <skate3/io/plain_name.hpp>
#include <skate3/modding/mod_manager.hpp>
#include <skate3/render/host_sky.hpp>
#include <skate3/replay/studio/json.hpp>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace skate3::viewer::plant_pack {

struct Pack { modding::ModInfo info; std::filesystem::path folder; };

inline std::optional<Pack> find(const std::vector<std::filesystem::path>& roots) {
    namespace json = skate3::replay::studio::json;
    for (const auto& root : roots) {
        std::error_code ec;
        std::vector<std::filesystem::path> folders;
        for (skate3::io::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) if (skate3::io::plain_name(it->path().filename()) && it->path().filename().native().front() != L'.') folders.push_back(it->path());
        std::sort(folders.begin(), folders.end());
        for (const auto& folder : folders) try {
            if (std::error_code fe; !skate3::io::is_regular_file(folder / "info.json", fe)) continue;
            skate3::io::ifstream in(folder / "info.json", std::ios::binary);
            const auto info = json::parse(std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
            if (!info.is_object() || info.string("type") != "plants") continue;
            Pack p; p.folder = folder / "mod";
            if (std::error_code fe; !skate3::io::is_regular_file(p.folder / "plants.bin", fe)) { std::cout << "PLANTS pack: no mod/plants.bin\n"; continue; }
            p.info.id = info.string("id", "plants");
            if (!skate3::io::single_name(p.info.id)) { std::cout << "PLANTS pack: its id is not a plain name\n"; continue; } // (its picks are kept in a folder of that name)
            p.info.name = info.string("name", "Plants"); p.info.version = info.string("version"); p.info.author = info.string("author"); p.info.description = info.string("description");
            std::cout << "PLANTS pack \"" << p.info.name << "\" " << p.info.version << '\n';
            return p;
        } catch (const std::exception& e) { std::cout << "PLANTS pack: " << e.what() << '\n'; }
    }
    return std::nullopt;
}

// Its page on Game Settings > Mods, and a pick on it (its index among the row's values).
inline std::vector<modding::PackModSetting> rows() {
    const auto percent = [](std::vector<std::string> v, int from, int to, int step) { for (; from <= to; from += step) v.push_back(std::to_string(from) + " %"); return v; };
    return {{"greenery", "Greenery (next load)", {"Low", "Medium", "High", "Ultra"}, 2}, {"distance", "Plant Distance", percent({"Auto"}, 50, 400, 25), 0},
            {"shadow_distance", "Plant Shadow Distance", percent({"Auto"}, 50, 400, 25), 0}, {"wind", "Plant Wind", percent({}, 0, 200, 10), 7}};
}
inline void pick(const std::string& key, int index) {
    auto p = render::host_plants();
    if (key == "greenery") p.greenery = std::clamp(index, 0, 3) + 1;
    else if (key == "distance") p.distance = index > 0 ? .25f + .25f * static_cast<float>(std::min(index, 15)) : 0.f;
    else if (key == "shadow_distance") p.shadow_distance = index > 0 ? .25f + .25f * static_cast<float>(std::min(index, 15)) : 0.f;
    else if (key == "wind") p.wind = .1f * static_cast<float>(std::clamp(index, 0, 20));
    render::set_host_plants(std::move(p));
}
inline modding::PackMod mod(const Pack& p) { modding::PackMod m; m.info = p.info; m.settings = rows(); m.changed = pick; return m; }

// A map's load needs them before the mod manager is up: the saved picks (local/mod-data/<id>/storage.txt), and whether the last game left the mod on (local/mods.txt).
inline void carry_saved(const Pack& p, const std::filesystem::path& data_dir) {
    skate3::io::ifstream f(data_dir / "mod-data" / p.info.id / "storage.txt");
    for (std::string line; std::getline(f, line);)
        for (const auto& s : rows()) if (line.starts_with(s.key + "\tn:")) pick(s.key, std::atoi(line.c_str() + s.key.size() + 3));
}
inline bool saved_on(const Pack& p, const std::filesystem::path& data_dir) {
    skate3::io::ifstream f(data_dir / "mods.txt");
    for (std::string line; std::getline(f, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "off " + p.info.id) return false;
    }
    return true;
}

} // namespace skate3::viewer::plant_pack
