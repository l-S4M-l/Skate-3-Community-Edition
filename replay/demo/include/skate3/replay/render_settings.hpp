#pragma once
// ==== demo render ==== the export settings of a render started inside the game (Community Edition, HOST; research/DEMO_FILES.md
// "Version 2"): the video's size, rate, quality, what it shows, sound on / off and file name, on a settings screen of the game's own
// Game Settings movie (host_settings.hpp rows: selectors, a slider, the file name typed through the text entry popup, "Render").
// The videos go to `videos\` beside the game's exe unless the name holds a folder.
#include "skate3/assets/host_settings.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace skate3::replay::demo {

// ==== render layers ==== what the video shows. World, skater or HUD alone: two more videos beside it, the same frames' black and white
// masks of the skater (with his board) and of the HUD.
enum class RenderShow : std::uint8_t { everything, no_hud, world, skater, hud };
inline constexpr std::array<const char*, 5> render_show_names{"Everything", "No HUD", "World Only", "Skater Only", "HUD Only"};
inline constexpr std::array<const char*, 5> render_layer_names{"", "", "world", "skater", "hud"}; // --render-layer, and in the file's name
inline const char* layer_name(RenderShow s) { return render_layer_names[static_cast<std::size_t>(s)]; }
inline bool one_layer(RenderShow s) { return *layer_name(s) != 0; }

// ==== ray tracing ==== (user, 2026-12-29: "get it in the render video thing") a video need not keep up with the game, so it has one step more than the menu
inline constexpr std::array<const char*, 5> render_ray_names{"off", "low", "medium", "high", "ultra"}; // --render-rays

struct RenderChoice {
    std::uint32_t width = 1920, height = 1080;
    std::uint32_t fps = 60;
    int quality = 60;          // 10..100 (video_writer.hpp Settings::quality)
    RenderShow show = RenderShow::everything;
    int rays = -1;             // ==== ray tracing ==== -1 as the game and the edit have it, else render_ray_names (render::host_video_rays)
    bool sound = true;
    std::string name;          // the file's name without ".mp4"; empty: the demo's own name
};

inline const std::vector<std::array<std::uint32_t, 2>>& render_sizes() {
    static const std::vector<std::array<std::uint32_t, 2>> sizes{{1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
    return sizes;
}
inline const std::vector<std::uint32_t>& render_rates() { // (both replay editors' Quick Export offers these too)
    static const std::vector<std::uint32_t> rates{24, 30, 60, 120, 144, 240};
    return rates;
}
// The choice after `now` (`direction` > 0) or before it, round the list's ends.
template <class T>
T step_choice(const std::vector<T>& list, const T& now, int direction) {
    std::size_t i = 0;
    while (i < list.size() && !(list[i] == now)) ++i;
    if (i == list.size()) return list[direction > 0 ? 0 : list.size() - 1];
    return list[(i + list.size() + (direction > 0 ? 1 : list.size() - 1)) % list.size()];
}

// The characters a typed file name keeps (letters, digits, space and - _ . ( ) [ ]), trimmed, without trailing dots or spaces
// (Windows drops them), at most 64 characters, without the ".mp4" it may end with. Empty when nothing is left.
inline std::string clean_video_name(std::string typed) {
    std::string out;
    for (const char c : typed) {
        const auto u = static_cast<unsigned char>(c);
        if (std::isalnum(u) || c == ' ' || c == '-' || c == '_' || c == '.' || c == '(' || c == ')' || c == '[' || c == ']') out += c;
    }
    const auto lower_ends = [&](const char* ext) {
        const std::string e(ext);
        if (out.size() < e.size()) return false;
        for (std::size_t i = 0; i < e.size(); ++i)
            if (std::tolower(static_cast<unsigned char>(out[out.size() - e.size() + i])) != e[i]) return false;
        return true;
    };
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (lower_ends(".mp4")) out.resize(out.size() - 4);
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    if (out.size() > 64) out.resize(64);
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    return out;
}

// The mask beside a one-layer video, `of` "skater" or "hud": "line world.mp4" -> "line skater mask.mp4" (another name keeps all of it).
inline std::filesystem::path mask_path(const std::filesystem::path& video, RenderShow show, const std::string& of) {
    auto base = video.stem().wstring();
    const std::string layer = std::string(" ") + layer_name(show);
    if (base.size() > layer.size() && base.ends_with(std::wstring(layer.begin(), layer.end()))) base.resize(base.size() - layer.size());
    return video.parent_path() / (base + L" " + std::wstring(of.begin(), of.end()) + L" mask" + video.extension().wstring());
}

// The video's path: `<folder>\<name>.mp4`, the demo's own name when none was typed, never over an existing file (" (2)", ...). One layer:
// `<name> world.mp4`, and neither it nor its masks exist yet.
inline std::filesystem::path video_path(const std::filesystem::path& folder, const RenderChoice& c, const std::string& demo_name,
                                        const std::function<bool(const std::filesystem::path&)>& exists) {
    std::string base = clean_video_name(c.name);
    if (base.empty()) base = clean_video_name(demo_name);
    if (base.empty()) base = "demo";
    const std::string end = one_layer(c.show) ? std::string(" ") + layer_name(c.show) + ".mp4" : ".mp4";
    const auto taken = [&](const std::filesystem::path& p) {
        return exists && (exists(p) || (one_layer(c.show) && (exists(mask_path(p, c.show, "skater")) || exists(mask_path(p, c.show, "hud")))));
    };
    auto path = folder / (base + end);
    for (int n = 2; taken(path) && n < 1000; ++n) path = folder / (base + " (" + std::to_string(n) + ")" + end);
    return path;
}

// The settings screen (owner "core:demo", id "render"): `render` runs on the Render row. The rows read and write `c`, which must
// outlive the screen's registration.
// `no_rays`: why this PC has no ray tracing, "" when it has.
inline assets::HostSettingsScreen render_settings_screen(RenderChoice& c, std::function<void()> render, bool listed = false,
                                                         std::function<std::string()> no_rays = {}) {
    assets::HostSettingsScreen s;
    s.owner = "core:demo";
    s.id = "render";
    s.title = "Render Video";
    s.listed = listed;
    assets::HostSettingRow size;
    size.title = "Resolution";
    size.text = [&c] { return std::to_string(c.width) + " x " + std::to_string(c.height); };
    size.change = [&c](int d) { const auto v = step_choice(render_sizes(), std::array<std::uint32_t, 2>{c.width, c.height}, d); c.width = v[0]; c.height = v[1]; };
    s.rows.push_back(size);
    assets::HostSettingRow rate;
    rate.title = "Frame Rate";
    rate.text = [&c] { return std::to_string(c.fps) + " fps"; };
    rate.change = [&c](int d) { c.fps = step_choice(render_rates(), c.fps, d); };
    s.rows.push_back(rate);
    assets::HostSettingRow quality;
    quality.title = "Quality";
    quality.slider = true;
    quality.number = [&c] { return std::clamp(c.quality / 10, 1, 10); };
    quality.change = [&c](int d) { c.quality = std::clamp(c.quality + 10 * d, 10, 100); };
    s.rows.push_back(quality);
    const auto on_off = [](const char* title, bool& flag) {
        assets::HostSettingRow r;
        r.title = title;
        r.text = [&flag] { return std::string(flag ? "On" : "Off"); };
        r.change = [&flag](int) { flag = !flag; };
        return r;
    };
    assets::HostSettingRow show;
    show.title = "Show";
    show.text = [&c] { return std::string(render_show_names[static_cast<std::size_t>(c.show)]); };
    show.change = [&c](int d) { c.show = static_cast<RenderShow>((static_cast<std::size_t>(c.show) + (d > 0 ? 1 : render_show_names.size() - 1)) % render_show_names.size()); };
    s.rows.push_back(show);
    assets::HostSettingRow rays;
    rays.title = "Ray Tracing";
    rays.enabled = [no_rays] { return !no_rays || no_rays().empty(); };
    rays.text = [&c, on = rays.enabled] {
        static constexpr std::array<const char*, 6> names{"As in Game", "Off", "Low", "Medium", "High", "Ultra"};
        return std::string(on() ? names[static_cast<std::size_t>(c.rays + 1)] : "Not Available");
    };
    rays.change = [&c](int d) { c.rays = (c.rays + 1 + (d > 0 ? 1 : 5)) % 6 - 1; };
    s.rows.push_back(rays);
    s.rows.push_back(on_off("Sound", c.sound));
    assets::HostSettingRow name;
    name.title = "File Name";
    name.text = [&c] { return c.name.empty() ? std::string("(the demo's name)") : c.name; };
    name.typed = [&c](const std::string& t) { c.name = clean_video_name(t); };
    name.typed_initial = [&c] { return c.name; };
    name.max_length = 64;
    for (char ch = 'a'; ch <= 'z'; ++ch) name.valid_characters += ch;
    for (char ch = 'A'; ch <= 'Z'; ++ch) name.valid_characters += ch;
    name.valid_characters += "0123456789 -_.()[]";
    s.rows.push_back(name);
    assets::HostSettingRow where;
    where.title = "Videos go to the videos folder beside skate 3.exe";
    where.title_now = [&c] { return std::string(one_layer(c.show) ? "Two mask videos are saved with it: the skater and the HUD" : "Videos go to the videos folder beside skate 3.exe"); };
    where.label = true;
    s.rows.push_back(where);
    assets::HostSettingRow go;
    go.title = "Render";
    go.activate = std::move(render);
    s.rows.push_back(go);
    return s;
}

} // namespace skate3::replay::demo
