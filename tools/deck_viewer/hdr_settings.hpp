#pragma once
// ==== hdr ==== Game Settings > Video Settings > HDR (render/hdr.hpp, research/HDR_OUTPUT.md): the page's rows over the running game's HDR settings. A side bar, so
// the game stays in view while they are set; Peak Brightness shows its test squares for a few seconds after each step.
#include "other_settings.hpp"
#include "skate3/render/hdr.hpp"
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace hdr_settings {
using skate3::render::HdrMode;
using skate3::render::HdrSettings;
using skate3::render::HdrState;

struct Host {
    std::function<HdrSettings()> get;
    std::function<HdrState()> state;
    std::function<void(const HdrSettings&, bool test_squares)> set;                                     // the running game
    std::function<void(const char* key, const std::string& value, const char* description)> keep; // config.ini
};

// The nits to step through, with 0 (Windows' or the screen's own, `automatic` nits now) where that value belongs: a step from it is a small one.
inline std::vector<float> steps(float from, float to, float step, float current, float automatic) {
    std::vector<float> out;
    for (float v = from; v <= to + .5f; v += step) out.push_back(v);
    if (current > 0.f) out = other_settings::with_value(std::move(out), current, .5f);
    out.insert(std::lower_bound(out.begin(), out.end(), automatic - .5f), 0.f);
    return out;
}
inline std::string nits(float value) { return other_settings::number_text(std::round(value)) + " nits"; }

inline skate3::assets::HostSettingsScreen screen(const Host& h) {
    namespace os = other_settings;
    namespace pc = playtest_config;
    skate3::assets::HostSettingsScreen s;
    s.owner = "core:hdr";
    s.id = "hdr";
    s.title = "HDR";
    s.listed = false;
    s.tabs = "Video"; // ==== settings tabs ==== the last tab of the picture's menu (video_settings.hpp, whose first page is the entry)
    s.icon = "hdr";
    s.side_bar = true; // (on a tab: the menu slides to the left edge, and right of it the picture being set shows in clear)
    s.rows.push_back(os::choice_row("HDR", [h] {
            const HdrState now = h.state();
            const std::string on = now.on ? "Auto (On)" : now.screen.enabled ? "Auto (Off)" : "Auto (Windows HDR is Off)";
            return std::vector<std::string>{"Off", now.on ? "On" : "On (Not Available)", on};
        },
        [h] { return static_cast<int>(h.get().mode); },
        [h](int i) {
            HdrSettings v = h.get();
            v.mode = static_cast<HdrMode>(i);
            h.set(v, false);
            h.keep("hdr", pc::format_hdr(i), pc::hdr_description);
        }));
    s.rows.back().icon = "hdr";
    s.rows.back().help = "Clips: turn Windows HDR off";
    const auto own_white = [h] { return skate3::render::hdr_levels({HdrMode::on, 0.f, h.get().peak}, h.state().screen).white; };
    const auto own_peak = [h] { return skate3::render::hdr_levels({HdrMode::on}, h.state().screen).peak; };
    const auto level = [&](const char* title, float HdrSettings::*field, const char* key, const char* description, const char* icon, const char* help, bool squares, auto list, auto label) {
        s.rows.push_back(os::choice_row(title,
            [h, field, list, label] { std::vector<std::string> out; for (const float v : list(h.get().*field)) out.push_back(label(v)); return out; },
            [h, field, list] { return os::index_of(list(h.get().*field), h.get().*field); },
            [h, field, list, key, description, squares](int i) {
                HdrSettings v = h.get();
                v.*field = list(v.*field)[static_cast<std::size_t>(i)];
                h.set(v, squares);
                h.keep(key, os::number_text(v.*field), description);
            }));
        s.rows.back().icon = icon;
        s.rows.back().help = help;
        s.rows.back().enabled = [h] { return h.get().mode != HdrMode::off; };
    };
    level("White Brightness", &HdrSettings::white, "hdr_white", pc::hdr_white_description, "white", "How bright plain white is", false,
          [own_white](float now) { return steps(80.f, skate3::render::hdr_white_max, 20.f, now, own_white()); },
          [own_white](float v) { return v > 0.f ? nits(v) : "Windows (" + nits(own_white()) + ")"; });
    level("Peak Brightness", &HdrSettings::peak, "hdr_peak", pc::hdr_peak_description, "peak", "Raise until the square fades", true,
          [own_peak](float now) { return steps(300.f, 2000.f, 50.f, now, own_peak()); },
          [own_peak](float v) { return v > 0.f ? nits(v) : "Windows (" + nits(own_peak()) + ")"; });
    level("HUD Brightness", &HdrSettings::hud, "hdr_hud", pc::hdr_hud_description, "hud", "HUD and menus against white", false,
          [](float now) { std::vector<float> out; for (float v = skate3::render::hdr_hud_min; v <= 100.f; v += 5.f) out.push_back(v); return os::with_value(std::move(out), now, .5f); },
          [](float v) { return os::number_text(std::round(v)) + "%"; });
    return s;
}
} // namespace hdr_settings
