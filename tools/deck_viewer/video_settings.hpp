#pragma once
// ==== video settings ==== Game Settings > Video Settings > Display, Graphics and Frame Rate (HDR beside them: hdr_settings.hpp): the picture's
// config.ini keys, the ones the launcher's Settings > Game lists, as the tabs of one menu like the pause menu (settings_tabs.hpp; HDR the last). main.cpp gives the running
// game's values (Host); a row changes them at once and writes its key. Field of View, Brightness, Frame Rate Cap and VSync came from Mods >
// Other, FPS Counter, Performance Mode, Resolution, Resolution Scale, Anti-Aliasing and Colour Grade from Video Settings itself.
#include "other_settings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace video_settings {

// A new Fullscreen, Resolution or Resolution Scale can leave a picture the player cannot use (or a card without the memory for it): it is
// written to config.ini only once the player says so, else it goes back. HOST: the question comes when no row has changed for
// `ask_after` seconds (a walk along the sizes asks once), the way back `back_after` seconds later.
struct Confirm {
    static constexpr double ask_after = 1.0, back_after = 15.0;
    struct Change { std::string key; std::function<void()> undo, save; };
    std::vector<Change> changes;
    double since = 0.0; // of the last change, or of the question
    bool asked = false;

    Confirm() = default;
    Confirm(const Confirm&) = delete;
    Confirm& operator=(const Confirm&) = delete;
    ~Confirm() { answer(false); } // the scene ends without an answer
    void changed(std::string key, std::function<void()> undo, std::function<void()> save) {
        const auto at = std::find_if(changes.begin(), changes.end(), [&](const Change& c) { return c.key == key; });
        if (at == changes.end()) changes.push_back({std::move(key), std::move(undo), std::move(save)});
        else at->save = std::move(save); // (back goes to the value before the first step)
        since = 0.0;
        asked = false;
    }
    void answer(bool keep) {
        const auto all = std::exchange(changes, {});
        asked = false;
        if (keep) for (const auto& c : all) c.save();
        else for (auto c = all.rbegin(); c != all.rend(); ++c) c->undo();
    }
    // Every frame: true when the question is to be shown now. One closed without an answer (Start) goes back a second after its time.
    bool tick(double seconds) {
        if (changes.empty()) return false;
        since += seconds;
        if (asked) { if (since >= back_after + 1.0) answer(false); return false; }
        if (since < ask_after) return false;
        asked = true;
        since = 0.0;
        return true;
    }
};

template <class T> struct Value { std::function<T()> get; std::function<void(T)> set; }; // the running game's
struct Host {
    Value<bool> fullscreen, vsync, fps_counter, show_low_fps, show_gpu, show_cpu, show_ping, show_packet_loss, performance_mode, colour_grade, classic_effects, motion_blur, gpu_limit_on;
    Value<std::string> resolution, vulkan;                 // as config.ini has them: "native" / "1920x1080"; "auto" / "vulkan_1_3" / "vulkan_1_2"
    Value<int> resolution_scale, fov_percent;
    Value<float> exposure_ev, max_fps, background_fps, gpu_limit;
    Value<std::uint32_t> msaa;                             // the samples asked for
    std::function<std::array<std::uint32_t, 2>()> window;  // its size in pixels
    std::function<std::uint32_t()> msaa_now, msaa_max;     // the renderer's own, the card's most
    std::function<std::string()> vulkan_now;               // what the renderer was made with
    std::function<void(const char* key, const std::string& value, const char* description)> keep; // config.ini
    Confirm* confirm = nullptr;                            // null: kept without a question
};

// left / right walk the values and stop at the ends (as Video Settings' rows did)
template <class T, class Label>
skate3::assets::HostSettingRow list_row(std::string title, std::function<std::vector<T>()> values, std::function<int()> at, std::function<void(T)> set, Label label,
                                        other_settings::Note note = {}) {
    auto row = other_settings::choice_row(std::move(title), [values, label] { std::vector<std::string> out; for (const T& v : values()) out.push_back(label(v)); return out; },
                                          at, [](int) {}, std::move(note));
    row.change = [values, at, set](int direction) {
        const auto all = values();
        const int now = at(), next = std::clamp(now + direction, 0, static_cast<int>(all.size()) - 1);
        if (next != now) set(all[static_cast<std::size_t>(next)]);
    };
    return row;
}
inline std::vector<float> steps(float from, float to, float step) {
    std::vector<float> out;
    for (float v = from; v <= to + step * .5f; v += step) out.push_back(v);
    return out;
}
inline std::string percent_label(float v) { return std::to_string(static_cast<int>(std::lround(v))) + "%"; }

// "native", then the 720 / 900 / 1080 / 1440 / 2160-line sizes at the window's shape; a size the file has that is not among them is the last
inline std::vector<std::string> resolutions(std::array<std::uint32_t, 2> window, const std::string& current) {
    std::vector<std::string> out{"native"};
    if (window[0] && window[1])
        for (const int h : {720, 900, 1080, 1440, 2160}) {
            const int w = static_cast<int>(std::lround(static_cast<double>(h) * window[0] / window[1] * .5)) * 2;
            if (w >= 64 && w <= 16384) out.push_back(std::to_string(w) + "x" + std::to_string(h));
        }
    if (std::find(out.begin(), out.end(), current) == out.end()) out.push_back(current);
    return out;
}
inline std::string resolution_label(const std::string& value, std::array<std::uint32_t, 2> window) {
    const auto size = playtest_config::parse_resolution(value);
    return size ? std::to_string(size->first) + " x " + std::to_string(size->second) : "Native (" + std::to_string(window[0]) + " x " + std::to_string(window[1]) + ")";
}

inline std::vector<skate3::assets::HostSettingsScreen> screens(const Host& h) {
    namespace os = other_settings;
    namespace pc = playtest_config;
    using Screen = skate3::assets::HostSettingsScreen;
    const auto page = [](const char* id, const char* title, const char* icon) {
        Screen s;
        s.owner = "core:video";
        s.id = id;
        s.title = title;
        s.listed = false;
        s.tabs = "Video"; // ==== settings tabs ====
        s.icon = icon;
        return s;
    };
    // an On / Off row of one key
    const auto toggle = [h](const char* title, Value<bool> v, const char* key, const char* description) {
        return os::toggle_row(title, v.get, [h, v, key, description](bool on) { v.set(on); h.keep(key, on ? "on" : "off", description); });
    };
    // a change the player has to confirm (Confirm): at once in the game, in the file when it is kept
    const auto confirmed = [h](const char* key, const char* description, std::function<void()> apply, std::function<void()> undo, std::string value) {
        apply();
        const auto save = [h, key, description, value] { h.keep(key, value, description); };
        if (h.confirm) h.confirm->changed(key, std::move(undo), save);
        else save();
    };

    Screen display = page("display", "Display", "display");
    display.in_video_settings = true; // the one entry in Video Settings' own list: the other pages are its tabs
    display.entry = "Display and Graphics";
    display.rows.push_back(os::toggle_row("Fullscreen", h.fullscreen.get, [h, confirmed](bool on) {
        const bool was = h.fullscreen.get();
        confirmed("fullscreen", pc::fullscreen_description, [&] { h.fullscreen.set(on); }, [h, was] { h.fullscreen.set(was); }, on ? "on" : "off");
    }));
    const auto sizes = [h] { return resolutions(h.window(), h.resolution.get()); };
    display.rows.push_back(list_row<std::string>("Resolution", sizes,
        [h, sizes] { const auto all = sizes(); return static_cast<int>(std::find(all.begin(), all.end(), h.resolution.get()) - all.begin()); },
        [h, confirmed](std::string size) {
            const std::string was = h.resolution.get();
            confirmed("resolution", pc::resolution_description, [&] { h.resolution.set(size); }, [h, was] { h.resolution.set(was); }, size);
        },
        [h](const std::string& size) { return resolution_label(size, h.window()); }));
    // a list of numbers with the file's own value in its place (a hand-edited 73 %)
    const auto number = [](const char* title, std::function<std::vector<float>(float)> values, std::function<float()> get, std::function<void(float)> set, auto label) {
        return list_row<float>(title, [values, get] { return values(get()); }, [values, get] { return os::index_of(values(get()), get()); }, std::move(set), label);
    };
    display.rows.push_back(number("Resolution Scale",
        [](float now) { return os::with_value(steps(pc::resolution_scale_min, pc::resolution_scale_max, pc::resolution_scale_step), now, .5f); },
        [h] { return static_cast<float>(h.resolution_scale.get()); },
        [h, confirmed](float v) {
            const int was = h.resolution_scale.get(), percent = static_cast<int>(std::lround(v));
            confirmed("resolution_scale", pc::resolution_scale_description, [&] { h.resolution_scale.set(percent); }, [h, was] { h.resolution_scale.set(was); }, std::to_string(percent));
        }, percent_label));
    display.rows.push_back(number("Field of View",
        [](float now) { return os::with_value(steps(pc::fov_percent_min, pc::fov_percent_max, pc::fov_percent_step), now, .5f); },
        [h] { return static_cast<float>(h.fov_percent.get()); },
        [h](float v) {
            const int percent = static_cast<int>(std::lround(v));
            h.fov_percent.set(percent);
            h.keep("fov_percent", std::to_string(percent), pc::fov_percent_description);
        }, percent_label));
    display.rows.push_back(number("Brightness", [](float now) { return os::with_value(os::exposure_steps(), now, .005f); }, h.exposure_ev.get,
        [h](float ev) { h.exposure_ev.set(ev); h.keep("exposure_ev", os::number_text(ev), pc::exposure_ev_description); }, os::exposure_label));

    Screen graphics = page("graphics", "Graphics", "graphics");
    graphics.rows.push_back(toggle("Performance Mode", h.performance_mode, "performance_mode", pc::performance_mode_description));
    // Performance Mode draws without it, from the next start on (the renderer is built with its level): greyed out under it
    const auto levels = [h] { return os::msaa_levels(h.msaa_max()); };
    auto aa = list_row<std::uint32_t>("Anti-Aliasing", levels,
        [h, levels] { const auto all = levels(); return static_cast<int>(std::find(all.begin(), all.end(), os::msaa_level(h.msaa.get(), h.msaa_max())) - all.begin()); },
        [h](std::uint32_t level) { h.msaa.set(level); h.keep("msaa", pc::format_msaa(static_cast<int>(level)), pc::msaa_description); }, os::msaa_label,
        [h] { return os::msaa_level(h.msaa.get(), h.msaa_max()) == h.msaa_now() ? std::string() : std::string("next map"); });
    aa.text = [h, text = aa.text] { return h.performance_mode.get() ? h.msaa_now() > 1 ? "Off (next start)" : "Off" : text(); };
    aa.enabled = [h] { return !h.performance_mode.get(); };
    graphics.rows.push_back(std::move(aa));
    graphics.rows.push_back(toggle("Colour Grade", h.colour_grade, "colour_grade", pc::colour_grade_description));
    graphics.rows.push_back(toggle("Classic Effects", h.classic_effects, "classic_effects", pc::classic_effects_description)); // ==== Classic Look ====
    graphics.rows.push_back(toggle("Motion Blur", h.motion_blur, "motion_blur", pc::motion_blur_description)); // ==== motion blur ====
    static const std::vector<std::string> vulkan{"auto", "vulkan_1_3", "vulkan_1_2"};
    graphics.rows.push_back(list_row<std::string>("Vulkan Version", [] { return vulkan; },
        [h] { return static_cast<int>(std::find(vulkan.begin(), vulkan.end(), h.vulkan.get()) - vulkan.begin()); },
        [h](std::string v) { h.vulkan.set(v); h.keep("vulkan", v, pc::vulkan_description); },
        [](const std::string& v) { return std::string(v == "auto" ? "Auto" : v == "vulkan_1_3" ? "Vulkan 1.3" : "Vulkan 1.2"); },
        [h] { return h.vulkan.get() == h.vulkan_now() ? std::string() : std::string("next start"); }));

    Screen counter = page("fps-counter", "FPS Counter", "rate"); // what its line shows, each on its own; opened from Frame Rate
    counter.tabs = "Frame Rate"; // (the menu's title: Frame Rate > FPS Counter)
    counter.rows.push_back(toggle("FPS", h.fps_counter, "fps_counter", pc::fps_counter_description));
    counter.rows.push_back(toggle("1% Low", h.show_low_fps, "show_low_fps", pc::show_low_fps_description));
    counter.rows.push_back(toggle("GPU Usage", h.show_gpu, "show_gpu", pc::show_gpu_description));
    counter.rows.push_back(toggle("CPU Usage", h.show_cpu, "show_cpu", pc::show_cpu_description));
    counter.rows.push_back(toggle("Ping", h.show_ping, "show_ping", pc::show_ping_description));
    counter.rows.push_back(toggle("Packet Loss", h.show_packet_loss, "show_packet_loss", pc::show_packet_loss_description));
    Screen frame_rate = page("frame-rate", "Frame Rate", "rate");
    frame_rate.rows.push_back(number("Frame Rate Cap", os::fps_caps, h.max_fps.get,
        [h](float fps) { h.max_fps.set(fps); h.keep("max_fps", os::number_text(fps), pc::max_fps_description); }, os::fps_label));
    frame_rate.rows.push_back(toggle("VSync", h.vsync, "vsync", pc::vsync_description));
    skate3::assets::HostSettingRow shows; // the six of the page `counter`
    shows.title = "FPS Counter";
    shows.opens = counter.key();
    shows.text = [h] {
        int on = 0;
        for (const auto* v : {&h.fps_counter, &h.show_low_fps, &h.show_gpu, &h.show_cpu, &h.show_ping, &h.show_packet_loss}) on += v->get();
        return on ? std::to_string(on) + " On" : std::string("Off");
    };
    frame_rate.rows.push_back(std::move(shows));
    frame_rate.rows.push_back(number("Background FPS", [](float now) { return os::with_value({0.f, 10.f, 15.f, 30.f, 60.f, 90.f, 120.f}, now, .5f); }, h.background_fps.get,
        [h](float fps) { h.background_fps.set(fps); h.keep("background_fps", os::number_text(fps), pc::background_fps_description); }, os::fps_label));
    // one row for gpu_limit and the launcher's Developer switch gpu_limit_on: a limit picked here is one the game keeps to
    frame_rate.rows.push_back(number("GPU Limit", [](float now) { return os::with_value(steps(10.f, 100.f, 5.f), now, .5f); },
        [h] { return h.gpu_limit_on.get() ? h.gpu_limit.get() : 100.f; },
        [h](float percent) {
            if (!h.gpu_limit_on.get()) { h.gpu_limit_on.set(true); h.keep("gpu_limit_on", "on", pc::gpu_limit_on_description); }
            h.gpu_limit.set(percent);
            h.keep("gpu_limit", os::number_text(percent), pc::gpu_limit_description);
        }, [](float percent) { return percent >= 100.f ? std::string("Off") : percent_label(percent); }));
    // each row's icon and the line under it while it is lit
    const auto dress = [](Screen& s, std::initializer_list<std::pair<const char*, const char*>> words) {
        auto row = s.rows.begin();
        for (const auto& [icon, help] : words) { row->icon = icon; row->help = help; ++row; }
    };
    dress(display, {{"fullscreen", "Fill the whole screen, no window border"}, {"resolution", "The size the game is drawn at"},
                    {"scale", "Over 100% is sharper, under is faster"}, {"fov", "How wide the camera sees"}, {"brightness", "How bright the picture is"}});
    dress(graphics, {{"performance", "Simpler graphics for a slower PC"}, {"aa", "Smooths jagged edges, costs speed"},
                     {"grade", "The map's own colour look"}, {"effects", "Skate 1 and 2's own screen effects"},
                     {"motion", "Smears the world as the camera moves"}, {"vulkan", "Auto, unless the game has trouble"}});
    dress(frame_rate, {{"rate", "The most frames drawn a second"}, {"vsync", "Stops the picture tearing"}, {"counter", "Picks what shows while you play"},
                       {"background", "The cap in another window"}, {"gpu", "Most of the card the game uses"}});
    dress(counter, {{"counter", "Shows the frame rate while you play"},
                    {"counter", "The frame rate when it stutters"}, {"gpu", "How busy the graphics card is"}, {"counter", "How busy the PC's processor is"}, {"counter", "Online: how fast the server answers"}, {"counter", "Online: how much data gets lost"}});
    return {std::move(display), std::move(graphics), std::move(frame_rate), std::move(counter)};
}
} // namespace video_settings
