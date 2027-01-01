// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== replay ==== The Replay Editor in a running game (research/REPLAY_EDITOR.md): the recording (replay/capture: one sample of
// the presentation per sim tick, TU3 DataSysMan's 5400 frames), the editor's screens (editor_screen.hpp) and each rendered frame
// with the editor open: the pad, then the take (replay/take) at the playhead drawn through the editor's camera. The game's host
// (viewer/examples/pause_menu_host.hpp) loads the movies, owns its pause stack and decides when Back opens the editor; this is the
// rest of what it did for the editor.
#include "skate3/replay/capture.hpp"
#include "skate3/replay/editor_screen.hpp"
#include "skate3/replay/render_settings.hpp"       // ==== render video ==== RenderChoice
#include "skate3/replay/studio/studio_screen.hpp" // ==== replay studio ==== the Advanced Editor
#include "skate3/replay/studio_play.hpp"           // ==== replay studio ==== its camera, look and the skater's path in the game
#include "skate3/replay/video_writer.hpp"            // ==== render video ====

#include "skate3/assets/create_skater.hpp" // ConfirmPopup
#include "skate3/assets/host_graphics.hpp"  // ==== ray tracing ==== set_host_graphics
#include "skate3/assets/pause_submenus.hpp" // TextEntryPopup
#include "skate3/camera_sweep.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/io/plain_name.hpp"
#include "skate3/render/host_sky.hpp" // ==== ray tracing ==== host_video_rays
#include "skate3/viewer/debug_viewer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace skate3::replay {

// The ICE camera of the editor for one rendered frame: the take's eye / look / lens, the shake of the clip, as the
// FreeFlyCamera the renderer draws (User_ICELITECamera::SetCameraMatrix 0x82682170 -> CameraPresentation::SetICEMatrix).
inline render::FreeFlyCamera editor_camera(const CameraPose& pose, V3 eye_ice, const Take& take,
                                           const std::vector<ShakeTake>& shakes) {
    using namespace math;
    const float fov_deg = lens_fov_degrees(pose.lens);
    // CreateWorldCameraMatrix 0x82C8C210: forward = look - eye, up reference = world up, side = forward x up, dutch about forward.
    Vec3 eye = skate(eye_ice);
    const Vec3 look = skate(pose.look);
    Vec3 fwd = unit({look.x - eye.x, look.y - eye.y, look.z - eye.z});
    if (dot3(fwd, fwd) < 1e-8f) fwd = {0.f, 0.f, 1.f};
    Vec3 side = unit(cross3(fwd, {0.f, 1.f, 0.f}));
    if (dot3(side, side) < 1e-8f) side = {1.f, 0.f, 0.f};
    Vec3 up = cross3(side, fwd);
    if (pose.dutch != 0.f) {
        const float r = pose.dutch * 6.2831853f, c = std::cos(r), s = std::sin(r);
        const Vec3 u2{up.x * c + side.x * s, up.y * c + side.y * s, up.z * c + side.z * s};
        side = unit(cross3(fwd, u2));
        up = u2;
    }
    // UpdateShake 0x82C8AF50: the clip's recorded shake take (type 1..13), frames at 30 per second of take time x frequency,
    // scaled by amplitude * sin(fov / 2) / sin(30 deg), applied in camera axes (ICE x forward, y side, z up).
    const auto sh = take.shake.value(take.param);
    const int type = static_cast<int>(sh.type);
    if (type > 0 && type < static_cast<int>(shakes.size()) && !shakes[static_cast<std::size_t>(type)].frames.empty() && sh.amplitude > 0.f) {
        const auto& frames = shakes[static_cast<std::size_t>(type)].frames;
        const double x = take.param * take.length * sh.frequency * 30.0;
        const auto idx = static_cast<long long>(std::floor(x));
        const float frac = static_cast<float>(x - static_cast<double>(idx));
        const auto n = static_cast<long long>(frames.size());
        const auto& f0 = frames[static_cast<std::size_t>(((idx % n) + n) % n)];
        const auto& f1 = frames[static_cast<std::size_t>((((idx + 1) % n) + n) % n)];
        std::array<float, 6> v{};
        for (std::size_t k = 0; k < 6; ++k) v[k] = f0[k] + (f1[k] - f0[k]) * frac;
        const float scale = sh.amplitude * std::sin(fov_deg * 0.5f * 0.017453292f) / 0.5f;
        const float qx = v[0] * scale, qy = v[1] * scale, qz = v[2] * scale, qw = std::sqrt(std::max(0.f, 1.f - qx * qx - qy * qy - qz * qz));
        // rotated local axes (ICE camera frame): columns of R(q)
        const auto rot = [&](float lx, float ly, float lz) {
            const float rx = (1 - 2 * (qy * qy + qz * qz)) * lx + (2 * (qx * qy - qz * qw)) * ly + (2 * (qx * qz + qy * qw)) * lz;
            const float ry = (2 * (qx * qy + qz * qw)) * lx + (1 - 2 * (qx * qx + qz * qz)) * ly + (2 * (qy * qz - qx * qw)) * lz;
            const float rz = (2 * (qx * qz - qy * qw)) * lx + (2 * (qy * qz + qx * qw)) * ly + (1 - 2 * (qx * qx + qy * qy)) * lz;
            return Vec3{fwd.x * rx + side.x * ry + up.x * rz, fwd.y * rx + side.y * ry + up.y * rz, fwd.z * rx + side.z * ry + up.z * rz};
        };
        const Vec3 nf = rot(1.f, 0.f, 0.f), nu = rot(0.f, 0.f, 1.f);
        const float tx = v[3] * scale, ty = v[4] * scale, tz = v[5] * scale;
        eye = {eye.x + fwd.x * tx + side.x * ty + up.x * tz, eye.y + fwd.y * tx + side.y * ty + up.y * tz, eye.z + fwd.z * tx + side.z * ty + up.z * tz};
        fwd = unit(nf);
        up = unit(nu);
    }
    render::FreeFlyCamera cam;
    cam.position = eye;
    cam.yaw = std::atan2(fwd.x, fwd.z);
    cam.pitch = std::asin(std::clamp(fwd.y, -1.f, 1.f));
    const Vec3 world_up{0.f, 1.f, 0.f};
    const Vec3 u0 = unit({world_up.x - fwd.x * fwd.y, world_up.y - fwd.y * fwd.y, world_up.z - fwd.z * fwd.y});
    cam.roll = std::atan2(dot3(up, cross3(fwd, u0)), dot3(up, u0));
    if (std::abs(cam.roll) < 1e-6f) cam.roll = 0.f;
    cam.fov_y = fov_deg * 0.017453292f;
    cam.near_plane = 0.1f; // CLIPPING_NEAR 0.1 (UpdateCameraZoom 0x82C80B48)
    return cam;
}


// HOST (Community Edition, user 2026-11-30: "good fishey (no limit on zoom basically) bottom limit 10"): the normal editor's lens
// goes 10..500 mm, and under 24 mm it turns into a fisheye (all of it at 10 mm): the frame is rendered wider and bent back by the
// replay_fx pass as the Advanced Editor's Fisheye (studio camera_rig.hpp lens_render_fov), the vertical field kept.
// HOST (user 2026-12-18: "make it so the black area around this is togglable"): with `border` off (the menu's Fisheye Border row)
// the lens is a full-frame fisheye (studio camera_rig.hpp full_frame_half): no black shows.
// HOST (user 2026-12-20: "add back the original 10mm camera in replay ... have the one in the game now be a toggle called other
// fisheye"): all of that only with `other` on (the menu's Other Fisheye row, default off). Off, the lens is retail's: TU3's
// ICELITEUserChannelLens::UpdateFrameEnd 0x82684C68 clamps LENS_LENGTH to 10..500 mm and gives only the vertical FOV,
// 2 atan(15.960001 / lens) (take.cpp lens_fov_degrees; 10 mm = 115.8 deg), drawn as a plain perspective with no lens pass
// (research/REPLAY_EDITOR.md, "Community Edition: lens").
inline float lens_fisheye(float lens) { return std::clamp((24.f - lens) / 14.f, 0.f, 1.f); }
inline void apply_lens_fisheye(viewer::DebugViewer& viewer, render::FreeFlyCamera& cam, float lens, bool other, bool border = true) {
    const float a = other ? lens_fisheye(lens) : 0.f;
    if (a <= 0.f) return;
    const float aspect = studio_play::image_aspect();
    const float half = border ? cam.fov_y * .5f : studio::full_frame_half(cam.fov_y * .5f, a, aspect); // half the vertical field as seen
    cam.fov_y = studio::lens_render_fov(half * 114.59156f, a, aspect, 0.f) * 0.017453292f;
    render::FrameParams::ReplayFx fx;
    fx.fisheye = a;
    fx.lens_tan = std::tan(cam.fov_y * .5f);
    fx.lens_half = half;
    viewer.set_replay_fx(fx);
}

// ==== render video ==== (HOST; user 2026-12-31: "just rerun the state frames ... cause we dont gotta rerun the inputs to render") a video of
// what either editor plays: the settings screen's choice, the file (made here, its folder is there) and the edit's quality.
struct RenderAsk {
    demo::RenderChoice choice;
    std::filesystem::path file;
    int supersample = 1;      // studio::render_supersample
    studio::BlurPlan blur;    // studio::blur_plan
    float anisotropy = 0.f;   // the map textures' filtering, 0 = the game's
};

class EditorHost {
public:
    Recorder recorder;                           // the game's recording (DataSysMan)
    // HOST (Community Edition): the joint table the recording's skater poses are in, when it is not the loaded skater's (Load Demo of
    // a demo recorded with another skater: DebugViewer::set_character_joint_poses_named); empty = the loaded skater's own order.
    std::vector<std::string> joint_names;
    EditorModel model;                           // what the editor screen asks of the game (wire())
    EditorScreen* screen = nullptr;              // the editor movie (the host's screen list owns it)
    std::unique_ptr<HelpScreen> help;            // replay2/replay_help (FE state 13)
    std::unique_ptr<assets::ConfirmPopup> popup; // popup/sk8popup
    // ==== replay studio ==== (Community Edition, research/REPLAY_STUDIO.md) the Advanced Editor (user, 2026-11-30: "a complete
    // implementation of the normal skate 3 replay editor and then have this as the advanced editor"): the normal editor (`screen`, the
    // retail movie) is the FE screen; its menu's "Advanced Editor" row opens this one over it on the same recording (the movie hidden
    // meanwhile), and its "Normal Editor" button goes back. config.ini `replay_editor = advanced` opens it straight away.
    std::unique_ptr<studio::StudioScreen> studio;
    bool advanced_first = false; // open the Advanced Editor as the editor opens
    bool covered = false;        // the host has a screen over the editor (Render Video's settings): no input, no panels
    bool other_fisheye = false;  // HOST: the menu's Other Fisheye row (apply_lens_fisheye); off: retail's plain 10..24 mm lens
    bool fisheye_border = true;  // HOST: the menu's Fisheye Border row (apply_lens_fisheye); off: a full-frame fisheye
    // The host draws the other recorded presentation systems for the editor's frame: the sample at the playhead and its camera.
    std::function<void(viewer::DebugViewer&, const Sample&, const render::FreeFlyCamera&)> extras;

    // ==== replay sound ==== a video's sound: what the ride sounded like from history tick `from` to `to`, as `frames` stereo samples
    // False, and silence, where there is none (viewer/src/replay_sound.hpp between).
    std::function<bool(double from, double to, std::int16_t* lr, std::size_t frames)> export_sound;
    std::function<bool()> sound_pending; // a loaded ride's sound is still being made (a video now would be silent)
    // ==== render video ==== Renders the trim as the open editor plays it, the recorded frames one by one, from the next frame on; the editor
    // says how it ended. "" = it starts, else why not.
    std::string render_video(RenderAsk ask) {
        if (!active() || recorder.empty() || render_now_) return "There is nothing to render";
        if (!(studio_active() ? studio->can_export() : screen->can_export())) return "The trim is too short to render";
        if (ask.choice.sound && sound_pending && sound_pending() && !std::exchange(told_sound_pending_, true))
            return "This replay's sound is still being made. Render again now for a video without it, or wait until it says ready.";
        told_sound_pending_ = render_begun_ = false;
        render_error_.clear();
        render_now_ = std::move(ask);
        return {};
    }
    bool told_sound_pending() const { return told_sound_pending_; } // the player waits for it
    bool rendering() const { return render_now_.has_value(); }
    bool render_shows_hud() const { return render_now_ && render_now_->choice.show != demo::RenderShow::no_hud; }
    double render_progress() const { return !render_begun_ ? 0.0 : studio_active() ? studio->export_progress() : screen->export_progress(); } // 0..1
    // The passes before a video's first frame: the picture gets its new size, and the HUD plays the 3.5 s up to that frame (hud_tick), so what
    // was on show where the replay stood is gone and what the ride still showed there is as far as it was.
    static constexpr int render_lead = 28;
    static constexpr double render_lead_step = 0.125;
    double render_step() const { return !render_begun_ ? render_lead_step : render_drawn_ ? 1.0 / render_rate() : 0.0; } // the HUD's seconds since the last pass
    std::uint64_t hud_tick() const {
        const int left = !rendering() ? 0 : studio_active() ? studio->export_lead() : screen->export_lead();
        // (there a pass early: a frame's HUD is laid out before that frame's tick is known)
        return shown_tick_ - std::min(shown_tick_, static_cast<std::uint64_t>(std::max(left - 1, 0) * render_lead_step * 60.0));
    }

    bool active() const { return screen && screen->is_open(); }
    bool studio_active() const { return active() && studio && studio->is_open(); }
    // HOST (the controller cam): the history tick of the frame the editor showed last (Recorder::stamp; 0 when never stamped).
    std::uint64_t shown_tick() const { return shown_tick_; }
    // The same with the blend between the two frames around the playhead (Recorder::tick_at): the weather's clock.
    double shown_at() const { return shown_at_; }
    // How fast the open editor plays (1 = as recorded); 0 while it does not: paused, scrubbing, rendering.
    double play_speed() const {
        if (!studio_active()) return active() ? screen->play_speed() : 0.0;
        return studio->playing() ? studio::speed_at(studio->project(), studio->time()) * .01 : 0.0;
    }
    // One sample of the presentation (Recorder::capture); the take's length follows the recording.
    void capture(double time, bool cut, const render::TransformSnapshot& snapshot, const std::vector<render::Mat4>& joints,
                 const std::optional<render::FreeFlyCamera>& camera, Vec3 hips, const viewer::DebugViewer* actors_from,
                 const std::function<ExtraPtr(bool)>& extra) {
        recorder.capture(time, cut, snapshot, joints, camera, hips, actors_from, extra);
        model.seconds = recorder.seconds();
    }
    // The recording at `t` as this viewer draws it (its skins' rigs, read again when a skin or the recorded joint table changes).
    Sample sample(const viewer::DebugViewer& viewer, double t) {
        if (rigs_skins_ != viewer.skins() || rigs_joints_ != joint_names) {
            rigs_ = Rigs(viewer, joint_names);
            rigs_skins_ = viewer.skins();
            rigs_joints_ = joint_names;
        }
        return recorder.sample(t, rigs_);
    }
    // After the screens are made: the editor's view of the recording (the avatars at a take parameter), the world collision of
    // its cameras (User_ICELITEWorldManager: HandleCollision 0x82682D80 line tests, the TU3 camera fat-line query) and Flow
    // message 145 (leave the editor).
    void wire() {
        model.avatars = [this](double param) { return recorder.avatars(recorder.sample(recorder.first() + param * recorder.seconds())); };
        model.sweep = [this](V3 from, V3 to, float radius) -> std::optional<SweepHit> {
            if (!viewer_) return std::nullopt;
            const auto hit = research::fat_line_query(viewer_->collision(), math::skate(from), math::skate(to), radius);
            if (!hit) return std::nullopt;
            return SweepHit{hit->fraction, math::ice(hit->normal)};
        };
        model.exit_editor = [this] { exit_ = true; };
        model.other_fisheye = [this] { return other_fisheye; };
        model.set_other_fisheye = [this](bool on) { other_fisheye = on; std::cout << "REPLAY_EDITOR other fisheye " << (on ? "on" : "off") << '\n'; };
        model.fisheye_border = [this] { return fisheye_border; };
        model.set_fisheye_border = [this](bool on) { fisheye_border = on; std::cout << "REPLAY_EDITOR fisheye border " << (on ? "on" : "off") << '\n'; };
        if (studio) model.open_advanced = [this] { to_advanced_ = true; };
        if (studio) {
            char* script = nullptr;
            std::size_t script_n = 0;
            if (_dupenv_s(&script, &script_n, "SKATE3_STUDIO_INPUT") == 0 && script) studio->set_script(script); // test hook
            std::free(script);
            studio->links.subject = [this](double t, float smoothing) { return subjects_.subject(t, smoothing); };
            studio->links.exit = [this] { exit_ = true; };
            studio->links.normal_editor = [this] { to_normal_ = true; };
            studio->links.host_message = [this] { return !rendering() && model.take_message ? model.take_message() : std::string(); };
            studio->links.game_overhaul = [this] { return studio_play::game_overhaul_settings(graphics_.game()); };
        }
    }
    // ==== replay studio ==== the Advanced Editor on this recording even while it is closed (Save Replay from the normal editor saves
    // its edit of this ride, not the one of a recording before).
    void sync_studio() { if (studio && !recorder.empty()) studio->set_recording(recording_id(), recorder.seconds()); }
    // While the editor is closed: the next opening hands it the pad it opened with.
    void closed() {
        abort_render(); // the editor left under it (an online round): no half file
        told_sound_pending_ = false;
        pad_seeded_ = false;
        if (studio && studio->is_open()) { studio->close(); if (screen) screen->set_suppressed(false); }
        graphics_.restore(); // ==== replay studio ==== the game's own graphics again
    }
    // One rendered frame with the editor open: the pad (FE ReceiveInput + OnUpdate, BE updates) then the take at the playhead,
    // presented at display rate between the two recorded samples around it, through the editor's ICE camera. True when the
    // editor left (Flow 145; HOST: the recording is kept, Recorder::restore; the host closes its pause stack).
    // `trace` (--replay-trace): one line per presented editor frame.
    bool frame(viewer::DebugViewer& viewer, const Pad& pad, double seconds, bool trace) {
        if (!active()) return false;
        if (screen) screen->mirrored = viewer.world_mirrored(); // ==== mirrored world ====
        if (studio) studio->mirrored = viewer.world_mirrored();
        // ==== replay studio ==== the editor just opened (configured to start advanced), or a switch asked last frame
        if (!pad_seeded_ && advanced_first && studio && !studio->is_open()) to_advanced_ = true;
        if (std::exchange(to_advanced_, false) && studio && !studio->is_open() && !recorder.empty()) {
            studio->open();
            screen->set_suppressed(true);
            studio->hold_pad({pad.buttons, pad.left_trigger, pad.right_trigger, pad.lx, pad.ly, pad.rx, pad.ry}); // the A that picked the row
            mouse_prev_ = viewer.mouse_input();
            pad_seeded_ = true;
            std::cout << "REPLAY_EDITOR Advanced Editor\n";
        }
        if (std::exchange(to_normal_, false) && studio && studio->is_open()) {
            studio->close();
            screen->set_suppressed(false);
            screen->hold_buttons(pad); // (the button that switched is still down)
            viewer.set_replay_fx(std::nullopt);
            graphics_.restore();
            std::cout << "REPLAY_EDITOR Normal Editor\n";
        }
        if (studio_active()) return studio_frame(viewer, pad, seconds, trace);
        viewer_ = &viewer;
        if (!pad_seeded_) { screen->hold_buttons(pad); pad_seeded_ = true; } // the button that opened it (Back / A) is still down
        screen->export_hold = render_begun_ && !std::exchange(render_drawn_, false);
        screen->pad(pad, seconds);
        if (exit_) { exit_ = false; recorder.restore(); model.seconds = recorder.seconds(); return true; }
        if (recorder.empty()) return false;
        render_frame(viewer); // (before this frame is drawn: the sink takes it, or the file is closed)
        const auto& take = screen->take();
        const auto s = sample(viewer, recorder.first() + take.param * take.length);
        shown_tick_ = s.tick;
        shown_at_ = recorder.tick_at(recorder.first() + take.param * take.length);
        viewer.publish(s.snapshot);
        if (joint_names.empty()) viewer.set_character_joint_poses(s.joints);
        else viewer.set_character_joint_poses_named(s.joints, joint_names);
        Recorder::apply_actors(viewer, s.actors); // ==== living world in replays ==== the recorded pedestrians / traffic / AI skaters
        viewer.set_skater_tags(s.tags); // ==== skater tags ====
        const auto av = recorder.avatars(s);
        const auto pose = screen->camera_pose(av);
        const auto eye = screen->resolve_collision(pose, av);
        auto c = editor_camera(pose, eye, take, screen->shake_takes);
        apply_lens_fisheye(viewer, c, pose.lens, other_fisheye, fisheye_border); // HOST: under 24 mm a fisheye
        viewer.set_gameplay_camera(c);
        viewer.set_replay_stream_focus(std::array<Vec3, 2>{c.position, s.hips}); // stream around the camera and the recorded skater
        if (extras) extras(viewer, s, c); // the living world from its recording (UpdateLivingWorldPresentationEntities 827BADD8)
        { // ==== replay-camera-menu ==== the editor's look: the ICELITE user channels' UpdateFrameEnd at the playhead (a value counts only
          // while its interval's *_OVERRIDE is on: 0x82686DF0 / 0x82687FD8 / 0x826888B8 / 0x82688E78) and the Replay Mode flags
            viewer::DebugViewer::ReplayLook look;
            const double p = take.param;
            const auto on = [&](const auto& ch) { return ch.intervals[static_cast<std::size_t>(ch.at(p))].selectors.on != 0; };
            if (on(take.brightness)) { const auto k = take.brightness.value(p); look.brightness_near = k.near_value; look.brightness_far = k.far_value; }
            if (on(take.contrast)) { const auto k = take.contrast.value(p); look.contrast_near = k.near_value; look.contrast_far = k.far_value; }
            if (on(take.saturation)) look.saturate = take.saturation.value(p).near_value;
            if (on(take.tint)) { const auto k = take.tint.value(p); look.tint = std::array<float, 4>{k.near_x, k.near_y, k.far_y, k.far_x}; } // 65 66 69 68
            const auto& mode = screen->replay_mode_flags();
            look.green_screen = mode[0]; look.player_visible = mode[1]; // [2] skaters visible: the recorded AI skaters are drawn whatever it says (MISSING: not wired)
            viewer.set_replay_look(look);
        }
        if (studio_play::replay_bend()) studio_play::apply_bend(viewer, subjects(), take.param * recorder.seconds()); // ==== map bend ====
        ++frames_;
        if (trace && frames_ == 1)
            std::cout << "REPLAY_RECORDING " << recorder.size() << " frames, " << recorder.seconds() << " s, actors " << (recorder.actor_bytes() >> 10)
                      << " KB, in time order " << (recorder.ordered() ? "yes" : "NO") << '\n';
        if (trace) {
            std::cout << "REPLAY_FRAME " << frames_ << " dt " << seconds << " param " << take.param << " t " << (s.time - recorder.first()) << " actors "
                      << s.actors.shown.size() << " mode " << screen->mode() << " clips " << take.camera.count() << " cam "
                      << static_cast<int>(camera_type(take.camera.intervals[static_cast<std::size_t>(take.camera.at(take.param))].selectors))
                      << " scale " << take.time.value(take.param).scale << " shake " << take.shake.value(take.param).type << " heads " << take.start_head << ','
                      << take.end_head << " popup " << (popup && popup->is_open()) << " help " << (help && help->is_open()) << " edit "
                      << screen->camera_edit_active() << " eye " << c.position.x << ',' << c.position.y << ',' << c.position.z << " yaw " << c.yaw
                      << " pitch " << c.pitch << " roll " << c.roll << " fov " << c.fov_y << " hips " << s.hips.x << ',' << s.hips.y << ',' << s.hips.z;
            const auto still = editor_camera(pose, eye, take, {}); // the same frame without the clip's shake
            const Vec3 fa = c.forward(), fb = still.forward();
            std::cout << " shake_deg " << std::acos(std::clamp(fa.x * fb.x + fa.y * fb.y + fa.z * fb.z, -1.f, 1.f)) * 57.29578f << " shake_m "
                      << std::sqrt((c.position.x - still.position.x) * (c.position.x - still.position.x) + (c.position.y - still.position.y) * (c.position.y - still.position.y)
                                   + (c.position.z - still.position.z) * (c.position.z - still.position.z)) << '\n';
        }
        take_shots(viewer);
        return false;
    }

    // ==== replay studio ==== one rendered frame of the reworked editor: the mouse / keyboard / pad, then the recording at its playhead
    // through its camera and look. True when it left (the recording kept, Recorder::restore; the host closes its pause stack).
    bool studio_frame(viewer::DebugViewer& viewer, const Pad& pad, double seconds, bool trace) {
        viewer_ = &viewer;
        auto& st = *studio;
        if (recorder.empty()) return false;
        subjects();
        st.set_recording(recording_id(), recorder.seconds());
        st.set_covered(covered);
        // this frame's input: the viewer's mouse and keys (UI units), the pad
        const auto mouse = viewer.mouse_input();
        studio::ui::Input in;
        in.pointer = mouse.pointer;
        in.left = mouse.left;
        in.middle = mouse.middle;
        in.right = mouse.right;
        in.left_pressed = mouse.left && !mouse_prev_.left;
        in.left_released = !mouse.left && mouse_prev_.left;
        in.right_pressed = mouse.right && !mouse_prev_.right;
        in.right_released = !mouse.right && mouse_prev_.right;
        in.middle_pressed = mouse.middle && !mouse_prev_.middle;
        in.middle_released = !mouse.middle && mouse_prev_.middle;
        in.wheel = mouse.wheel;
        in.look_dx = mouse.look_dx;
        in.look_dy = mouse.look_dy;
        if (mouse.focused && !covered)
            for (int vk = 0; vk < 256; ++vk) {
                in.down[static_cast<std::size_t>(vk)] = viewer.key_down(vk);
                in.pressed[static_cast<std::size_t>(vk)] = viewer.key_pressed(vk);
            }
        in.shift = in.key(0x10); // VK_SHIFT
        in.ctrl = in.key(0x11);  // VK_CONTROL
        in.alt = in.key(0x12);   // VK_MENU
        const studio::PadState p{pad.buttons, pad.left_trigger, pad.right_trigger, pad.lx, pad.ly, pad.rx, pad.ry};
        if (!pad_seeded_) { st.hold_pad(p); pad_seeded_ = true; in.left_pressed = in.right_pressed = in.middle_pressed = false; in.pressed.fill(false); }
        mouse_prev_ = mouse;
        st.export_hold = render_begun_ && !std::exchange(render_drawn_, false);
        st.frame(in, p, seconds);
        render_frame(viewer);
        if (exit_) { exit_ = false; recorder.restore(); model.seconds = recorder.seconds(); viewer.set_replay_fx(std::nullopt); graphics_.restore(); st.close(); screen->set_suppressed(false); return true; }
        const double t = st.time();
        const auto s = sample(viewer, recorder.first() + t);
        shown_tick_ = s.tick;
        shown_at_ = recorder.tick_at(recorder.first() + t);
        viewer.publish(s.snapshot);
        if (joint_names.empty()) viewer.set_character_joint_poses(s.joints);
        else viewer.set_character_joint_poses_named(s.joints, joint_names);
        Recorder::apply_actors(viewer, s.actors);
        viewer.set_skater_tags(s.tags);
        // the camera (kept out of walls when its key asks) and the look
        const auto c = studio_play::camera(viewer, st.camera(), s.hips, st.avoid_walls(), st.look());
        viewer.set_gameplay_camera(c);
        viewer.set_replay_stream_focus(std::array<Vec3, 2>{c.position, s.hips});
        if (extras) extras(viewer, s, c);
        studio_play::apply_look(viewer, st.look(), t, st.packs(), pictures_, st.camera().fov);
        studio_play::apply_bend(viewer, subjects_, t); // ==== map bend ====
        if (graphics_.show(st.project().graphics)) // the edit's Graphics Overhaul (the Graphics tab) while the editor shows it
            std::cout << "STUDIO graphics: the Graphics Overhaul " << studio::overhaul_mode_name(st.project().graphics.overhaul) << '\n';
        ++frames_;
        if (trace) std::cout << "REPLAY_FRAME " << frames_ << " dt " << seconds << ' ' << st.trace_line() << " eye_after_walls " << c.position.x << ','
                             << c.position.y << ',' << c.position.z << '\n';
        take_shots(viewer);
        return false;
    }

private:
    // ==== replay studio ==== the skater's path through the recording (read once per recording), the look's pictures, switches asked
    studio::SubjectTrack subjects_;
    std::uint64_t subject_id_ = 0;
    const studio::SubjectTrack& subjects() {
        if (const std::uint64_t id = recording_id(); id != subject_id_) { subjects_ = studio_play::subject_track(recorder.frames()); subject_id_ = id; }
        return subjects_;
    }
    viewer::DebugViewer::MouseInput mouse_prev_{};
    studio_play::LookPictures pictures_;
    studio_play::GraphicsOverride graphics_; // ==== replay studio ==== the edit's Graphics Overhaul over the game's while the editor is open
    // ==== render video ==== The offline render hands each drawn frame to the writer; `span` says which part of the recording (seconds from its
    // start) the drawn frame covers: that is its sound. The picture is the size asked for (times the supersampling), whatever the window's,
    // and the game's own size, texture filter and vsync are back when it ends.
    std::optional<RenderAsk> render_now_;
    bool told_sound_pending_ = false;
    std::unique_ptr<video::Writer> render_writer_;
    std::array<std::unique_ptr<video::Writer>, 2> render_masks_; // ==== render layers ==== the skater's, the HUD's: as long as the video, no sound
    studio::FrameBlender render_blender_;
    std::array<studio::FrameBlender, 2> mask_blenders_;
    viewer::DebugViewer* render_viewer_ = nullptr; // set while the picture has the video's size
    render::RenderResolution game_resolution_;
    float game_anisotropy_ = 0.f;
    bool game_vsync_ = true;
    bool render_begun_ = false; // the frames go into the file
    bool render_drawn_ = false; // the one shown now is in it
    std::string render_error_;
    std::uint64_t render_written_ = 0;
    double render_from_ = 0.0;  // where the video frame being drawn began (its first exposure)
    bool render_heard_ = false; // some of it had sound
    int render_rate() const { return render_now_ ? static_cast<int>(std::max(render_now_->choice.fps, 1u)) * std::max(render_now_->blur.renders, 1) : 1; }
    std::pair<double, double> render_span() const {
        if (studio_active()) return {studio->time(), studio->export_next_time()}; // (the speed track's slow motion is in the step)
        const double length = screen->take().length;
        return {screen->take().param * length, screen->export_next_param() * length};
    }
    std::filesystem::path mask_file(std::size_t i) const { return demo::mask_path(render_now_->file, render_now_->choice.show, i ? "hud" : "skater"); }
    video::Settings video_settings(const std::filesystem::path& file, std::uint32_t width, std::uint32_t height) const {
        video::Settings vs;
        vs.file = file;
        vs.width = width;
        vs.height = height;
        vs.fps = render_now_->choice.fps;
        vs.quality = render_now_->choice.quality;
        return vs;
    }
    // One drawn frame; the video's frame is there once its last exposure is in.
    void take_frame(const render::Capture& c) {
        const auto [from, to] = render_span();
        if (render_blender_.first()) render_from_ = from;
        if (!render_blender_.add(c.rgba.data(), c.width, c.height)) return;
        if (!render_writer_) {
            auto vs = video_settings(render_now_->file, render_blender_.width(), render_blender_.height());
            vs.sound = export_sound && render_now_->choice.sound;
            render_writer_ = std::make_unique<video::Writer>(vs);
            std::cout << "REPLAY render: " << render_writer_->width() << 'x' << render_writer_->height() << ", " << render_writer_->encoder() << '\n';
        }
        render_writer_->frame(render_blender_.frame().data(), render_blender_.width(), render_blender_.height());
        if (render_writer_->has_sound()) { // from this video frame's first playhead to the next one's
            const auto at = [&](std::uint64_t n) { return n * video::sound_rate / std::max(render_now_->choice.fps, 1u); }; // (by the frame count: no drift)
            std::vector<std::int16_t> lr(static_cast<std::size_t>(at(render_written_ + 1) - at(render_written_)) * 2);
            render_heard_ |= export_sound(recorder.tick_at(recorder.first() + render_from_), recorder.tick_at(recorder.first() + to), lr.data(), lr.size() / 2);
            render_writer_->sound(lr.data(), lr.size() / 2);
        }
        ++render_written_;
    }
    void take_masks(const std::array<const render::Capture*, 2>& drawn) {
        for (std::size_t i = 0; i < drawn.size(); ++i) {
            auto& b = mask_blenders_[i];
            if (!b.add(drawn[i]->rgba.data(), drawn[i]->width, drawn[i]->height)) continue;
            if (!render_masks_[i]) {
                auto vs = video_settings(mask_file(i), b.width(), b.height());
                vs.quality = 100; // (flat pictures: clean edges cost little)
                vs.sound = false;
                render_masks_[i] = std::make_unique<video::Writer>(vs);
            }
            render_masks_[i]->frame(b.frame().data(), b.width(), b.height());
        }
    }
    // ==== ray tracing ==== the video's own (Render Video's Ray Tracing row) over the game's and the edit's; -1: theirs again
    static void video_rays(int rays) {
        if (render::host_video_rays().exchange(rays) != rays) assets::set_host_graphics(assets::host_graphics()); // (read as the settings are handed over)
    }
    void render_begin(viewer::DebugViewer& viewer) {
        render_viewer_ = &viewer;
        render_blender_ = studio::FrameBlender(render_now_->supersample, render_now_->blur);
        mask_blenders_ = {render_blender_, render_blender_};
        render_written_ = 0;
        render_heard_ = false;
        render_drawn_ = false;
        const auto guarded = [this](const auto& take) {
            render_drawn_ = true;
            if (!render_error_.empty()) return;
            try { take(); } catch (const std::exception& e) { render_error_ = e.what(); }
        };
        const auto show = render_now_->choice.show;
        viewer.set_offline_render(1.0 / render_rate(), [this, guarded](const render::Capture& c) { guarded([&] { take_frame(c); }); }, false,
                                  show == demo::RenderShow::world ? render::Layer::world : show == demo::RenderShow::skater ? render::Layer::skater
                                  : show == demo::RenderShow::hud ? render::Layer::hud : render::Layer::all,
                                  [this, guarded](const render::Capture& skater, const render::Capture& hud) { guarded([&] { take_masks({&skater, &hud}); }); });
    }
    // Ends the render: finishes the files, or removes them (cancelled, or they could not be written). What to tell the player.
    std::string render_end(bool cancelled) {
        if (render_viewer_) {
            render_viewer_->set_offline_render(0.0, {});
            render_viewer_->set_render_resolution(game_resolution_);
            render_viewer_->set_max_anisotropy(game_anisotropy_);
            render_viewer_->set_vsync(game_vsync_);
            video_rays(-1);
        }
        std::string line;
        std::array<video::Writer*, 3> files{render_masks_[0].get(), render_masks_[1].get(), render_writer_.get()};
        const bool layered = render_masks_[0] || render_masks_[1];
        try {
            if (cancelled) line = "Render cancelled: nothing was kept";
            else if (!render_error_.empty()) line = "The video could not be written: " + render_error_;
            else if (!render_writer_) line = "No frame was drawn: nothing rendered";
            else {
                for (auto* f : files) if (f) f->close();
                std::error_code ec;
                line = "Video saved: " + io::name_text(render_now_->file.filename()) + " in " +
                       io::name_text(std::filesystem::absolute(render_now_->file, ec).parent_path()) + (layered ? ", with a skater mask and a HUD mask" : "") +
                       (render_now_->choice.sound && !render_heard_ ? ". No sound: this ride's is not there or not ready yet." : "");
                files = {};
            }
        } catch (const std::exception& e) { line = std::string("The video could not be finished: ") + e.what(); }
        for (auto* f : files) if (f) f->abandon();
        if (layered && files[2]) // (a finished one too: a mask is no use without its video)
            for (std::size_t i = 0; i < render_masks_.size(); ++i) { std::error_code ec; io::remove(mask_file(i), ec); }
        std::cout << "REPLAY render done: " << line << " (" << render_written_ << " frames)\n";
        render_writer_.reset();
        render_masks_ = {};
        render_now_.reset();
        render_viewer_ = nullptr;
        render_begun_ = false;
        return line;
    }
    // Each editor frame while a render is asked or runs, after the editor's own step.
    void render_frame(viewer::DebugViewer& viewer) {
        if (!render_now_) return;
        const auto editor = [&](const auto& on) { return studio_active() ? on(*studio) : on(*screen); };
        if (!editor([](const auto& e) { return e.exporting(); })) { // asked: the playhead to the trim's start, the picture to the video's size
            const auto& ask = *render_now_;
            render_viewer_ = &viewer;
            game_resolution_ = viewer.render_resolution();
            game_anisotropy_ = viewer.max_anisotropy();
            game_vsync_ = viewer.vsync();
            const auto factor = static_cast<std::uint32_t>(std::max(ask.supersample, 1));
            render::RenderResolution size;
            size.mode = render::RenderResolution::Mode::fixed;
            size.fixed_extent = {ask.choice.width * factor, ask.choice.height * factor};
            viewer.set_render_resolution(size);
            if (ask.anisotropy > 0.f) viewer.set_max_anisotropy(ask.anisotropy);
            viewer.set_vsync(false); // (no wait for the monitor between two frames)
            if (render::host_ray_tracing_missing().empty()) video_rays(ask.choice.rays);
            editor([this](auto& e) { e.start_export(render_rate(), render_lead); return true; });
            std::cout << "REPLAY render " << io::name_text(ask.file) << ": " << ask.choice.width << 'x' << ask.choice.height << " at " << ask.choice.fps
                      << " frames a second, quality " << ask.choice.quality << ", shows " << demo::render_show_names[static_cast<std::size_t>(ask.choice.show)]
                      << ", ray tracing " << (ask.choice.rays < 0 ? "as in the game" : demo::render_ray_names[static_cast<std::size_t>(ask.choice.rays)])
                      << ", sound " << (ask.choice.sound ? "on" : "off") << ", " << factor << "x supersampling, " << ask.blur.renders << " exposure(s) a frame\n";
            return;
        }
        const bool cancelled = editor([](const auto& e) { return e.export_cancelled(); });
        if (!cancelled && !render_begun_) {
            if (editor([](const auto& e) { return e.export_ready(); })) { render_begin(viewer); render_begun_ = true; }
            return;
        }
        if (!cancelled && render_error_.empty() && !editor([](const auto& e) { return e.export_complete(); })) return;
        const std::string line = render_end(cancelled);
        editor([&](auto& e) { e.end_export(line); return true; });
    }
public:
    // The editor or the game closes under a render: the half file goes (it would not open), and the editor is as before.
    void abort_render() {
        if (!render_now_) return;
        const std::string line = render_end(true);
        if (studio) studio->end_export(line);
        if (screen) screen->end_export({});
    }
private:
    bool to_advanced_ = false, to_normal_ = false;
    std::uint64_t recording_id() const {
        if (recorder.empty()) return 0;
        const auto& f = recorder.frames();
        std::uint64_t h = 1469598103934665603ull;
        const auto mix = [&](std::uint64_t v) { h ^= v; h *= 1099511628211ull; };
        mix(f.size());
        mix(recorder.loads()); // a loaded recording (a demo, a project) is a new one even with the same ticks
        mix(f.front().tick);
        mix(static_cast<std::uint64_t>(std::llround(f.front().time * 1000.0)));
        mix(static_cast<std::uint64_t>(std::llround(f.back().time * 1000.0)));
        return h | 1u;
    }
    // Test hook (scripted runs): SKATE3_REPLAY_SHOTS="DIR|N,N,..." saves a screenshot at those editor frames (counted from 1 per run).
    void take_shots(viewer::DebugViewer& viewer) {
        if (frames_ == 1) {
            shots_.clear();
            char* e = nullptr;
            std::size_t n = 0;
            if (_dupenv_s(&e, &n, "SKATE3_REPLAY_SHOTS") == 0 && e) {
                const std::string v = e;
                const auto bar = v.find('|');
                if (bar != std::string::npos) {
                    shot_dir_ = v.substr(0, bar);
                    std::istringstream in(v.substr(bar + 1));
                    std::string f;
                    while (std::getline(in, f, ',')) if (!f.empty()) shots_.push_back(std::stoull(f));
                }
            }
            std::free(e);
        }
        if (std::find(shots_.begin(), shots_.end(), frames_) != shots_.end()) {
            char name[48];
            std::snprintf(name, sizeof name, "replay_%05llu.png", static_cast<unsigned long long>(frames_));
            viewer.request_screenshot(std::filesystem::path(shot_dir_) / name);
            std::cout << "REPLAY_SHOT " << name << '\n';
        }
    }
    viewer::DebugViewer* viewer_ = nullptr; // the viewer of the last editor frame (the cameras' collision)
    Rigs rigs_;                             // sample()'s, and what they were read from
    std::uint64_t rigs_skins_ = 0;
    std::vector<std::string> rigs_joints_;
    bool exit_ = false;                     // Flow message 145 asked
    bool pad_seeded_ = false;               // frame() has handed the editor the pad it opened with
    std::uint64_t frames_ = 0;
    std::uint64_t shown_tick_ = 0;
    double shown_at_ = 0.0;
    std::vector<std::uint64_t> shots_;
    std::string shot_dir_;
};

} // namespace skate3::replay
