// ==== Game Settings > Mods > Other ==== Units for other_settings.hpp (the page's widgets, value lists and labels) and config.ini's msaa
// key (read, bad values, the write-back the Anti-Aliasing row does, read back as the next map does).
#include "hdr_settings.hpp"
#include "other_settings.hpp"
#include "video_settings.hpp"
#include "playtest_config.hpp"
#include "perf_readout.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <array>
#include <type_traits>
#include <tuple>

namespace os = other_settings;
namespace pc = playtest_config;
namespace {
unsigned checks{};
void require(bool b, const std::string& message) { ++checks; if (!b) throw std::runtime_error(message); }
std::string lf(std::string s) { std::erase(s, '\r'); return s; }
std::string read_bytes(const std::filesystem::path& p) { std::ifstream in(p, std::ios::binary); std::ostringstream s; s << in.rdbuf(); return s.str(); }
void write_bytes(const std::filesystem::path& p, const std::string& text) { std::ofstream out(p, std::ios::binary | std::ios::trunc); out << text; }
}

int main() {
    const auto dir = std::filesystem::temp_directory_path() / ("skate3_other_settings_tests_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        std::filesystem::create_directories(dir);

        // ---- frame-rate cap: 0 first, a hand-edited value joins the list in its place
        auto caps = os::fps_caps(300.f);
        require(caps.front() == 0.f && caps.size() == 10, "the caps start at off and a listed value adds nothing");
        require(os::fps_label(0.f) == "Off" && os::fps_label(144.f) == "144 FPS", "cap labels");
        caps = os::fps_caps(75.f);
        require(caps.size() == 11 && caps[2] == 60.f && caps[3] == 75.f && caps[4] == 90.f, "75 joins between 60 and 90");
        require(os::index_of(caps, 75.f) == 3 && os::index_of(caps, 0.f) == 0 && os::index_of(caps, 1000.f) == 10, "index_of is the nearest entry");

        // ---- anti-aliasing: the levels up to 8 the GPU takes, a request is a power of two within them
        require((os::msaa_levels(1) == std::vector<std::uint32_t>{1}), "no MSAA on the GPU: only off");
        require((os::msaa_levels(4) == std::vector<std::uint32_t>{1, 2, 4}), "a GPU with 4x");
        require((os::msaa_levels(64) == std::vector<std::uint32_t>{1, 2, 4, 8}), "the menu stops at 8x");
        require(os::msaa_label(1) == "Off" && os::msaa_label(4) == "4x", "msaa labels");
        require(os::msaa_level(4, 8) == 4 && os::msaa_level(6, 8) == 4 && os::msaa_level(16, 8) == 8 && os::msaa_level(8, 4) == 4 &&
                os::msaa_level(0, 8) == 1 && os::msaa_level(2, 1) == 1, "msaa_level: power of two, capped by the GPU and 8");

        { // ---- ==== hdr ==== Video Settings > HDR: every row steps the running game and config.ini together
            using namespace skate3::render;
            HdrSettings now;
            HdrState state{false, {true, 400.f, 1000.f}, {}};
            bool squares = false;
            std::string kept;
            const auto page = hdr_settings::screen({[&] { return now; }, [&] { return state; }, [&](const HdrSettings& s, bool test) { now = s; squares = test; },
                                                    [&](const char* key, const std::string& value, const char* what) { kept = std::string(key) + "=" + value; require(what && *what, "a comment for the file"); }});
            require(page.tabs == "Video" && page.side_bar && !page.in_video_settings && !page.listed && page.rows.size() == 4 && page.rows[0].text() == "Off", "the page opens with HDR off");
            page.rows[0].change(-1);
            require(now.mode == HdrMode::automatic && kept == "hdr=auto" && page.rows[0].text() == "Auto (Off)", "HDR: Auto");
            state.on = true;
            require(page.rows[0].text() == "Auto (On)", "Auto says that it is on");
            require(page.rows[1].text() == "Windows (400 nits)" && page.rows[2].text() == "Windows (1000 nits)" && page.rows[3].text() == "100%", "the automatic levels are named");
            page.rows[1].change(-1);
            require(now.white == 380.f && kept == "hdr_white=380" && !squares && page.rows[1].text() == "380 nits", "White Brightness: a small step from Windows' own");
            page.rows[1].change(1);
            require(now.white == 0.f && kept == "hdr_white=0" && page.rows[1].text() == "Windows (400 nits)", "and back to it");
            page.rows[2].change(-1);
            require(now.peak == 950.f && kept == "hdr_peak=950" && squares, "Peak Brightness shows the test squares");
            state.screen.peak = 5300.f; // a calibration above the list: its own entry comes last
            now.peak = 0.f;
            require(page.rows[2].text() == "Windows (5300 nits)", "the player's Windows HDR Calibration");
            page.rows[2].change(-1);
            require(now.peak == 2000.f, "a step down from it");
            now.peak = 950.f;
            page.rows[3].change(-1);
            require(now.hud == 95.f && kept == "hdr_hud=95" && now.white == 0.f && now.peak == 950.f, "HUD Brightness; the rest stays");
            for (const auto& r : page.rows) require(!r.icon.empty() && !r.help.empty(), r.title + " has its icon and its line");
        }

        // ---- brightness: the Up / Down grid
        const auto steps = os::exposure_steps();
        require(steps.size() == 25 && steps.front() == -3.f && steps.back() == 3.f, "exposure steps -3 to 3 by a quarter");
        require(os::exposure_steps()[os::index_of(steps, 0.f)] == 0.f && os::exposure_label(0.f) == "Default" && os::exposure_label(0.5f) == "+0.5 EV" &&
                os::exposure_label(-1.25f) == "-1.25 EV", "exposure labels");

        // ---- speed wobble / camera shake: x the real game
        require(os::amount_label(0.f) == "Off" && os::amount_label(1.f) == "Normal" && os::amount_label(1.5f) == "150%" && os::amount_label(.25f) == "25%", "amount labels");
        require(os::wobble_strengths(1.f).size() == 8 && os::wobble_strengths(4.f).size() == 9 && os::shake_levels(1.f).size() == 6, "wobble lists");
        require(os::number_text(.5f) == "0.5" && os::number_text(2.f) == "2" && os::number_text(1.5f) == "1.5", "number_text");
        require(os::prompt_labels().size() == 3 && std::string(os::prompt_key(0)) == "auto" && std::string(os::prompt_key(2)) == "playstation", "prompt keys");

        // ---- input delay: off, then 1 ms steps to 500 (config.ini's maximum); a hand-edited fraction joins the list
        auto delays = os::input_delays(0.f);
        require(delays.size() == 501 && delays.front() == 0.f && delays[1] == 1.f && delays[17] == 17.f && delays.back() == pc::input_delay_ms_max,
                "the delays start at off and end at the config maximum");
        require(std::is_sorted(delays.begin(), delays.end()) && std::adjacent_find(delays.begin(), delays.end()) == delays.end(), "the delays rise");
        delays = os::input_delays(40.5f);
        require(delays.size() == 502 && delays[os::index_of(delays, 40.5f)] == 40.5f && delays[os::index_of(delays, 40.5f) - 1] == 40.f, "40.5 ms joins after 40");
        require(os::input_delays(100.f).size() == 501 && os::index_of(os::input_delays(100.f), 100.f) == 100, "a listed delay adds nothing");
        require(os::input_delay_label(0.f) == "Off" && os::input_delay_label(17.f) == "17 ms" && os::input_delay_label(12.5f) == "12.5 ms" &&
                os::input_delay_label(500.f) == "500 ms", "input delay labels");
        float delay = 0.f;
        auto delay_row = os::choice_row("Input Delay",
            [&] { std::vector<std::string> out; for (const float ms : os::input_delays(delay)) out.push_back(os::input_delay_label(ms)); return out; },
            [&] { return os::index_of(os::input_delays(delay), delay); },
            [&](int i) { delay = os::input_delays(delay)[static_cast<std::size_t>(i)]; });
        delay_row.change(1); require(delay == 1.f && delay_row.text() == "1 ms", "right from off is 1 ms");
        delay_row.change(-1); delay_row.change(-1); require(delay == 500.f && delay_row.text() == "500 ms", "left from off wraps to the maximum");

        // ---- the widgets
        bool on = false;
        std::string note;
        auto toggle = os::toggle_row("Online Speed", [&] { return on; }, [&](bool v) { on = v; }, [&] { return note; });
        require(toggle.title == "Online Speed" && toggle.text() == "Off", "toggle shows Off");
        toggle.change(1);
        require(on && toggle.text() == "On", "left / right flips it");
        toggle.change(-1);
        require(!on, "and back");
        note = "next map";
        require(toggle.text() == "Off (next map)", "a pending note follows the value");

        int index = 0;
        const auto names = std::vector<std::string>{"Off", "2x", "4x"};
        auto choice = os::choice_row("Anti-Aliasing", [&] { return names; }, [&] { return index; }, [&](int i) { index = i; });
        require(choice.text() == "Off", "choice shows the entry");
        choice.change(1); require(index == 1 && choice.text() == "2x", "right steps on");
        choice.change(1); choice.change(1); require(index == 0, "right wraps round");
        choice.change(-1); require(index == 2 && choice.text() == "4x", "left wraps round");

        // ---- config.ini's msaa key
        const auto fresh = dir / "fresh.ini";
        auto config = pc::load(fresh);
        require(config.msaa && *config.msaa == 4, "the default file has msaa = 4");
        for (const auto& [text, expected] : std::vector<std::pair<std::string, int>>{{"off", 1}, {"OFF", 1}, {"none", 1}, {"0", 1}, {"1", 1}, {"2", 2}, {"4", 4}, {"8", 8}, {"16", 16}}) {
            const auto file = dir / "value.ini";
            write_bytes(file, "msaa = " + text + "\n");
            config = pc::load(file);
            require(config.msaa && *config.msaa == expected, "msaa = " + text + " reads");
        }
        for (const char* bad : {"3", "x", "32", "-4", "4x", ""}) {
            const auto file = dir / "bad.ini";
            write_bytes(file, std::string("msaa = ") + bad + "\n");
            require(!pc::load(file).msaa, std::string("msaa = ") + bad + " is refused");
        }
        require(pc::format_msaa(1) == "1" && pc::format_msaa(8) == "8", "format_msaa");
        // the row's write-back: a file without the key gets it before the first section; with it, that line only changes
        const auto old = dir / "old.ini";
        write_bytes(old, "max_fps = 300\n[dev]\ndebug_camera = off\n");
        require(pc::save_setting(old, "msaa", pc::format_msaa(1), "Anti-aliasing (MSAA)."), "save a missing key");
        require(read_bytes(old) == "max_fps = 300\n# Anti-aliasing (MSAA).\nmsaa = 1\n\n[dev]\ndebug_camera = off\n", "the key goes above the first section");
        require(pc::save_setting(old, "msaa", pc::format_msaa(8), "Anti-aliasing (MSAA)."), "save over the key");
        require(read_bytes(old) == "max_fps = 300\n# Anti-aliasing (MSAA).\nmsaa = 8\n\n[dev]\ndebug_camera = off\n", "only that line changed");
        config = pc::load(old);
        require(config.msaa && *config.msaa == 8 && config.max_fps && *config.max_fps == 300.f, "read back as the next map reads it");

        // ---- ==== verbose log ==== the default file has it off; the Verbose Logging row's write-back reads back
        require(pc::load(fresh).verbose_log && !*pc::load(fresh).verbose_log, "the default file has verbose_log = off");
        require(pc::save_setting(fresh, "verbose_log", "on", pc::verbose_log_description) && pc::load(fresh).verbose_log == true, "verbose_log on reads back");
        require(pc::save_setting(fresh, "verbose_log", "off", pc::verbose_log_description) && pc::load(fresh).verbose_log == false, "and off again");
        require(pc::save_setting(fresh, "shader_notice", "off", pc::shader_notice_description) && pc::load(fresh).shader_notice == false, "shader_notice off reads back");
        // ---- ==== vulkan 1.2 ==== the default file has it on auto; an unknown word is no choice
        require(pc::load(fresh).vulkan == "auto", "the default file has vulkan = auto");
        require(pc::save_setting(fresh, "vulkan", "vulkan_1_2", pc::vulkan_description) && pc::load(fresh).vulkan == "vulkan_1_2", "vulkan_1_2 reads back");
        require(pc::save_setting(fresh, "vulkan", "1.2", pc::vulkan_description) && !pc::load(fresh).vulkan, "another word is left out");
        // ---- the Input Delay row's write-back: the [dev] line the default file has changes in place and reads back
        require(pc::load(fresh).input_delay_ms && *pc::load(fresh).input_delay_ms == 0.f, "the default file has input_delay_ms = 0");
        const std::string fresh_text = read_bytes(fresh);
        require(pc::save_setting(fresh, "input_delay_ms", os::number_text(40.f), "Input delay."), "save the delay");
        const std::string saved_text = read_bytes(fresh);
        require(saved_text.size() == fresh_text.size() + 1 && saved_text.find("input_delay_ms = 40") != std::string::npos &&
                saved_text.find("input_delay_ms = 0") == std::string::npos, "only the [dev] line changed");
        config = pc::load(fresh);
        require(config.input_delay_ms && *config.input_delay_ms == 40.f, "the next map reads 40 ms");
        require(pc::save_setting(fresh, "input_delay_ms", os::number_text(12.5f), "Input delay.") && pc::load(fresh).input_delay_ms == 12.5f,
                "a fractional delay reads back");

        { // ---- ==== video settings ==== Display, Graphics and Frame Rate: every choice of every row reaches the running game and the file, the row
          // shows what a file says, a walk stops at its ends, and nothing but the row's own line changes
            namespace vs = video_settings;
            const auto ini = dir / "video.ini";
            struct Game { // the running game's values, read from the file as main.cpp does
                bool fullscreen = false, vsync = true, fps_counter = false, show_low_fps = false, show_gpu = false, show_cpu = false, show_ping = false, show_packet_loss = false, performance_mode = false, colour_grade = true, classic_effects = false, motion_blur = false, gpu_limit_on = true;
                std::string resolution = "native", vulkan = "auto";
                int resolution_scale = 100, fov = 100;
                float exposure = 0.f, max_fps = 60.f, background = 30.f, gpu_limit = 100.f;
                std::uint32_t msaa = 4;
                bool operator==(const Game&) const = default;
            } game;
            const auto from_file = [&] {
                const auto c = pc::load(ini);
                Game g;
                g.fullscreen = c.fullscreen.value(); g.vsync = c.vsync.value(); g.fps_counter = c.fps_counter.value(); g.show_low_fps = c.show_low_fps.value(); g.show_gpu = c.show_gpu.value(); g.show_cpu = c.show_cpu.value(); g.show_ping = c.show_ping.value(); g.show_packet_loss = c.show_packet_loss.value(); g.performance_mode = c.performance_mode.value();
                g.colour_grade = c.colour_grade.value(); g.classic_effects = c.classic_effects.value(); g.motion_blur = c.motion_blur.value(); g.gpu_limit_on = c.gpu_limit_on.value(); g.resolution = c.resolution.value(); g.vulkan = c.vulkan.value();
                g.resolution_scale = c.resolution_scale.value(); g.fov = c.fov_percent.value(); g.exposure = c.exposure_ev.value(); g.max_fps = c.max_fps.value();
                g.background = c.background_fps.value(); g.gpu_limit = c.gpu_limit.value(); g.msaa = static_cast<std::uint32_t>(c.msaa.value());
                return g;
            };
            const auto field = [&](auto Game::*m) { using T = std::remove_reference_t<decltype(game.*m)>; return vs::Value<T>{[&game, m] { return game.*m; }, [&game, m](T v) { game.*m = std::move(v); }}; };
            std::array<std::uint32_t, 2> window{2560, 1440};
            std::uint32_t card = 8, renderer = 4;
            vs::Host h;
            h.fullscreen = field(&Game::fullscreen); h.vsync = field(&Game::vsync); h.fps_counter = field(&Game::fps_counter);
            h.show_low_fps = field(&Game::show_low_fps); h.show_gpu = field(&Game::show_gpu); h.show_cpu = field(&Game::show_cpu); h.show_ping = field(&Game::show_ping); h.show_packet_loss = field(&Game::show_packet_loss);
            h.performance_mode = field(&Game::performance_mode); h.colour_grade = field(&Game::colour_grade); h.classic_effects = field(&Game::classic_effects); h.motion_blur = field(&Game::motion_blur); h.gpu_limit_on = field(&Game::gpu_limit_on);
            h.resolution = field(&Game::resolution); h.vulkan = field(&Game::vulkan); h.resolution_scale = field(&Game::resolution_scale);
            h.fov_percent = field(&Game::fov); h.exposure_ev = field(&Game::exposure); h.max_fps = field(&Game::max_fps);
            h.background_fps = field(&Game::background); h.gpu_limit = field(&Game::gpu_limit); h.msaa = field(&Game::msaa);
            h.window = [&] { return window; };
            h.msaa_now = [&] { return renderer; };
            h.msaa_max = [&] { return card; };
            h.vulkan_now = [] { return std::string("auto"); };
            h.keep = [&](const char* key, const std::string& value, const char* what) { require(pc::save_setting(ini, key, value, what), std::string("save ") + key); };
            const auto pages = vs::screens(h);
            const auto row = [&](std::string_view title) -> const skate3::assets::HostSettingRow& {
                for (const auto& page : pages) for (const auto& r : page.rows) if (r.title == title) return r;
                throw std::runtime_error("no row " + std::string(title));
            };
            std::string order;
            for (const auto& page : pages) {
                require(page.tabs == (page.title == "FPS Counter" ? "Frame Rate" : "Video") && !page.icon.empty() && page.in_video_settings == (page.title == "Display") && !page.listed, page.title + " is a tab of the one entry in Video Settings");
                for (const auto& r : page.rows) require(!r.icon.empty() && !r.help.empty(), r.title + " has its icon and its line");
                order += page.title + ":";
                for (const auto& r : page.rows) order += " " + r.title + ",";
            }
            require(order == "Display: Fullscreen, Resolution, Resolution Scale, Field of View, Brightness,"
                             "Graphics: Performance Mode, Anti-Aliasing, Colour Grade, Classic Effects, Motion Blur, Vulkan Version,"
                             "Frame Rate: Frame Rate Cap, VSync, FPS Counter, Background FPS, GPU Limit,"
                             "FPS Counter: FPS, 1% Low, GPU Usage, CPU Usage, Ping, Packet Loss,", "the pages and their rows");
            struct Expected { const char* title; const char* key; const char* start; int choices; const char *first, *last, *first_value, *last_value; };
            for (const auto& e : std::vector<Expected>{
                     {"Resolution", "resolution", "Native (2560 x 1440)", 6, "Native (2560 x 1440)", "3840 x 2160", "native", "3840x2160"},
                     {"Resolution Scale", "resolution_scale", "100%", 31, "50%", "200%", "50", "200"},
                     {"Field of View", "fov_percent", "100%", 13, "70%", "130%", "70", "130"},
                     {"Brightness", "exposure_ev", "Default", 25, "-3 EV", "+3 EV", "-3", "3"},
                     {"Anti-Aliasing", "msaa", "4x", 4, "Off (next map)", "8x (next map)", "1", "8"},
                     {"Vulkan Version", "vulkan", "Auto", 3, "Auto", "Vulkan 1.2 (next start)", "auto", "vulkan_1_2"},
                     {"Frame Rate Cap", "max_fps", "60 FPS", 10, "Off", "500 FPS", "0", "500"},
                     {"Background FPS", "background_fps", "30 FPS", 7, "Off", "120 FPS", "0", "120"},
                     {"GPU Limit", "gpu_limit", "Off", 19, "10%", "Off", "10", "100"}}) {
                std::filesystem::remove(ini);
                game = Game{};
                require(from_file() == game, "the game's default file is what the rows start from");
                const auto& r = row(e.title);
                const std::string before = lf(read_bytes(ini));
                require(r.text() == e.start, std::string(e.title) + " starts at " + e.start + ", got " + r.text());
                for (int i = 0; i < 40; ++i) r.change(-1);
                require(r.text() == e.first, std::string(e.title) + "'s first choice is " + e.first + ", got " + r.text());
                int choices = 1;
                std::string shown = r.text();
                if (before.find("\n" + std::string(e.key) + " = " + e.first_value + "\n") == std::string::npos) require(lf(read_bytes(ini)) != before, "the file changed");
                require(lf(read_bytes(ini)).find("\n" + std::string(e.key) + " = " + e.first_value + "\n") != std::string::npos, std::string(e.key) + " = " + e.first_value);
                for (int i = 0; i < 40; ++i) {
                    r.change(1);
                    if (r.text() == shown) break;
                    shown = r.text();
                    ++choices;
                    const Game file = from_file();
                    require(file == game, std::string(e.title) + " at " + shown + ": the file and the running game agree"); // (and no other key moved)
                }
                require(choices == e.choices && shown == e.last, std::string(e.title) + " has " + std::to_string(choices) + " choices up to " + shown);
                std::string expected = before;
                const std::string line = "\n" + std::string(e.key) + " = ";
                const auto at = expected.find(line) + line.size();
                expected.replace(at, expected.find('\n', at) - at, e.last_value);
                require(lf(read_bytes(ini)) == expected, std::string(e.title) + ": only its own line changed");
            }
            std::filesystem::remove(ini); // the FPS Counter's row: opens its page, says how many of it are on
            game = from_file();
            require(row("FPS Counter").opens == "core:video/fps-counter" && !row("FPS Counter").change && row("FPS Counter").text() == "Off", "FPS Counter opens its own page");
            row("GPU Usage").change(1);
            row("Ping").change(1);
            require(row("FPS Counter").text() == "2 On" && !game.fps_counter, "two on, without the FPS");
            for (const auto& [title, key, on] : std::vector<std::tuple<const char*, const char*, bool>>{{"Fullscreen", "fullscreen", false}, {"VSync", "vsync", true},
                     {"FPS", "fps_counter", false}, {"1% Low", "show_low_fps", false}, {"GPU Usage", "show_gpu", false}, {"CPU Usage", "show_cpu", false}, {"Ping", "show_ping", false}, {"Packet Loss", "show_packet_loss", false},
                     {"Performance Mode", "performance_mode", false}, {"Colour Grade", "colour_grade", true}, {"Classic Effects", "classic_effects", false}, {"Motion Blur", "motion_blur", false}}) {
                std::filesystem::remove(ini);
                game = Game{};
                from_file();
                const auto& r = row(title);
                for (const bool want : {!on, on}) {
                    r.change(1);
                    require(r.text() == (want ? "On" : "Off") && from_file() == game && lf(read_bytes(ini)).find("\n" + std::string(key) + (want ? " = on\n" : " = off\n")) != std::string::npos,
                            std::string(title) + " switches the game and the file");
                }
            }
            // a file someone wrote by hand: the row shows its value, and steps on from there
            game.resolution = "1234x700"; game.resolution_scale = 73; game.max_fps = 75.f; game.background = 24.f; game.gpu_limit = 66.f; game.exposure = .1f;
            require(row("Resolution").text() == "1234 x 700" && row("Resolution Scale").text() == "73%" && row("Frame Rate Cap").text() == "75 FPS" &&
                    row("Background FPS").text() == "24 FPS" && row("GPU Limit").text() == "66%" && row("Brightness").text() == "+0.1 EV", "values no list has are shown as they are");
            row("Resolution Scale").change(1);
            require(game.resolution_scale == 75, "73% steps to 75%");
            // the launcher's Developer switch: off, the row says Off; a limit picked here switches it on
            game.gpu_limit = 70.f; game.gpu_limit_on = false;
            require(row("GPU Limit").text() == "Off", "gpu_limit_on = off: no limit");
            row("GPU Limit").change(-1);
            require(game.gpu_limit_on && game.gpu_limit == 95.f && pc::load(ini).gpu_limit_on == true && pc::load(ini).gpu_limit == 95.f, "a limit picked is one the game keeps to");
            // only what this PC can do; Performance Mode draws without anti-aliasing
            card = 2; game.msaa = 4; renderer = 2;
            require(row("Anti-Aliasing").text() == "2x" && row("Anti-Aliasing").enabled(), "a card with 2x at most shows 2x for a 4x setting");
            row("Anti-Aliasing").change(1);
            require(game.msaa == 4, "and offers no more");
            game.performance_mode = true;
            require(!row("Anti-Aliasing").enabled() && row("Anti-Aliasing").text() == "Off (next start)", "greyed out under Performance Mode");
            renderer = 1;
            require(row("Anti-Aliasing").text() == "Off", "which the next start has");
            window = {1920, 1200};
            require(vs::resolutions(window, "native")[3] == "1728x1080", "the sizes have the window's shape");

            // the question: nothing in the file until Yes; No, B or no answer goes back to the values before the first step
            vs::Confirm confirm;
            h.confirm = &confirm;
            const auto asked = vs::screens(h);
            const auto& display = asked[0].rows;
            std::filesystem::remove(ini);
            game = Game{};
            from_file();
            const std::string untouched = read_bytes(ini);
            const auto step_all = [&] { display[0].change(1); display[1].change(1); display[1].change(1); display[2].change(-1); };
            require(!confirm.tick(5.0), "nothing changed, nothing asked");
            step_all();
            require(game.fullscreen && game.resolution != "native" && game.resolution_scale == 95 && read_bytes(ini) == untouched, "the game has the new picture, the file the old one");
            require(!confirm.tick(.6), "no question while the player still steps");
            display[2].change(-1);
            require(!confirm.tick(.6) && confirm.tick(.6) && !confirm.tick(.6), "asked once, a second after the last step");
            confirm.answer(true);
            require(from_file() == game && game.resolution_scale == 90, "Yes: all of it is in the file");
            const Game kept = game;
            const std::string kept_text = read_bytes(ini);
            step_all();
            confirm.answer(false);
            require(game == kept && read_bytes(ini) == kept_text, "No: back to the kept picture");
            step_all();
            require(confirm.tick(1.1) && !confirm.tick(15.5) && game != kept, "the popup has its 15 seconds");
            confirm.tick(1.0);
            require(game == kept && read_bytes(ini) == kept_text && confirm.changes.empty(), "no answer: back by itself");
            display[3].change(1); // Field of View asks nothing
            require(confirm.changes.empty() && from_file().fov == 105, "the other rows are kept at once");
            // the launcher changed another key meanwhile: a row writes its own line into the file as it is now
            require(pc::save_setting(ini, "vsync", "off", pc::vsync_description), "the launcher's change");
            display[4].change(1);
            require(from_file().vsync == false && from_file().exposure == .25f, "is not overwritten");
        }

        { // ---- ==== 1% Low, GPU Usage, CPU Usage, Ping, Packet Loss ==== the words beside the FPS (perf_readout.hpp)
            PerfReadout line;
            PerfReadout::Totals t{.cpu_idle = 1000, .cpu_all = 2000};
            int reads = 0;
            std::uint8_t shown = 255 & ~PerfReadout::Show::show_low_fps;
            const auto at = [&](double now, double gpu_ms) { return line.frame(now, gpu_ms, shown, [&] { ++reads; return t; }); };
            require(at(100.0, 4.0).empty(), "nothing yet: the use is measured between two readings");
            t.cpu_idle += 75, t.cpu_all += 100;
            require(at(100.2, 40.0).empty() && reads == 1, "a reading stands for half a second");
            require(at(100.5, 60.0) == "GPU 20%   CPU 25%" && reads == 2, "100 ms of the card's work in half a second, and the processor since");
            t.cpu_idle += 101, t.cpu_all += 100; // (the two are read a moment apart)
            require(at(101.0, 0.0) == "CPU 0%", "a card that gives no times has no GPU part");
            t.ping_ms = 34.4, t.sent = 200, t.received = 150; // online, connected for a while
            require(at(101.5, 0.0) == "Ping 34 ms", "online: the ping, the loss after its first five seconds");
            t.sent = 300, t.received = 247;
            require(at(106.0, 0.0) == "Ping 34 ms", "not yet");
            require(at(106.5, 0.0) == "Ping 34 ms   Packet Loss 3%", "3 of the 100 sent since");
            t.sent = 340, t.received = 250;
            require(at(111.5, 0.0) == "Ping 34 ms   Packet Loss 3%", "40 are too few to tell: the last number stays");
            t.sent = 350, t.received = 299;
            require(at(112.0, 0.0) == "Ping 34 ms   Packet Loss 0%", "two late ones of the look before: none lost, not less than none");
            t.sent = 10, t.received = 9; // another connection
            require(at(112.5, 0.0) == "Ping 34 ms", "a new connection starts over");
            t.ping_ms = -1.0;
            require(at(113.0, 0.0).empty(), "offline: no ping, no loss");
            t.cpu_idle += 10, t.cpu_all += 20;
            require(at(200.0, 2.0).empty(), "back on after a while: no use over the time nobody looked");
            require(at(200.5, 900.0) == "GPU 100%", "never more than all of it");
            using Show = PerfReadout::Show; // each on its own
            t.ping_ms = 20.0, t.sent = 100, t.received = 100;
            at(201.0, 50.0);
            t.sent = 200, t.received = 190;
            at(206.0, 50.0);
            double now = 206.0;
            for (const auto& [what, words] : std::vector<std::pair<std::uint8_t, std::string>>{{Show::show_fps, ""}, {Show::show_gpu, "GPU 10%"}, {Show::show_cpu, "CPU 50%"},
                                                                                                {Show::show_ping, "Ping 20 ms"}, {Show::show_packet_loss, "Packet Loss 10%"}}) {
                shown = what;
                t.cpu_idle += 50, t.cpu_all += 100;
                require(at(now += .5, 50.0) == words, std::string("alone: ") + words);
            }
            shown = Show::show_gpu | Show::show_packet_loss;
            require(at(now += .5, 50.0) == "GPU 10%   Packet Loss 10%", "any two");
            shown = Show::show_low_fps;
            PerfReadout low;
            const auto play = [&](double seconds, double took) {
                std::string words;
                for (const double end = now + seconds; now < end;) words = low.frame(now += took, 0.0, shown, [&] { return t; });
                return words;
            };
            require(play(4.0, .01).empty(), "1% Low: not before five seconds of frames");
            require(play(2.0, .01) == "1% Low 100", "an even 100 FPS");
            for (int i = 0; i < 9; ++i) play(.05, .05), play(.1, .01); // 9 frames of 50 ms, in some 800: more than the slowest hundredth
            require(play(1.0, .01) == "1% Low 20", "the stutters alone, where the average still says 95");
            now += 3.0; // a loading screen
            require(play(1.0, .01) == "1% Low 20", "is no frame");
            require(play(11.0, .01) == "1% Low 100", "ten even seconds later they are forgotten");
        }

        std::filesystem::remove_all(dir);
        std::cout << "other_settings_tests: " << checks << " checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::filesystem::remove_all(dir);
        std::cerr << "other_settings_tests FAILED: " << e.what() << "\n";
        return 1;
    }
}
