// SPDX-License-Identifier: GPL-3.0-only
// ==== loading times ==== Edit Skater on the menu host carried from the world (main.cpp), with the real movies and no window, against a host built
// for it: the screen it was picked on is gone when it opens, its intro and its first menus draw the same, vertex for vertex but for the paper's torn
// edges and the highlight's flicker (the movie throws those with Math.random). Then back to the world on that host and in again: the same once more.
// Writes only to its temporary folder.
#include "../../viewer/examples/pause_menu_host.hpp"
#include "skate3/assets/cas_sources.hpp"
#include <cmath>
#include <cstring>
#include <iostream>
using namespace skate3;
using assets::FeInput;
static void check(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); std::cout << "ok  " << message << std::endl; }

int main() try {
    const auto tmp = std::filesystem::temp_directory_path() / "skate3-edit-skater-host-tests";
    std::filesystem::remove_all(tmp);
    viewer::host::PauseMenuOptions o;
    o.game_big_dir = assets::find_cas_game_file("big/db.big").parent_path();
    o.mute_audio = true;
    auto& cas = viewer::host::PauseMenuHost::cas_session();
    cas.profile = nullptr;
    cas.record_path = tmp / "cas" / "record.txt";
    check(cas.ensure_loaded(), "the part database");

    using Frame = std::vector<render::UiVertex>;
    const auto shown = [&](viewer::host::PauseMenuHost& host) { // Edit Skater opened, two seconds on, then down its first menu and into a row
        check(host.open_cas(false) && !host.team_screen()->is_open(), "Edit Skater opens, alone");
        std::vector<Frame> frames;
        for (int i = 0; i < 240; ++i) {
            if (i == 120 || i == 140) host.input(FeInput::down);
            if (i == 160) host.input(FeInput::select);
            cas.shown_revision = cas.revision;
            host.update_for_test(1.0 / 60.0);
            Frame v;
            std::vector<render::UiBatch> b;
            host.create_skater()->render(v, b);
            std::erase_if(v, [](const render::UiVertex& x) { // the torn edges' two colours, #24292D and #BFB59D
                const auto is = [&](int red, int green, int blue) { return std::lround(x.colour[0] * 255.f) == red && std::lround(x.colour[1] * 255.f) == green && std::lround(x.colour[2] * 255.f) == blue; };
                return is(0x24, 0x29, 0x2D) || is(0xBF, 0xB5, 0x9D); });
            for (auto& x : v) x.colour[3] = 1.f; // (the highlight flickers at random)
            frames.push_back(std::move(v));
        }
        return frames;
    };
    auto built = viewer::host::PauseMenuHost::load(o);
    check(built && built->create_skater(), "front end loaded, with Edit Skater");
    const auto before = shown(*built);
    check(!before.back().empty(), "Edit Skater draws");

    auto carried = viewer::host::PauseMenuHost::load(o);
    for (const std::string visit : {"first", "second"}) {
        check(carried->front_end_closed() && carried->open_screen("MyCareerTeam"), "Edit Skaters opens over the world, " + visit + " visit");
        for (int i = 0; i < 120; ++i) carried->update_for_test(1.0 / 60.0);
        check(carried->team_screen()->is_open() && !carried->cas_open(), "it is what is open");
        carried->input(FeInput::select);
        check(carried->take_cas_enter(), "A on Edit Skater asks for the set");
        check(carried->can_reuse_for(o), "the host goes along");
        carried->prepare_mode("Career");
        check(carried->team_screen()->is_open(), "Edit Skaters is still playing its outro");
        const auto after = shown(*carried);
        const auto same = [&](std::size_t built_frame, std::size_t i) {
            return built_frame < before.size() && before[built_frame].size() == after[i].size() &&
                   std::memcmp(before[built_frame].data(), after[i].data(), after[i].size() * sizeof(render::UiVertex)) == 0; };
        for (std::size_t i = 0; i < after.size(); ++i) // (or the frame beside it: the movies step at 30 a second, on either of two of ours)
            if (!same(i, i) && !same(i + 1, i) && !same(i - 1, i))
                throw std::runtime_error("frame " + std::to_string(i) + " differs from the built host's (" + std::to_string(before[i].size()) + " / " + std::to_string(after[i].size()) + " vertices)");
        check(true, std::to_string(before.size()) + " frames drawn the same");
        carried->create_skater()->finish_now();
        check(carried->take_cas_exit() && carried->can_reuse_for(o), "Finish: the host goes back to the world");
        carried->hud_leaderboard_screen()->show(true); // an online game's player list, up as the scene is left
        carried->prepare_mode("Career");
        check(!carried->hud_leaderboard_screen()->showing(), "the player list does not stay up on the carried host");
    }
    // ==== live rename ==== the online server refused a new name: the open card goes back to the one the player keeps
    std::string name = "Typed";
    auto& team = *carried->team_screen();
    team.save_path = tmp / "team.txt";
    carried->online_name = [&] { return name; };
    check(carried->open_screen("MyCareerTeam") && team.player_name == "Typed", "Edit Skaters shows the online name");
    for (int i = 0; i < 120; ++i) carried->update_for_test(1.0 / 60.0);
    name = "Kept";
    carried->update_for_test(1.0 / 60.0);
    check(team.player_name == "Kept" && std::filesystem::exists(team.save_path), "and follows it while it is open, saved");
    std::filesystem::remove_all(tmp);
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAILED: " << e.what() << '\n';
    return 1;
}
