// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/assets/create_skater.hpp"
#include "skate3/replay/editor_screen.hpp"
#include "skate3/replay/studio/studio_screen.hpp"

#include <cmath>
#include <cstdio>
#include <stdexcept>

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
} // namespace

int main() {
    try {
        check_advanced_free(5.0);
        check_advanced_free(180.0);
        check_stick_in_popups();
        check_trigger_scrub();
        check_dpad_jumps();
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Replay camera regression: %s\n", e.what());
        return 1;
    }
}
