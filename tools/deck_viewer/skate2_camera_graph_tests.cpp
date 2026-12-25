// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== Skate 2's camera graph from the player's own files (skate2_camera_graph.hpp): every condition is known, every
// shot is in the camera profile made from the same copy, and a table of situations gets the shots the file gives them. Skips without the files.
// Usage: skate3_skate2_camera_graph_tests SKATE2_PROFILE.s3cam
#include "skate2_camera_graph.hpp"

#include <cstdio>
#include <filesystem>
#include <set>

using namespace skate3;
using Facts = research::CameraGraphFacts;

int main(int argc, char** argv) {
    if (argc < 2 || !assets::find_skate2_data() || !std::filesystem::exists(argv[1])) {
        std::printf("skate 2 camera graph skipped: no Skate 2 copy or no profile of it\n");
        return 0;
    }
    int failures = 0;
    const auto check = [&](bool ok, const std::string& what) { if (!ok) { ++failures; std::printf("FAIL %s\n", what.c_str()); } };
    try {
        const auto graph = viewer::with_skate2_archive("miscload.big", [](auto read) { return viewer::Skate2CameraGraph(read("data/script/camera/Default_cameragraph.stategraph")); });
        const auto profile = research::CameraProfile::read(argv[1]);
        const auto shots = graph.shots();
        check(shots.size() > 40, "both angles are there");
        for (const auto& shot : shots) check(profile.shots.contains(shot), "shot " + shot);

        const auto expect = [&](const char* state, const char* shot, float in, float out, const std::function<void(Facts&)>& set) {
            Facts f; f.on_ground = true; f.centred_time = 9; set(f);
            const auto c = graph(f);
            check(c.state.ends_with(state) && c.shot == shot && c.in == in && c.out == out, std::string(state) + ": " + c.state + " " + c.shot + " " + std::to_string(c.in) + " " + std::to_string(c.out));
        };
        expect("OnBoard.Ground.Forwards", "bl_chase", -1, -1, [](Facts&) {});
        expect("OnBoard.Ground.Turning", "bl_turning", -1, -1, [](Facts& f) { f.centred_time = .1f; f.subject_speed = 1.1f; });
        expect("OnBoard.Ground.Forwards", "bl_chase", -1, -1, [](Facts& f) { f.centred_time = .1f; f.subject_speed = -5; });
        expect("OnBoard.Ground.Manual", "bl_manual", -1, -1, [](Facts& f) { f.manual = true; });
        expect("OnBoard.Ground.Forwards", "bl_chase", -1, -1, [](Facts& f) { f.manual = true; f.launch_incline = 45; });
        expect("OnBoard.Road.RoadStraight", "bl_road", -1, -1, [](Facts& f) { f.on_road = true; });
        expect("OnBoard.Air.LowOllie", "low_ollie", 1, 1, [](Facts& f) { f.on_ground = false; f.air_time = .5f; f.height_distance_ratio = .46f; });
        expect("OnBoard.Air.DefaultAir", "bl_air", -1, .5f, [](Facts& f) { f.on_ground = false; f.air_time = .5f; f.height_distance_ratio = .47f; });
        expect("OnBoard.GrindExitLowOllie", "low_ollie", 1, -1, [](Facts& f) { f.on_ground = false; f.air_time = .5f; f.was_grinding = true; });
        expect("OnBoard.Air.Reentry.Frontside.FrontsideAir", "bl_reentry_fs", -1, .5f, [](Facts& f) { f.on_ground = false; f.air_time = 1.4f; f.max_height = 1; f.reentry = true; f.frontside_angle = -.1f; });
        expect("OnBoard.Grinding.GrindingStop", "stop_grind", 0, 0, [](Facts& f) { f.grinding = true; f.subject_speed = -2; f.grind_incline = 5; });
        expect("OnBoard.Grinding.GrindingLedgeRight", "bl_grind_ledge_right", 1, 0, [](Facts& f) { f.grinding = f.ledge_right = true; f.subject_speed = 3; });
        expect("OnBoard.Grinding.GrindingDefault", "bl_bs_grind", 1, 0, [](Facts& f) { f.grinding = true; f.subject_speed = 3; });
        expect("OnBoard.HandPlant.Backside", "handplant_bs", -1, .5f, [](Facts& f) { f.handplant = true; });
        expect("MovingObject", "moving_object", -1, -1, [](Facts& f) { f.moving_object = true; });
        expect("OffBoard.Default", "offboard_ground", -1, -1, [](Facts& f) { f.offboard = true; });
        expect("OffBoard.RunningOut", "runout", -1, -1, [](Facts& f) { f.offboard = f.running_out = true; f.previous_shot = "bl_turning"; });
        expect("OffBoard.Default", "offboard_ground", -1, -1, [](Facts& f) { f.offboard = f.running_out = true; f.previous_shot = "bl_air"; });
        const auto high = [](const std::function<void(Facts&)>& set) { return [set](Facts& f) { f.camera_type = 1; set(f); }; };
        expect("OnBoard.Ground.Forwards", "bl_high_chase", -1, -1, high([](Facts& f) { f.centred_time = .1f; f.subject_speed = 5; }));
        expect("OnBoard.Air.DefaultAir", "bl_high_air", 0, 1, high([](Facts& f) { f.air_time = .5f; f.launch_incline = -3; }));
        expect("OnBoard.Grinding.GrindingDefault", "high_grind_left", -1, 0, high([](Facts& f) { f.grinding = f.ledge_right = true; f.subject_speed = 3; }));
        expect("WipeOut", "wipeout", 0, -1, high([](Facts& f) { f.wiping_out = f.grinding = f.offboard = true; }));
        expect("OffBoard.OffboardAir.offboard_air", "offboard_air", -1, 1, high([](Facts& f) { f.air_offboard = f.offboard = true; f.air_time = .5f; f.max_height = 2; }));
        expect("OffBoard.Default", "high_offboard_ground", -1, -1, high([](Facts& f) { f.air_offboard = f.offboard = true; f.max_height = 2; })); // no air state fits
    } catch (const std::exception& e) {
        check(false, e.what());
    }
    if (!failures) std::printf("skate 2 camera graph: every situation gets its shot\n");
    return failures ? 1 : 0;
}
