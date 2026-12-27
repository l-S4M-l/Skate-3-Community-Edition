// ==== Classic Look ==== Skate 2's camera (tools/deck_viewer/camera_graph.hpp): its graph and shots from the player's own Skate 2 on
// Skate 3's rig, and the switch in place. Usage: skate3_camera_skate2_tests SKATE3_PROFILE.s3cam. The Skate 2 parts need Skate 2's
// game files (SKATE2_DATA: its disc image or data folder; skipped without them).
#include "camera_graph.hpp"
#include "camera_rides.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <sstream>

using namespace skate3::research;
using skate3::assets::HudGame;
namespace dc = deck_camera_graph;

namespace {
// ---------------------------------------------------------------- without Skate 2
void check_without(const CameraProfile& skate3, const std::filesystem::path& scratch) {
    check(skate3.settings.drop_max_tilt == 70.f, "Skate 3's drop tilt limit is the 70 the code had");
    for (const HudGame game : {HudGame::skate3, HudGame::skate1, HudGame::skate2}) {
        std::ostringstream log;
        auto* const out = std::cout.rdbuf(log.rdbuf());
        CameraRig plain(skate3), styled(skate3);
        dc::CameraLoads loads;
        dc::CameraStyle style(skate3, scratch, loads, 1.f, scratch / "no such folder", scratch / "no such folder");
        bool same = true;
        for (int i = 0; i < 480; ++i) {
            style.use(styled, game);
            loads.wait(); // (the failure comes in play, on the next tick)
            plain.update(subject(kOllie, i, 0), kDt);
            styled.update(subject(kOllie, i, 0), kDt);
            same = same && identical(plain, styled);
        }
        std::cout.rdbuf(out);
        check(same, "Skate 3's camera to the bit with game " + std::to_string(static_cast<int>(game)) + " picked and no files of that game");
        const std::string text = log.str();
        const auto lines = std::count(text.begin(), text.end(), '\n');
        check(lines == (game == HudGame::skate3 ? 0 : 1), "one log line for the missing files, none otherwise: " + text);
    }
}

// ---------------------------------------------------------------- with Skate 2
void check_profile(const CameraProfile& p) {
    check(p.shots.size() == 206, "206 Skate 2 shots, got " + std::to_string(p.shots.size()));
    check(std::all_of(p.shots.begin(), p.shots.end(), [](const auto& s) { return s.second.shot.weights[9] == 0.f; }), "no tenth weight");
    const auto& foot = p.shots.at("offboard_ground").shot;
    check(near_to(foot.distance, 2.f) && near_to(foot.elevation, 15.f * kDeg) && foot.compass_north == 3, "offboard_ground 2 m, 15 deg, compass 3");
    const auto& bail = p.shots.at("wipeout").shot;
    check(near_to(bail.distance, 2.5f) && near_to(bail.elevation, 35.f * kDeg) && bail.compass_north == 5 &&
              near_to(bail.smoothing[0], 1.f) && near_to(bail.smoothing[1], .8f) && near_to(bail.smoothing[2], .9f) && near_to(bail.smoothing[3], .8f),
          "wipeout 2.5 m, 35 deg, compass 5, smoothing 1 / .8 / .9 / .8");
    const auto& high = p.shots.at("bl_high_chase");
    check(high.blend_type == 13 && near_to(high.blend_points[0], -.8f) && near_to(high.blend_points[1], .8f) &&
              high.children[0].find("right") != std::string::npos && high.children[1].find("left") != std::string::npos,
          "bl_high_chase right / left by lean");
    const auto& flat = p.shots.at("chase_flat_slow").shot;
    check(near_to(flat.distance, 1.8f) && near_to(flat.elevation, 7.f * kDeg) && near_to(flat.heading, -160.f * kDeg), "chase_flat_slow 1.8 m, 7, -160");
    check(p.settings.drop_total_time == 3.f && p.settings.drop_max_test == 20.f && p.settings.drop_max_tilt == 45.f,
          "drop predictor: 3 s, 20 m, tilt 45 (" + std::to_string(p.settings.drop_total_time) + ", " + std::to_string(p.settings.drop_max_test) + ", " +
              std::to_string(p.settings.drop_max_tilt) + ")");
    check(p.code == CameraCode::skate2 && p.settings.drop_min_depth == .5f && p.settings.drop_max_depth == 6.f &&
              near_to(p.settings.drop_rise_curve.evaluate(.5f), .99f) && near_to(p.settings.drop_fall_curve.evaluate(.5f), .9f), "from .5 to 6 m, .99 up, .9 down");
}

// Its drop predictor: the tilt by the drop's depth, half a degree a tick at most (0x823BBEE0).
void check_drop(const CameraProfile& skate3, const std::shared_ptr<const dc::GraphCamera>& camera) {
    const auto style = [&](CameraRig& rig) { rig.set_style(camera->profile, dc::pick(camera)); };
    const auto& shot = camera->profile.shots.at("chase_flat_slow").shot; // what bl_chase is at a standstill: 1.8 m away, 7 degrees up
    const float flat = standing(skate3, style, drop_ahead(1000.f, 0.f)).position[1];
    for (const float depth : {.4f, 4.f, 6.f}) {
        const float share = depth > .5f ? (depth - .5f) / 5.5f : 0.f, want = 45.f * camera->profile.settings.drop_tilt_curve.evaluate(share);
        const float higher = standing(skate3, style, drop_ahead(.5f, depth)).position[1] - flat;
        const float got = (std::asin(std::sin(shot.elevation) + higher / shot.distance) - shot.elevation) / kDeg;
        std::printf("DROP %.1f m: %.2f deg, by the disc's curve %.2f\n", depth, got, want);
        check(near_to(got, want, .6f), "a drop of " + std::to_string(depth) + " m tilts by its depth");
    }
}

void check_choices(const std::shared_ptr<const dc::GraphCamera>& camera) {
    const auto expect = [&](const char* what, unsigned type, const auto& edit, const char* shot, float in, float out) {
        Facts v;
        v.host.camera_type = type;
        edit(v);
        const CameraFacts facts{v.host, v.previous, kDt, v.air_time, v.max_height, v.ratio, v.landing, v.transfer, v.frontside, v.launch, v.grind,
                                v.speed, v.centred, v.on_board_ground, v.grinding, v.was_grinding, v.reentry, v.left, v.right};
        const auto c = dc::pick(camera)(facts);
        check(c && c->shot == shot && near_to(c->in, in) && near_to(c->out, out),
              std::string(type ? "High " : "Low ") + what + ": " + (c ? c->state + " " + c->shot + " " + std::to_string(c->in) + "/" + std::to_string(c->out) : "none") +
                  ", expected " + shot);
    };
    const auto hop = [](float height, float landing, float ratio) {
        return [=](Facts& v) { v.air_time = .5f; v.max_height = height; v.landing = landing; v.ratio = ratio; v.on_board_ground = false; };
    };
    const auto grind = [](Facts& v) { v.grinding = true; v.on_board_ground = false; };
    expect("rolling", 0, [](Facts&) {}, "bl_chase", -1, -1);
    expect("turning", 0, [](Facts& v) { v.centred = 0; }, "bl_turning", -1, -1);
    expect("manual", 0, [](Facts& v) { v.host.manual = true; }, "bl_manual", -1, -1);
    expect("hop off a drop", 0, hop(1.2f, -1.5f, .3f), "low_ollie", 1, 1);
    expect("higher hop", 0, hop(1.6f, -1.5f, .3f), "bl_air", -1, .5f);
    expect("slow grind", 0, [&](Facts& v) { grind(v); v.speed = 1.f; }, "stop_grind", 0, 0);
    expect("ledge left", 0, [&](Facts& v) { grind(v); v.left = true; }, "bl_grind_ledge_left", 1, 0);
    expect("grind", 0, grind, "bl_bs_grind", 1, 0);
    expect("on foot", 0, [](Facts& v) { v.host.off_board = true; }, "offboard_ground", -1, -1);
    expect("moving object", 0, [](Facts& v) { v.host.moving_object = true; }, "moving_object", -1, -1);
    expect("running out", 0, [](Facts& v) { v.host.running_out = true; }, "runout", -1, -1);
    expect("bail", 0, [](Facts& v) { v.host.wiping_out = true; }, "wipeout", 0, -1);
    expect("hop", 1, hop(1.2f, -.8f, .3f), "low_ollie", 0, .5f);
    expect("higher hop", 1, hop(1.45f, -.8f, .3f), "bl_high_air", 0, 1);
    expect("grind", 1, grind, "high_grind_left", -1, 0);
    expect("on foot", 1, [](Facts& v) { v.host.off_board = true; }, "high_offboard_ground", -1, -1);
    expect("rolling", 1, [](Facts&) {}, "bl_high_chase", -1, -1);
}

// Skate 2's camera from the first tick: the shots the scripted rides pick, in both camera angles.
void check_rides(const CameraProfile& skate3, const std::shared_ptr<const dc::GraphCamera>& camera) {
    const char* expected[2][kRides]{
        {"bl_chase", "bl_chase", "bl_chase", "low_ollie", "bl_air", "bl_manual", "bl_bs_grind", "bl_grind_ledge_left", "wipeout", "offboard_ground"},
        {"bl_high_chase", "bl_high_chase", "bl_high_chase", "low_ollie", "bl_high_air", "high_manual", "high_grind_left", "high_grind_left", "wipeout", "high_offboard_ground"}};
    for (unsigned type = 0; type < 2; ++type)
        for (int kind = 0; kind < kRides; ++kind) {
            CameraRig rig(skate3);
            rig.set_style(camera->profile, dc::pick(camera));
            const int last = kRide[kind].from + 30;
            bool finite = true;
            for (int i = 0; i <= last; ++i) {
                rig.update(subject(kind, i, type), kDt);
                finite = finite && rig.fov_degrees() > 0.f && std::isfinite(rig.view().position[0] + rig.view().position[1] + rig.view().position[2]);
            }
            const float away = distance(rig.view().position, subject(kind, last, type).com);
            std::printf("RIDE %-4s %-11s %-48s %-22s %.2f m\n", type ? "High" : "Low", kRide[kind].name, rig.state().c_str(), rig.shot().c_str(), away);
            check(rig.shot() == expected[type][kind], std::string(kRide[kind].name) + ": " + rig.shot() + ", expected " + expected[type][kind]);
            check(finite && away > 0.5f && away < 5.f, std::string(kRide[kind].name) + ": the camera is with the skater");
        }
}

// Skate 3 -> Skate 2 -> Skate 3 in each state, against the same ride that never switches. Back after a quarter second (still in the
// state) and after a second and a half (Skate 2's camera has arrived).
void check_switching(const CameraProfile& skate3, const std::shared_ptr<const dc::GraphCamera>& camera) {
    float furthest = 0.f;
    for (unsigned type = 0; type < 2; ++type)
        for (int kind = 0; kind < kRides; ++kind)
            for (const int held : {15, 90}) {
                const int to = kRide[kind].from + 12, back = to + held, end = back + 300;
                CameraRig never(skate3), rig(skate3);
                float step = 0.f, swing = 0.f, step_at = 0.f, away = 0.f, apart = 0.f;
                CamVec was{}, was_never{}, at{}, at_never{};
                bool picked = false;
                for (int i = 0; i < end; ++i) {
                    if (i == to) rig.set_style(camera->profile, dc::pick(camera));
                    if (i == back) rig.set_style(skate3);
                    never.update(subject(kind, i, type), kDt);
                    rig.update(subject(kind, i, type), kDt);
                    if (i == to) picked = rig.state().find("Camera") == 0; // the graph's own state from the first tick
                    apart = distance(rig.view().position, never.view().position);
                    if (i >= to) { // how much more the camera moves and turns in a tick than the unswitched one
                        away = std::max(away, apart);
                        const float more = distance(rig.view().position, was) - distance(never.view().position, was_never);
                        if (more > step) step = more, step_at = static_cast<float>(i - to);
                        swing = std::max(swing, angle(rig.basis()[2], at) - angle(never.basis()[2], at_never));
                    }
                    was = rig.view().position; was_never = never.view().position; at = rig.basis()[2]; at_never = never.basis()[2];
                }
                furthest = std::max(furthest, away);
                const std::string what = std::string(type ? "High " : "Low ") + kRide[kind].name + " held " + std::to_string(held);
                std::printf("SWITCH %-28s step +%.3f m (tick %+.0f) swing +%.2f deg, furthest %.2f m, at the end %.3f m\n", what.c_str(), step, step_at,
                            swing, away, apart);
                check(picked, what + ": Skate 2's graph picks from the switch's tick");
                check(step < 0.15f, what + ": no jump");
                check(swing < 4.f, what + ": no swing");
                check(apart < 0.25f, what + ": back on Skate 3's camera");
                check(rig.shot() == never.shot(), what + ": back on Skate 3's shot " + rig.shot() + " / " + never.shot());
            }
    check(furthest > 0.5f, "the two cameras differ");
}
} // namespace

int main(int argc, char** argv) try {
    if (argc < 2) { std::puts("need Skate 3's PROFILE.s3cam"); return 2; }
    const CameraProfile skate3 = CameraProfile::read(argv[1]);
    const auto scratch = std::filesystem::temp_directory_path() / "skate3_camera_skate2_tests";
    std::filesystem::create_directories(scratch);
    check_without(skate3, scratch);
    if (const auto data = skate3::assets::find_skate2_data()) {
        const auto camera = dc::load_skate2(*data, scratch);
        check_profile(camera->profile);
        std::size_t chooses = 0;
        for (const auto& op : camera->graph.binding.operations) chooses += op.name == "CameraChooseShot";
        check(camera->graph.binding.states.size() == 92 && chooses == 67,
              "92 states and 67 shot choices, got " + std::to_string(camera->graph.binding.states.size()) + " and " + std::to_string(chooses));
        check_choices(camera);
        check_rides(skate3, camera);
        check_older("Skate 2", skate3, [&](CameraRig& rig) { rig.set_style(camera->profile, dc::pick(camera)); });
        check_drop(skate3, camera);
        check_switching(skate3, camera);
        // the game's own path: CameraStyle finds the files itself, and takes the camera away again
        CameraRig rig(skate3);
        dc::CameraLoads loads;
        dc::CameraStyle style(skate3, scratch, loads);
        for (int i = 0; i < 60; ++i) { style.use(rig, HudGame::skate2); if (i == 9) loads.wait(); rig.update(subject(kRolling, i, 0), kDt); }
        check(rig.state().find("CameraLow") == 0, "CameraStyle switches to Skate 2: " + rig.state());
        for (int i = 60; i < 62; ++i) { style.use(rig, HudGame::skate3); rig.update(subject(kRolling, i, 0), kDt); }
        check(rig.state() == "Ground.Forwards", "and back to Skate 3: " + rig.state());
    } else std::puts("no Skate 2 data: its camera is not checked");
    std::puts(failures ? "skate 2 camera: FAILED" : "skate 2 camera ok");
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::printf("FAIL: %s\n", e.what());
    return 1;
}
