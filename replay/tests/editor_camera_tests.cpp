// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/pause_submenus.hpp"
#include "skate3/replay/editor_screen.hpp"
#include "skate3/replay/studio/bundle.hpp"
#include "skate3/replay/studio/studio_screen.hpp"

#include <algorithm>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

using namespace skate3;

namespace {
std::shared_ptr<const assets::AptMovieContext> test_movie() {
    auto asset = std::make_shared<assets::AptAsset>();
    asset->width = 1280;
    asset->height = 720;
    asset->milliseconds_per_frame = 33;
    auto& root = asset->characters.emplace_back().emplace();
    root.kind = assets::AptCharacter::Kind::sprite;
    root.frames.emplace_back();
    auto movie = std::make_shared<assets::AptMovieContext>();
    movie->asset = asset;
    return movie;
}

void expect(bool value, const char* detail) {
    if (!value) throw std::runtime_error(detail);
}

void check_advanced_free(double duration) {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = duration;
    model.avatars = [](double) { return replay::Avatars{{-4.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}}; };
    assets::ConfirmPopup popup(movie);
    replay::EditorScreen editor(movie, model, true);
    editor.popup_screen = &popup;
    editor.open();
    const auto press = [&](replay::Pad pad) {
        editor.pad(pad, 0.1);
        editor.pad({}, 0.1);
    };
    const auto select = [&] { press({.buttons = 0x1000}); };
    const auto step_back = [&] { press({.rx = -32767}); };
    const auto answer = [&](int choice) {
        const auto chosen = popup.chosen;
        expect(bool(chosen), "confirmation callback was registered");
        popup.close();
        popup.update(1.0);
        chosen(choice);
    };

    select(); // enter the edit timeline
    step_back();
    select(); // open the picker on the clip's camera: the Game Camera (the editor opens on it: user 2026-12-20)
    for (int i = 0; i < 4; ++i) press({.buttons = 0x0002}); // Game (edit index 2) down to Advanced Free Camera (6)
    select();
    expect(!popup.is_open(), "an unedited Game Camera clip is replaced without asking (check_camera_overwrite)");
    expect(editor.take().camera.count() == 2, "Advanced Free Camera created a shared key");
    select(); // commit
    for (const auto& interval : editor.take().camera.intervals)
        expect(replay::camera_type(interval.selectors) == replay::CameraType::free, "both sides of the key use Free Camera");
    const double first_key = editor.take().param;

    step_back();
    expect(std::abs((first_key - editor.take().param) * duration * 30.0 - 1.0) < 1e-6,
           "right-stick step moves one source frame");
    select(); // the picker starts on Advanced Free Camera
    select(); // put another key in the same clip
    expect(!popup.is_open(), "adding a second Advanced Free key did not ask to replace the camera");
    expect(editor.take().camera.count() == 3, "one-frame spacing created a second key");
    select();
    const auto& channel = editor.take().camera;
    expect(!channel.hard_cut_after(0) && !channel.hard_cut_after(1), "both keys are in the same clip");
    for (const auto& interval : channel.intervals)
        expect(replay::camera_type(interval.selectors) == replay::CameraType::free, "the second key preserves the clip's camera");

    // A real camera change still prompts, and declining leaves both keys.
    step_back();
    select();
    press({.buttons = 0x0002}); // Advanced Free wraps to Follow
    select();
    expect(popup.is_open(), "switching cameras with keys requires confirmation");
    answer(0);
    expect(channel.count() == 3, "declining a camera change preserves both keys");
}
// (user 2026-12-18: "the anagalog stick doesnt work to move only the dpad does" in the X menu) over the editor, a popup / the help
// moves with the left stick as with the D-pad (FE keys 12..15), repeating while held
struct SpyScreen final : assets::RetailScreen {
    explicit SpyScreen(std::shared_ptr<const assets::AptMovieContext> m) : RetailScreen(std::move(m), "Spy", {}) {
        waits_for_intro_ = false; // (the test movie never calls IntroComplete)
    }
    std::vector<assets::FeInput> got;
protected:
    bool on_input(assets::FeInput in) override { got.push_back(in); return false; }
};

void check_stick_in_popups() {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = 5.0;
    SpyScreen help(movie);
    replay::EditorScreen editor(movie, model, true);
    editor.help_screen = &help;
    editor.open();
    help.open();
    help.update(1.0);
    editor.pad({.ly = -32767}, 0.1);
    expect(help.got == std::vector{assets::FeInput::down}, "the left stick pushed down moves down once");
    editor.pad({}, 0.1);
    editor.pad({.buttons = 0x0001}, 0.1);
    expect(help.got.size() == 2 && help.got[1] == assets::FeInput::up, "the D-pad still moves");
    for (int i = 0; i < 4; ++i) editor.pad({.buttons = 0x0001}, 0.1);
    expect(help.got.size() >= 3 && help.got.back() == assets::FeInput::up, "held, it repeats");
}

// HOST (user 2026-12-19: "make it so the triggers scrubbing in replay editor is based on tickspeed"): LT held 2 s at full pull scrubs
// at most 3 s of footage a second (a 120 s take: ~5.8 s with the ramp up), a short take as TU3 (0.005 of it a tick: a 5 s take ~2.9 s);
// the same at 30 and 240 frames a second.
double scrubbed_seconds(double duration, double fps) {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = duration;
    replay::EditorScreen editor(movie, model, true);
    editor.open();
    for (int i = 0; i < 10; ++i) editor.pad({}, 0.1); // (the movie settles)
    const double before = editor.take().param;
    for (int i = 0; i < static_cast<int>(2.0 * fps); ++i) editor.pad({.left_trigger = 255}, 1.0 / fps);
    return (before - editor.take().param) * duration;
}
void check_trigger_scrub() {
    for (const double fps : {30.0, 240.0}) {
        const double long_take = scrubbed_seconds(120.0, fps), short_take = scrubbed_seconds(5.0, fps);
        std::printf("trigger scrub at %.0f fps: 120 s take %.2f s, 5 s take %.2f s in 2 s\n", fps, long_take, short_take);
        expect(long_take > 5.4 && long_take < 6.1, "a long take scrubs at 3 s of footage a second");
        expect(short_take > 2.6 && short_take < 3.05, "a short take scrubs as TU3 (0.005 of it a tick)");
    }
}

// (user 2026-12-24: "make it so replay left and right dpad actually work they meant to send you to the start and end of the clip")
// TU3 jumps from the instant replay the editor opens on (0x82613988 cases 18 / 19) as from the edit timeline (0x82612C28 cases 34 / 35):
// to the next clip marker that way, else the clip's end. The Advanced Editor's D-pad goes between its keys and the trim's ends.
constexpr std::uint16_t kLeft = 0x0004, kRight = 0x0008;
void check_dpad_jumps() {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = 10.0;
    replay::EditorScreen editor(movie, model, true);
    editor.open();
    const auto wait = [&](int frames) { for (int i = 0; i < frames; ++i) editor.pad({}, 0.1); };
    const auto press = [&](std::uint16_t button) { editor.pad({.buttons = button}, 0.1); wait(1); };
    const auto scrub_back = [&] { for (int i = 0; i < 15; ++i) editor.pad({.left_trigger = 255}, 0.1); wait(5); return editor.take().param; };
    const auto at = [&] { return editor.take().param; };
    wait(10);
    const double middle = scrub_back();
    expect(middle > 0.4 && middle < 0.7, "the triggers left the end of the clip");
    editor.audio_cues.clear();
    press(kLeft);
    expect(at() == 0.0, "instant replay: D-pad left goes to the start of the clip");
    press(kRight);
    expect(at() == 1.0, "instant replay: D-pad right goes to the end of the clip");
    expect(editor.audio_cues == std::vector<std::string>{"FE sound 0xD7C5D294", "FE sound 0x6845CADE"}, "each jump has the game's sound");
    expect(editor.take().camera.count() == 1, "the jumps do not wake the instant replay's follow camera");

    editor.audio_cues.clear();
    press(0x1000); // A: the edit timeline
    expect(editor.audio_cues == std::vector<std::string>{"FE sound 0xDFFAA0FE"}, "instant replay: A has the game's sound");
    const double marker = scrub_back();
    press(0x0002); // a clip marker there
    expect(editor.take().camera.count() == 2, "a clip marker was set");
    for (const auto& [button, wanted] : {std::pair{kRight, 1.0}, {kLeft, marker}, {kLeft, 0.0}, {kRight, marker}, {kRight, 1.0}}) {
        press(button);
        expect(std::abs(at() - wanted) < 1e-4, "edit timeline: D-pad left / right stops at the clip marker, then at the clip's ends");
    }

    replay::studio::StudioScreen studio;
    studio.set_recording(1, 10.0);
    studio.open();
    replay::studio::Project trimmed;
    trimmed.in = 2.0;
    trimmed.out = 8.0;
    studio.load_project(trimmed);
    studio.seek(4.0);
    const auto tap = [&](std::uint16_t button) {
        studio.frame({}, {.buttons = button}, 1.0 / 60.0);
        studio.frame({}, {}, 1.0 / 60.0);
        return studio.time();
    };
    expect(tap(kRight) == 8.0 && tap(kLeft) == 2.0, "Advanced Editor without keys: D-pad left / right go to the trim's ends");
    studio.seek(5.0);
    tap(0x1000); // a camera key
    expect(tap(kLeft) == 2.0 && tap(kRight) == 5.0 && tap(kRight) == 8.0, "Advanced Editor: a key is a stop on the way");
}
// (user 2026-12-24: "Add them all") the sounds TU3's replay editor plays on its buttons (GlobalFEPlaySound in 0x826127B8, 0x82612C28,
// 0x82613988, 0x82613650, 0x82612038 / 0x82612328, 0x82613ED8, 0x82508930): what each press plays, with Skate.Create and without.
void check_sounds(bool create) {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = 10.0;
    SpyScreen help(movie);
    replay::EditorScreen editor(movie, model, create); // (no popup movie: a question answers itself with Yes)
    editor.help_screen = &help;
    editor.open();
    using Cues = std::vector<std::string>;
    const std::string transport = "FE sound 0x966C1795", beginning = "FE sound 0x2278DF32", l3 = "FE sound 0xF61571A2", help_cue = "FE sound 0xD713694E";
    const std::string editor_a = "FE sound 0xDFFAA0FE", edit_clip = "FE sound 0xEA314C92", edit_commit = "FE sound 0x4D7CCC1F";
    const std::string down_marker = "FE sound 0x0CEBD1E8", up_marker = "FE sound 0xEF922B96", error = "FE sound 0x2F2CAED4";
    const std::string core_a = "FE sound 0xEA167A71", core_b = "FE sound 0x4CC8B818", core_x = "FE sound 0x55E36C95", core_y = "FE sound 0xC23E714F";
    const std::string nav_up = "FE sound 0xFE21DBE9", nav_down = "FE sound 0x64259AC2", nav_left = "FE sound 0xB4997B49", nav_right = "FE sound 0x1C45EA28";
    constexpr std::uint16_t up = 0x0001, down = 0x0002, left = 0x0004, right = 0x0008, start = 0x0010, l3_button = 0x0040, rb = 0x0200, a = 0x1000, b = 0x2000,
                            x = 0x4000, y = 0x8000;
    const auto heard = [&](std::string what, std::uint16_t button, const Cues& wanted) {
        editor.audio_cues.clear();
        editor.pad({.buttons = button}, 0.1);
        if (help.is_open()) { help.close(); help.update(1.0); }
        editor.pad({}, 0.1);
        if (editor.audio_cues == wanted) return;
        what += create ? " (Skate.Create), heard:" : " (stock), heard:";
        for (const auto& cue : editor.audio_cues) what += " " + cue;
        throw std::runtime_error(what);
    };
    for (int i = 0; i < 10; ++i) editor.pad({}, 0.1);
    heard("RB at the clip's end: play from the start", rb, {transport, beginning});
    heard("L3 while it plays: hide", l3_button, {l3});
    heard("L3 while it plays: show", l3_button, {l3});
    heard("RB: pause", rb, {transport});
    heard("L3 while nothing plays is silent, as in the game", l3_button, {});
    heard("L3 again", l3_button, {});
    heard("Start: the help", start, {help_cue});
    heard("A: the edit timeline", a, {editor_a});
    heard("D-pad up away from a marker", up, {error});
    heard("D-pad down: a marker", down, {down_marker});
    heard("D-pad up on the marker: delete it", up, {up_marker});
    heard("RB: play", rb, {transport});
    editor.audio_cues.clear();
    for (int i = 0; i < 120; ++i) editor.pad({}, 0.1);
    expect(editor.audio_cues == Cues{transport}, "the clip's end stops the replay with its sound");
    for (int i = 0; i < 15; ++i) editor.pad({.left_trigger = 255}, 0.1);
    for (int i = 0; i < 5; ++i) editor.pad({}, 0.1);
    if (create) {
        heard("Y: the Speed tab", y, {core_y});
        heard("A: the Speed panel", a, {edit_clip});
        heard("D-pad left: slower", left, {nav_left});
        heard("D-pad right: faster", right, {nav_right});
        heard("D-pad down", down, {nav_down});
        heard("D-pad up", up, {nav_up});
        heard("X: Create Key", x, {core_x});
        for (int tab = 0; tab < 6; ++tab) heard("Y: on to the Camera tab", y, {core_y});
    } else heard("Y without Skate.Create does nothing", y, {});
    heard("A: the panel", a, {edit_clip});
    heard("B: back", b, {core_b});
    heard("A: the panel again", a, {edit_clip});
    heard("Start in the panel", start, {core_a, help_cue});
    if (create) heard("D-pad left on a camera row: nothing to change", left, {});
    else {
        for (int i = 0; i < 3; ++i) heard("D-pad up, round to Shake", up, {nav_up});
        heard("A on Shake does nothing", a, {});
        heard("D-pad left on Shake", left, {nav_left});
        heard("D-pad right on Shake", right, {nav_right});
        for (int i = 0; i < 3; ++i) heard("D-pad down, back to the camera", down, {nav_down});
    }
    heard("A: edit the camera", a, {core_a});
    heard("Start while a camera is edited", start, {core_a, help_cue});
    heard("A: keep the camera", a, {edit_commit});

    replay::Take full = editor.take();
    for (int i = 1; i < 100; ++i) full.camera.insert(i * 0.01, true, 1.0 / 300.0);
    full.param = 0.505;
    editor.load_take(full);
    editor.restart_take();
    heard("D-pad down with 100 clips: no more markers", down, {error});
    expect(editor.take().camera.count() == 100, "no marker over the limit");
}
// HOST (user 2026-12-24: "make this shi just go left and right to toggle on and off i dont need no submenu"): the X menu's rows with a value
// step in place (ConfirmPopup::change): the menu stays up on its new words, and its plain rows and the game's own last rows work as before.
void check_menu_values(bool create) {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = 10.0;
    int controller = 0, advanced = 0;
    bool hud = true, other = false, border = true;
    std::string problem; // what set_controller_cam has to say
    model.open_advanced = [&] { ++advanced; };
    model.controller_cam = [&] { return controller; };
    model.set_controller_cam = [&](int pick) { if (problem.empty()) controller = pick; return problem; };
    model.hud = [&] { return hud; };
    model.set_hud = [&](bool on) { hud = on; };
    model.other_fisheye = [&] { return other; };
    model.set_other_fisheye = [&](bool on) { other = on; };
    model.fisheye_border = [&] { return border; };
    model.set_fisheye_border = [&](bool on) { border = on; };
    assets::ConfirmPopup popup(movie);
    replay::EditorScreen editor(movie, model, create);
    editor.popup_screen = &popup;
    editor.open();
    for (int i = 0; i < 10; ++i) editor.pad({}, 0.1);
    const auto open_menu = [&] {
        const std::uint16_t button = create ? 0x4000 : 0x2000;
        editor.pad({.buttons = button}, 0.1);
        editor.pad({}, 0.1);
        expect(popup.is_open() && popup.change, "X (stock: B) opens the menu");
    };
    using Rows = std::vector<std::string>;
    const Rows own = create ? Rows{"ID_REPLAY_EDITOR_REPLAY_MODE", "ID_REPLAY_EDITOR_RESET_TIMELINE_CURRENT_CHANNEL", "ID_REPLAY_EDITOR_RESET_TIMELINE"} : Rows{"#Exit"};
    const auto shows = [&](Rows values, std::string what) {
        values.insert(values.begin(), "#Advanced Editor");
        values.insert(values.end(), own.begin(), own.end());
        expect(popup.is_open(), "the menu stays up");
        if (popup.options == values) return;
        what += create ? " (Skate.Create), shown:" : " (stock), shown:";
        for (const auto& row : popup.options) what += " " + row;
        throw std::runtime_error(what);
    };
    const auto step = [&](int row, int by) { const auto change = popup.change; return change(row, by); };
    const auto pick = [&](int row) {
        const auto chosen = popup.chosen;
        popup.close();
        popup.update(1.0);
        chosen(row);
    };
    open_menu();
    shows({"#Controller: Off", "#HUD: On", "#Other Fisheye: Off"}, "as it opens");
    expect(!step(0, 1) && !step(static_cast<int>(popup.options.size()) - 1, 1) && advanced == 0, "a plain row has no value to step");
    expect(step(2, 1) && !hud, "right on HUD: off");
    shows({"#Controller: Off", "#HUD: Off", "#Other Fisheye: Off"}, "HUD off");
    expect(step(2, 1) && hud && step(2, -1) && !hud && step(2, -1) && hud, "left and right both turn it over, every time");
    shows({"#Controller: Off", "#HUD: On", "#Other Fisheye: Off"}, "HUD on again");
    expect(step(1, 1) && controller == 1 && step(1, 1) && controller == 2 && step(1, 1) && controller == 0, "right on Controller: Xbox, PlayStation, Off");
    expect(step(1, -1) && controller == 2, "left from Off: PlayStation");
    shows({"#Controller: PlayStation", "#HUD: On", "#Other Fisheye: Off"}, "Controller");
    expect(step(3, 1) && other, "Other Fisheye on");
    shows({"#Controller: PlayStation", "#HUD: On", "#Other Fisheye: On", "#Fisheye Border: On"}, "its border row comes with it");
    expect(step(4, -1) && !border && step(3, -1) && !other, "the border off, then Other Fisheye off");
    shows({"#Controller: PlayStation", "#HUD: On", "#Other Fisheye: Off"}, "the border row leaves with it");
    expect(step(3, 1) && !step(5, 1), "the game's own rows move down by one and stay plain");
    // HOST (user 2026-12-31): "Skater" beside HUD, only while the ride has a skater of its own; one that cannot be shown says why
    popup.close();
    popup.update(1.0);
    std::optional<replay::SkaterPick> skater = replay::SkaterPick{};
    model.skater = [&] { return skater; };
    model.set_skater = [&](bool mine) { skater->mine = mine; };
    const auto skater_row = [&] { return popup.options.at(3); };
    open_menu();
    expect(popup.options.at(2) == "#HUD: On" && skater_row() == "#Skater: Replay", "Skater under HUD: the replay's as it opens");
    expect(step(3, 1) && skater->mine && skater_row() == "#Skater: Mine" && step(3, -1) && !skater->mine && skater_row() == "#Skater: Replay",
           "left and right turn Skater over, and the menu stays");
    skater = replay::SkaterPick{true, "no Create-A-Skater data"};
    popup.close();
    popup.update(1.0);
    open_menu();
    expect(skater_row() == "#Skater: Mine (Replay's not available)", "the row says that only the player's own can be shown");
    expect(step(3, 1) && skater->mine && popup.is_open() && !popup.change && popup.description == "#no Create-A-Skater data", "and why, when it is stepped");
    skater.reset();
    popup.close();
    popup.update(1.0);
    open_menu();
    expect(skater_row() == "#Other Fisheye: On", "no Skater row for a ride with one skater");
    pick(static_cast<int>(popup.options.size()) - 1);
    expect(popup.is_open() && !popup.change && popup.description == (create ? "ID_REPLAY_EDITOR_RESET_TIMELINE_CONFRIM" : "ID_REPLAY_EDITOR_QUIT"),
           "the last row is still the game's own");
    pick(0);
    if (!popup.is_open()) open_menu(); // (Reset Timeline's No goes back to the menu itself)
    pick(0);
    expect(advanced == 1 && !popup.is_open(), "the first row still opens the Advanced Editor");
    open_menu();
    problem = "No controller to show";
    expect(step(1, 1) && controller == 2 && popup.is_open() && !popup.change, "a value that cannot be set");
    expect(popup.options == Rows{"ID_COMMON_OK"} && popup.description == "#No controller to show", "says so in the menu's place");
}
// HOST (user 2026-12-26, the X menu "cleaner"): Save..., Load..., Export... and Check Demo... open a short list each, B goes back to the menu, and
// a group of one is that row itself.
void check_menu_groups() {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = 10.0;
    std::string did;
    model.open_advanced = [] {};
    model.save_replay = [&] { did += "save replay;"; return std::string(); };
    model.save_demo = [&] { did += "save demo;"; return std::string(); };
    model.replay_list = [] { return std::vector<std::string>{"a replay"}; };
    model.load_replay = [](int, bool) { return std::string(); };
    model.render_video = [&] { did += "render;"; };
    model.export_blend = [&] { did += "blender;"; };
    model.validate = [&] { did += "validate;"; };
    assets::ConfirmPopup popup(movie);
    replay::EditorScreen editor(movie, model, true);
    editor.popup_screen = &popup;
    editor.open();
    for (int i = 0; i < 10; ++i) editor.pad({}, 0.1);
    using Rows = std::vector<std::string>;
    const auto pick = [&](const char* label) { // nullptr: B
        const auto row = label ? std::find(popup.options.begin(), popup.options.end(), label) : popup.options.end();
        if (label) expect(row != popup.options.end(), label);
        const auto chosen = popup.chosen;
        popup.close();
        popup.update(1.0);
        chosen(label ? static_cast<int>(row - popup.options.begin()) : -1);
    };
    const auto menu = [&] {
        editor.pad({.buttons = 0x4000}, 0.1);
        editor.pad({}, 0.1);
        expect(popup.is_open(), "X opens the menu");
    };
    Rows rows{"#Advanced Editor", "#Save...", "#Load Replay", "#Export...", "#Validate", "ID_REPLAY_EDITOR_REPLAY_MODE",
              "ID_REPLAY_EDITOR_RESET_TIMELINE_CURRENT_CHANNEL", "ID_REPLAY_EDITOR_RESET_TIMELINE"};
    menu();
    expect(popup.options == rows, "groups, and what is alone in its group as itself");
    pick("#Save...");
    expect(popup.is_open() && popup.cancelable && popup.description == "#Save" && popup.options == Rows{"#Save Replay", "#Save Demo"}, "Save's list");
    pick(nullptr);
    expect(popup.is_open() && popup.options == rows && did.empty(), "B goes back to the menu");
    pick("#Save...");
    pick("#Save Demo");
    expect(!popup.is_open() && did == "save demo;", "a pick does it and the menu is gone");
    menu();
    pick("#Export...");
    expect(popup.options == Rows{"#Render Video", "#Export to Blender"}, "Export's list");
    pick("#Render Video");
    menu();
    pick("#Validate");
    expect(did == "save demo;render;validate;", "each row does its own thing");
    model.demo_list = [] { return Rows{"a demo"}; };
    model.load_demo = [](int, bool) { return std::string(); };
    model.view_inputs = [] {};
    rows[2] = "#Load...";
    rows[4] = "#Check Demo...";
    menu();
    expect(popup.options == rows, "every group with more than one thing in it");
    pick("#Load...");
    expect(popup.options == Rows{"#Load Replay", "#Load Demo"}, "Load's list");
    pick("#Load Demo");
    expect(popup.is_open() && popup.description == "#Load Demo" && popup.options == Rows{"#a demo"}, "the demos are listed");
}
// HOST (user 2026-12-24: "cant open a replay from a different location like you can"): Load Replay of another map's replay asks first, as Load Demo;
// Yes asks the game to go there, No does nothing; what the game has to say is shown.
void check_load_replay() {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = 10.0;
    std::string asked, refusal;
    model.replay_list = [] { return std::vector<std::string>{"here", "elsewhere"}; };
    model.load_replay = [&](int index, bool go) -> std::string {
        asked += std::to_string(index) + (go ? " go;" : ";");
        return index == 0 ? "" : go ? refusal : "?This replay was recorded on Industrial. Go there and watch it?";
    };
    assets::ConfirmPopup popup(movie);
    replay::EditorScreen editor(movie, model, true);
    editor.popup_screen = &popup;
    editor.open();
    for (int i = 0; i < 10; ++i) editor.pad({}, 0.1);
    const auto pick = [&](int row) {
        const auto chosen = popup.chosen;
        popup.close();
        popup.update(1.0);
        chosen(row);
    };
    const auto load = [&](int replay) {
        editor.pad({.buttons = 0x4000}, 0.1);
        editor.pad({}, 0.1);
        const auto row = std::find(popup.options.begin(), popup.options.end(), "#Load Replay");
        expect(popup.is_open() && row != popup.options.end(), "X opens the menu, with Load Replay in it");
        pick(static_cast<int>(row - popup.options.begin()));
        expect(popup.is_open() && popup.options.size() == 2, "the saved replays are listed");
        asked.clear();
        pick(replay);
    };
    const std::vector<std::string> no_yes{"ID_COMMON_NO", "ID_COMMON_YES"};
    load(0);
    expect(!popup.is_open() && asked == "0;", "this map's opens without a question");
    load(1);
    expect(popup.is_open() && popup.options == no_yes && popup.description == "#This replay was recorded on Industrial. Go there and watch it?", "another map's asks first");
    pick(0);
    expect(!popup.is_open() && asked == "1;", "No: nothing more");
    load(1);
    pick(1);
    expect(!popup.is_open() && asked == "1;1 go;", "Yes: the game goes there");
    refusal = "This replay's map (Industrial) is not installed";
    load(1);
    pick(1);
    expect(popup.is_open() && popup.options == std::vector<std::string>{"ID_COMMON_OK"} && popup.description == "#" + refusal, "or says why it cannot");

    // the Advanced Editor's list (Ctrl+O, a click on the replay) asks the same, and Enter goes there
    const auto folder = std::filesystem::temp_directory_path() / "skate3_editor_load_replay";
    std::filesystem::create_directories(folder);
    replay::studio::Bundle saved;
    saved.manifest = replay::studio::json::Value::object();
    saved.manifest.set("format", "skate3-replay-project");
    saved.manifest.set("edit", replay::studio::project_json(replay::studio::Project{}));
    saved.files.emplace_back("clip.s3demo", std::vector<std::uint8_t>{'x'});
    replay::studio::write_bundle(folder / "elsewhere.s3replay", saved);
    replay::studio::StudioScreen studio;
    studio.set_recording(1, 10.0);
    studio.open();
    std::filesystem::path gone;
    studio.links.edits_dir = folder;
    studio.links.open_demo = [](const std::filesystem::path&) { return std::string("?This replay was recorded on Industrial. Go there and watch it?"); };
    studio.links.travel = [&](const std::filesystem::path& file) { gone = file; return std::string(); };
    replay::studio::ui::Input list, press, release, enter;
    list.ctrl = list.pressed['O'] = true;
    press.pointer = release.pointer = {640.f, 188.f}; // (the list's first row)
    press.left = press.left_pressed = release.left_released = true;
    enter.pressed[0x0D] = true;
    studio.frame(enter, {}, 1.0 / 60.0);
    for (const auto* input : {&list, &press, &release}) studio.frame(*input, {}, 1.0 / 60.0);
    expect(gone.empty(), "Advanced Editor: another map's replay asks first");
    studio.frame(enter, {}, 1.0 / 60.0);
    std::filesystem::remove_all(folder);
    expect(gone.filename() == "elsewhere.s3replay", "Advanced Editor: Enter goes there");
}
// ==== quick export ==== the menu's row and its popup, and the export's clock: the trimmed part only, more frames where the clip is
// slowed (the host writes one video frame a pad() step), B cancels, and the editor is back where it was.
void check_quick_export() {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = 10.0;
    model.avatars = [](double) { return replay::Avatars{{-4.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}}; };
    std::vector<std::pair<int, int>> asked; // fps, quality
    model.quick_export = [&](int fps, int quality) { asked.emplace_back(fps, quality); return std::string(); };
    bool pending = false;
    model.sound_pending = [&] { return pending; };
    assets::ConfirmPopup popup(movie);
    replay::EditorScreen editor(movie, model, true);
    editor.popup_screen = &popup;
    editor.open();
    const auto press = [&](std::uint16_t buttons) {
        editor.pad({.buttons = buttons}, 0.1);
        editor.pad({}, 0.1);
    };
    const auto answer = [&](int choice) {
        const auto chosen = popup.chosen;
        popup.close();
        popup.update(1.0);
        if (chosen) chosen(choice);
    };
    // 2 s to 6 s of the 10 s take, from 4 s on at 25 % speed
    const auto load = [&](double start, double end) {
        replay::Take take;
        take.length = 10.0;
        take.start_head = start;
        take.end_head = end;
        take.time.keys = {{100.f}, {100.f}, {25.f}, {25.f}};
        take.time.intervals = {{26214, 0, 1}, {65535, 2, 3}};
        editor.load_take(std::move(take));
        editor.restart_take();
        editor.pad({}, 0.1);
    };
    const auto quick_row = [&] { // the editor menu (X), then the row's index (-1: not there)
        press(0x4000);
        expect(popup.is_open(), "X opened the editor menu");
        for (std::size_t i = 0; i < popup.options.size(); ++i)
            if (popup.options[i] == "#Quick Export") return static_cast<int>(i);
        return -1;
    };
    const auto step = [&] { editor.pad({}, 0.1); };

    load(0.2, 0.6);
    const double before = editor.take().param;
    int row = quick_row();
    expect(row >= 0, "the editor menu has Quick Export");
    answer(row);
    expect(popup.is_open() && popup.options == std::vector<std::string>{"#Export", "#Frame Rate: 60 fps", "#Quality: Normal", "#Cancel"}, "the Quick Export popup");
    std::string rates;
    for (int i = 0; i < 6; ++i) { expect(popup.change(1, 1), "Frame Rate steps in place"); rates += popup.options[1].substr(13) + ";"; }
    expect(rates == "120 fps;144 fps;240 fps;24 fps;30 fps;60 fps;", "right: every rate, round the list's end");
    expect(popup.change(1, -1) && popup.options[1] == "#Frame Rate: 30 fps", "left: the one before");
    expect(popup.change(2, 1) && popup.options[2] == "#Quality: High", "the quality row toggles");
    expect(!popup.change(0, 1) && !popup.change(3, 1), "Export and Cancel are picked, not stepped");
    answer(0);
    expect(asked == std::vector<std::pair<int, int>>{{30, 85}} && editor.exporting() && !editor.export_ready(), "30 fps, High asked of the host");
    step(); // the screen without the editor's menus
    expect(editor.export_ready() && std::abs(editor.take().param - 0.2) < 1e-9, "the video starts at the trim's start");
    int frames = 1, slow = 0;
    while (frames < 2000) {
        const double at = editor.take().param;
        step();
        if (editor.export_complete()) break;
        ++frames;
        const double advanced = editor.take().param - at;
        if (std::abs(advanced - 0.25 / 30.0 / 10.0) < 1e-9) ++slow;
    }
    std::printf("quick export: %d frames at 30 fps, %d of them in slow motion\n", frames, slow);
    expect(frames >= 299 && frames <= 303, "2 s at full speed and 2 s at a quarter are about 10 s of video");
    expect(slow >= 236 && slow <= 241, "slow motion is more frames, each a quarter of a step");
    expect(editor.take().param <= 0.6 + 1e-9 && editor.export_progress() > 0.99, "it ends at the trim's end");
    editor.end_export("Video saved");
    expect(!editor.exporting() && editor.take().param == before, "the editor is back where it was");
    expect(popup.is_open() && popup.description == "#Video saved", "it says where the video is");
    answer(0);
    step();

    row = quick_row(); // a second one right after the first
    answer(row);
    expect(popup.options[1] == "#Frame Rate: 30 fps" && popup.options[2] == "#Quality: High", "the last choice is remembered");
    popup.change(1, 1);
    answer(0);
    expect(asked.back() == std::pair{60, 85} && editor.exporting(), "60 fps asked");
    for (int i = 0; i < 40; ++i) step();
    press(0x2000);
    expect(editor.export_cancelled(), "B cancels");
    editor.end_export({});
    step();
    expect(!editor.exporting() && !popup.is_open() && editor.take().param == before, "cancelled: back in the editor, nothing said");

    row = quick_row(); // on a fast screen: the cancelling B stays down through frames shorter than a tick and opens nothing
    answer(row);
    answer(0);
    step();
    editor.pad({.buttons = 0x2000}, 0.002);
    expect(editor.export_cancelled(), "B cancels in a short frame");
    editor.end_export({});
    for (int i = 0; i < 30; ++i) editor.pad({.buttons = 0x2000}, 0.002);
    editor.pad({}, 0.1);
    expect(!popup.is_open(), "the held B opens no Exit popup");

    pending = true; // the ride's sound is still being made: said first, the next pick exports without it
    row = quick_row();
    answer(row);
    answer(0);
    expect(!editor.exporting() && editor.told_sound_pending() && popup.description.find("sound") != std::string::npos, "sound not ready: said");
    answer(0);
    step();
    row = quick_row();
    answer(row);
    answer(0);
    expect(editor.exporting() && asked.size() == 4, "picked again: exported without sound");
    editor.end_export({});
    step();
    pending = false;

    // Name Video: the naming box on the finished video's name, then its line
    assets::TextEntryPopup naming(movie);
    editor.name_popup = &naming;
    std::string typed;
    model.rename_video = [&](const std::string& name) { typed += name + ";"; return "Video saved: " + name; };
    const auto finish = [&](const std::string& line, const std::string& saved) { // one export, and what the host says at its end
        answer(quick_row());
        answer(0);
        step();
        editor.end_export(line, saved);
    };
    const auto close_box = [&] { // its outro, then the frame that says the line
        naming.close();
        naming.update(1.0);
        editor.update(0.1);
    };
    finish({}, {});
    expect(!naming.is_open() && !popup.is_open(), "cancelled: nothing to name");
    finish("The video could not be written", {});
    expect(!naming.is_open() && popup.description == "#The video could not be written", "no file: why, and nothing to name");
    answer(0);
    finish("Video saved: replay-1", "replay-1");
    expect(naming.is_open() && !popup.is_open() && naming.title_id == "#Name Video" && naming.edit().text() == "replay-1", "the naming box opens on the video's name");
    close_box();
    expect(typed.empty() && popup.is_open() && popup.description == "#Video saved: replay-1", "B keeps the name and says where it is");
    answer(0);
    finish("Video saved: replay-1", "replay-1");
    naming.accepted("My Line");
    close_box();
    expect(typed == "My Line;" && popup.is_open() && popup.description == "#Video saved: My Line", "A names it");
    answer(0);
    // under the Advanced Editor: the box works, and every line is left for that editor (a popup of this screen would not be drawn)
    int lines = 0;
    model.take_message = [&] { ++lines; return std::string("The sound is ready"); };
    editor.set_suppressed(true);
    editor.name_video("Video saved: replay-1", "replay-1");
    expect(naming.is_open() && editor.take_name_line().empty(), "under the Advanced Editor: the box, no line yet");
    naming.accepted("Another");
    close_box();
    expect(!popup.is_open() && lines == 0, "under the Advanced Editor: no popup, the game's line not taken");
    expect(editor.take_name_line() == "Video saved: Another" && editor.take_name_line().empty(), "the Advanced Editor gets the line, once");
    editor.set_suppressed(false);
    editor.update(0.1);
    expect(popup.is_open() && popup.description == "#The sound is ready", "back in this editor: its popup");
    model.take_message = nullptr;
    answer(0);

    load(0.5, 0.505); // 0.05 s: nothing to export
    expect(quick_row() < 0, "no Quick Export row for an empty trim");

    // the Advanced Editor's own (Ctrl+E): a button for every rate
    replay::studio::StudioScreen studio;
    studio.links.videos_dir = std::filesystem::temp_directory_path() / "skate3_editor_quick_export";
    studio.set_recording(1, 10.0);
    studio.open();
    replay::studio::ui::Input box, down, up, enter;
    box.ctrl = box.pressed['E'] = enter.pressed[0x0D] = true;
    down.left = down.left_pressed = up.left_released = true;
    rates.clear();
    for (int i = 0; i < 6; ++i) {
        down.pointer = up.pointer = {589.f + 50.f * static_cast<float>(i), 319.f};
        for (const auto* input : {&box, &down, &up, &enter}) studio.frame(*input, {}, 1.0 / 60.0);
        const auto start = studio.take_export_start();
        rates += (start ? std::to_string(start->fps) : std::string("none")) + ";";
        studio.export_done({});
    }
    std::filesystem::remove_all(studio.links.videos_dir);
    expect(rates == "24;30;60;120;144;240;", "Advanced Editor: every rate has its button");
}
// ==== save demo ==== the row under Save Replay in Save..., the naming box on the new file, the line; a ride that cannot be saved says why
void check_save_demo() {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = 10.0;
    model.avatars = [](double) { return replay::Avatars{{-4.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}}; };
    bool can = true;
    std::vector<std::string> names;
    model.save_replay = [] { return std::string(); };
    model.save_demo = [&] {
        if (!can) return std::string("The demo was not saved: a challenge ran");
        model.saved_demo = "University-20261224-120000";
        return std::string("Saved the demo");
    };
    model.rename_saved_demo = [&](const std::string& typed) { names.push_back(typed); return "Saved " + typed; };
    assets::ConfirmPopup popup(movie);
    assets::TextEntryPopup naming(movie);
    replay::EditorScreen editor(movie, model, true);
    editor.popup_screen = &popup;
    editor.name_popup = &naming;
    editor.open();
    editor.pad({}, 0.1);
    const auto press = [&](std::uint16_t buttons) {
        editor.pad({.buttons = buttons}, 0.1);
        editor.pad({}, 0.1);
    };
    const auto pick_save_demo = [&] {
        press(0x4000);
        for (const char* label : {"#Save...", "#Save Demo"}) {
            const auto row = std::find(popup.options.begin(), popup.options.end(), label);
            expect(row != popup.options.end(), label);
            const auto chosen = popup.chosen;
            const int index = static_cast<int>(row - popup.options.begin());
            popup.close();
            popup.update(1.0);
            if (chosen) chosen(index);
        }
    };
    const auto line = [&] { // the box's close, then the frame that opens the line
        naming.update(1.0);
        editor.update(0.1);
        const auto said = popup.is_open() ? popup.description : std::string();
        popup.close();
        popup.update(1.0);
        return said;
    };

    pick_save_demo();
    expect(naming.is_open() && naming.title_id == "#Name Demo (ride only)" && naming.edit().text() == "University-20261224-120000",
           "the naming box opens on the new file's name");
    // (the stand-in movie never ends the box's intro: answered as its A / B handlers do)
    naming.close();
    expect(names.empty() && line() == "#Saved the demo", "B keeps the name and says where it is");
    pick_save_demo(); // a second one right after
    naming.accepted("My Ride");
    naming.close();
    expect(names == std::vector<std::string>{"My Ride"} && line() == "#Saved My Ride", "A names it");
    can = false;
    pick_save_demo();
    expect(!naming.is_open() && popup.description == "#The demo was not saved: a challenge ran", "a ride that cannot be saved says why");
}
} // namespace

int main() {
    try {
        check_advanced_free(5.0);
        check_advanced_free(180.0);
        check_stick_in_popups();
        check_trigger_scrub();
        check_dpad_jumps();
        check_sounds(true);
        check_sounds(false);
        check_menu_values(true);
        check_menu_values(false);
        check_menu_groups();
        check_load_replay();
        check_quick_export();
        check_save_demo();
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Replay camera regression: %s\n", e.what());
        return 1;
    }
}
