// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== clouds ==== The Clouds pack: a plain .sce mod of type "clouds" with what the volumetric clouds need and the exe does
// not carry, as the Weather pack (weather_pack.hpp):
//
//   info.json        "type": "clouds"
//   mod/shaders/     clouds_march, clouds_draw, clouds_shadow .frag.spv (SPIR-V; renderer/shaders)
//   mod/textures/    cloud_noise.png (64 x 4096: the 64 slices of a 64 x 64 x 64 volume; tools/clouds/make_noise.py)
//
// The game reads the first folder in --clouds-dir (the playtest layout: gamedata\clouds) whose info.json says "clouds", and lists the mod on Game
// Settings > Mods while it is there.
#include "weather_pack.hpp" // detail::spirv

#include <skate3/modding/mod_manager.hpp>

#include <memory>

namespace skate3::viewer::cloud_pack {

struct Pack {
    std::string id, name, version, author, description;
    std::shared_ptr<const render::HostCloudPack> files;
};

inline std::vector<std::filesystem::path> roots(const std::vector<std::filesystem::path>& given, const std::filesystem::path& exe_dir) {
    if (!given.empty()) return given;
    std::vector<std::filesystem::path> r;
    if (!exe_dir.empty()) r.push_back(exe_dir / "clouds");
    r.push_back(std::filesystem::path("local") / "clouds");
    return r;
}

// nullopt with an empty problem: another kind of folder.
inline std::optional<Pack> read(const std::filesystem::path& folder, std::string& problem) {
    namespace json = skate3::replay::studio::json;
    std::error_code ec;
    if (!skate3::io::is_regular_file(folder / "info.json", ec)) return std::nullopt;
    try {
        skate3::io::ifstream in(folder / "info.json", std::ios::binary);
        const auto info = json::parse(std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
        if (!info.is_object() || info.string("type") != "clouds") return std::nullopt;
        Pack p{info.string("id", "clouds"), info.string("name", "Clouds"), info.string("version"), info.string("author"), info.string("description"), nullptr};
        if (!skate3::io::single_name(p.id)) { problem = "its id is not a plain name"; return std::nullopt; } // (its picks are kept in a folder of that name)
        auto files = std::make_shared<render::HostCloudPack>();
        for (const auto& [file, words] : {std::pair{"clouds_march.frag.spv", &files->march_frag}, std::pair{"clouds_draw.frag.spv", &files->draw_frag},
                                          std::pair{"clouds_shadow.frag.spv", &files->shadow_frag}}) {
            auto read = weather_pack::detail::spirv(folder / "mod" / "shaders" / file);
            if (!read) { problem = std::string("mod/shaders/") + file + " is missing or not SPIR-V"; return std::nullopt; }
            *words = std::move(*read);
        }
        auto noise = skate3::assets::decode_image_file(folder / "mod" / "textures" / "cloud_noise.png");
        if (!noise || noise->width != 64 || noise->height != 4096 || noise->rgba.size() != 64u * 4096u * 4u) { problem = "mod/textures/cloud_noise.png is not a 64 x 4096 picture"; return std::nullopt; }
        files->noise = std::move(noise->rgba);
        p.files = std::move(files);
        return p;
    } catch (const std::exception& e) { problem = e.what(); return std::nullopt; }
}

// Found and read once a process (the first call's folders count).
inline const std::optional<Pack>& load(const std::vector<std::filesystem::path>& folders) {
    static const std::optional<Pack> found = [&]() -> std::optional<Pack> {
        for (const auto& root : folders) {
            std::error_code ec;
            if (root.empty() || !skate3::io::is_directory(root, ec)) continue;
            std::vector<std::filesystem::path> candidates;
            for (skate3::io::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
                if (std::error_code fe; skate3::io::is_directory(it->path(), fe) && skate3::io::plain_name(it->path().filename()) && it->path().filename().native().front() != L'.') candidates.push_back(it->path());
            std::sort(candidates.begin(), candidates.end());
            for (const auto& folder : candidates) {
                std::string problem;
                auto pack = read(folder, problem);
                if (!problem.empty()) std::cout << "CLOUDS pack " << folder.filename().string() << ": " << problem << '\n';
                if (pack) { std::cout << "CLOUDS pack \"" << pack->name << "\" " << pack->version << '\n'; return pack; }
            }
        }
        return std::nullopt;
    }();
    return found;
}

// Its page on Game Settings > Mods, and a pick on it.
inline modding::PackMod mod(const Pack& p) {
    modding::PackMod m;
    m.info.id = p.id; m.info.name = p.name; m.info.version = p.version; m.info.author = p.author; m.info.description = p.description;
    m.settings = {{"cover", "Clouds", {"Few", "Scattered", "Many", "Heavy"}, 1}, {"wind", "Wind", {"Still", "Breeze", "Windy", "Stormy"}, 1}, {"quality", "Quality", {"Low", "Medium", "High"}, 1}};
    return m;
}
inline void pick(render::HostClouds& clouds, const std::string& key, int index) {
    const auto at = static_cast<std::uint32_t>(std::clamp(index, 0, 3));
    if (key == "cover") clouds.cover = std::array{0.25f, 0.4f, 0.55f, 0.75f}[at];
    else if (key == "wind") clouds.wind = std::array{0u, 1u, 2u, 4u}[at];
    else if (key == "quality") clouds.quality = std::min(at, 2u);
}

} // namespace skate3::viewer::cloud_pack
