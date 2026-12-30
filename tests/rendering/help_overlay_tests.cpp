// SPDX-License-Identifier: GPL-3.0-only
// ==== On Screen Help ==== the Trick Analyser and the Manual Meter leave the screen with the rest of the HUD: PauseMenuHost::frame whole, with the
// real movies and no window or graphics card.
#include "skate3/replay/editor_host.hpp"
#include "../../viewer/examples/park_session.hpp"
#include <cstddef>
#include <iostream>
namespace skate3::viewer {
struct NoViewer : DebugViewer { // what frame() hands to the viewer goes nowhere (never constructed: the real one opens a window)
    void upload_ui_textures(std::span<const assets::SkateTexture>) {}
    void update_ui_texture(std::uint32_t, const assets::SkateTexture&) {}
    void set_ui_frame(const std::vector<render::UiVertex>&, const std::vector<render::UiBatch>&) {}
    void set_screen_blur(const render::ScreenBlur&) {}
    float shader_compile_progress() const { return -1.f; }
    double frames_per_second() const { return 60.0; }
    bool character_pose_ready() const { return true; }
};
} // namespace skate3::viewer
#define DebugViewer NoViewer
#include "../../viewer/examples/pause_menu_host.hpp"
#undef DebugViewer
using namespace skate3;
using assets::HudElement;
static int failed = 0;
static void check(bool value, const std::string& message) { std::cout << (value ? "ok  " : "FAILED  ") << message << std::endl; failed += !value; }

int main() try {
    viewer::host::PauseMenuOptions o;
    o.crossbar_mode = "FreePlay";
    o.game_big_dir = assets::find_cas_game_file("big/db.big").parent_path();
    o.mute_audio = true;
    auto host = viewer::host::PauseMenuHost::load(o);
    if (!host) throw std::runtime_error("front end not loaded");
    alignas(viewer::NoViewer) static std::byte storage[sizeof(viewer::NoViewer)]{};
    auto& viewer = reinterpret_cast<viewer::NoViewer&>(storage);
    bool scene = false; // an intro scene plays (told every frame, as the game does)
    assets::TrickDisplayInput trick;
    trick.available = true;
    trick.line_capacity = 6.f;
    trick.sequence_score = 37;
    trick.localized_trick_name = "Kickflip";
    const auto run = [&](int frames) { // (with a trick up, so that the trick display has something to draw)
        host->trick_display_screen()->publish(trick, {.new_trick = true});
        for (int i = 0; i < frames; ++i) {
            if (scene) host->set_party_nis(true);
            host->frame(viewer, 0, 1.0 / 60.0);
        }
    };
    { // ==== plain words, close game ==== the host's strings are the port's, and Close Game asks over the crossbar: No leaves the menu up, Yes closes it
        check(host->localize_utf8("ID_CROSSBAR_MULTIPLAYER") == "Online", "the tab beside Main reads Online");
        int yes = 0;
        host->toggle();
        run(90);
        host->confirm_close_game([&] { ++yes; });
        run(30);
        check(host->pause_frontend().crossbar_popup_open(), "Close Game asks over the crossbar");
        host->input(assets::FeInput::select);
        run(30);
        check(!yes && host->in_crossbar() && !host->pause_frontend().crossbar_popup_open(), "it opens on No, which leaves the menu up");
        host->confirm_close_game([&] { ++yes; });
        run(30);
        host->input(assets::FeInput::down);
        run(30);
        host->input(assets::FeInput::select);
        run(30);
        check(yes == 1 && !host->in_crossbar(), "Yes closes the menu and tells the game, once");
        run(120);
    }
    const auto on = [](HudElement e) { const auto d = assets::hud_drawn(e); return d && d->now; };
    for (const auto help : {HudElement::trick_analyser, HudElement::manual_meter}) {
        const std::string name(assets::hud_element_info(help).name);
        host->game_settings().trick_analyzer = help == HudElement::trick_analyser;
        host->game_settings().manual_meter = help == HudElement::manual_meter;
        const auto shown = [&](const std::string& when) {
            run(40);
            check(on(help) && on(HudElement::trick_display), name + ": on screen with the trick display " + when);
        };
        const auto hidden = [&](const std::string& when) {
            run(40);
            check(!on(HudElement::trick_display), "the trick display is off " + when);
            check(!on(help), name + ": off with it");
        };
        shown("while skating");
        host->toggle();
        hidden("under the pause menu");
        host->toggle();
        run(120);
        shown("after it");
        check(host->open_end_challenge({assets::EndMissionOption::Continue, assets::EndMissionOption::Unknown, assets::EndMissionOption::Unknown}, true, false), "a won challenge's card opens");
        hidden("under the card");
        host->close_end_screens();
        run(120);
        shown("after the card");
        scene = true;
        hidden("in an intro scene");
        scene = false;
        shown("after the scene");
        host->set_demo_playing(true);
        host->set_replay_hud(false);
        hidden("in a demo watched with its HUD row Off");
        host->set_replay_hud(true);
        shown("with the row On");
        host->set_demo_playing(false);
        if (host->open_party_start(1, 1)) {
            hidden("under Party Play's ready screen");
            host->close_party_start();
            run(120);
            shown("after it");
        } else std::cout << "Party Play's ready screen not checked (no Party Play data)\n";
    }
    return failed != 0;
} catch (const std::exception& e) {
    std::cerr << "FAILED: " << e.what() << '\n';
    return 1;
}
