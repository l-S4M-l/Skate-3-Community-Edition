// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/pause_submenus.hpp"
#include "skate3/replay/editor_screen.hpp"

#include <cmath>
#include <algorithm>
#include <cstdio>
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
    expect(popup.is_open() && popup.options == std::vector<std::string>{"#30 fps", "#60 fps", "#Quality: Normal", "#Cancel"}, "the Quick Export popup");
    answer(2);
    expect(popup.is_open() && popup.options[2] == "#Quality: High", "the quality row toggles");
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
    expect(popup.options[0] == "#30 fps  (last used)" && popup.options[2] == "#Quality: High", "the last choice is remembered");
    answer(1);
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

    load(0.5, 0.505); // 0.05 s: nothing to export
    expect(quick_row() < 0, "no Quick Export row for an empty trim");
}
// ==== save demo ==== the row right under Save Replay, the naming box on the new file, the line; a ride that cannot be saved says why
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
        const auto row = std::find(popup.options.begin(), popup.options.end(), "#Save Demo");
        expect(row != popup.options.end() && row != popup.options.begin() && *(row - 1) == "#Save Replay", "Save Demo is right under Save Replay");
        const auto chosen = popup.chosen;
        const int index = static_cast<int>(row - popup.options.begin());
        popup.close();
        popup.update(1.0);
        if (chosen) chosen(index);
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
        check_quick_export();
        check_save_demo();
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Replay camera regression: %s\n", e.what());
        return 1;
    }
}
