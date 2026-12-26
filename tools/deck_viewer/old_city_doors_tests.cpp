// SPDX-License-Identifier: GPL-3.0-only
// ==== walk-in doors ==== The walk-in teleporters in Free Play (Community Edition's only mode, where every one was shut until
// 2026-12-25): Skate 1's and Skate 2's bound to a world's boxes and locators (old_city_doors.hpp), Skate 3's `teleports` challenges, a
// park's pairs; when they open and when they stay shut. With the player's Skate 1 / Skate 2 (env SKATE1_DATA / SKATE2_DATA, or where
// the game looks for them): every door of both cities is read.
#include "old_city_doors.hpp"
#include "skate3/assets/skate1_challenges.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/missions/skate2_challenge.hpp"

#include <iostream>
#include <set>

using namespace skate3;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    if (!ok) ++failures, std::cerr << "FAIL: " << what << '\n';
}
constexpr assets::ParkRows at(float x, float y, float z) { return {{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {x, y, z}}}; }
assets::ParkLocation locator(std::string name, assets::ParkRows rows, std::vector<assets::ParkRows> slots = {}) {
    assets::ParkLocation l;
    l.name = std::move(name); l.rows = rows; l.spawn_slots = std::move(slots);
    return l;
}
} // namespace

int main() try {
    using Host = viewer::host::MissionHost;
    using View = assets::MissionEntryModel::View;
    // a world with one of two doors' boxes: a quarter turn about y, 4 m x 2 m x 1 m, 0.5 m rounded
    assets::MissionSpatialIndex world;
    auto& box = world.volumes[7];
    box.instance_id = 7; box.rows = {{{0.f, 0.f, -1.f}, {0.f, 1.f, 0.f}, {1.f, 0.f, 0.f}, {100.f, 10.f, 50.f}}}; box.half_extent = {4.f, 2.f, 1.f}; box.fatness = .5f;
    world.locations["way_in"] = locator("Way_In", at(1.f, 2.f, 3.f), {at(200.f, 5.f, 60.f), at(210.f, 5.f, 60.f)});
    world.locations["door_sign"] = locator("Door_Sign", at(100.f, 12.f, 50.f));
    const std::unordered_map<std::string, assets::ParkLocation> elsewhere{{"ramp", locator("Ramp", at(-3.f, 40.f, 0.f))}};
    std::vector<assets::WalkInDoor> records{{"hall", "ID_ENTER", "ID_HALL", "ID_ENTER_HALL?", 7, "Door_Sign", {{"", "Way_In"}, {"ID_RAMP", "Ramp"}, {"ID_GONE", "gone"}}},
                                            {"other_world", "ID_ENTER", "ID_OTHER", "", 8, "", {{"", "Way_In"}}}};
    const auto doors = old_city_doors::bind(records, world, elsewhere, false);
    check(doors.size() == 1 && doors[0].id == "hall" && !doors[0].on_board, "only the door whose box is in this world");
    check(doors[0].exits.size() == 2 && doors[0].exits[0].at[12] == 200.f && doors[0].exits[1].at[13] == 40.f && doors[0].exits[1].title == "ID_RAMP",
          "the exits: a locator's first spawn slot, a locator the world itself lacks, none that is nowhere");
    check(doors[0].sign && (*doors[0].sign)[1] == 12.f, "its sign");
    check(doors[0].box.contains({100.f, 10.f, 54.4f}) && !doors[0].box.contains({104.4f, 10.f, 50.f}) && doors[0].box.contains({101.4f, 10.f, 50.f}), "the box as it is turned, its rounding with it");

    // the game's own host: Free Play, with a `teleports` challenge of Skate 3's and a park's pair beside the door
    missions::Catalog catalog;
    catalog.format_version = 21;
    catalog.career_start = {{"Actions.ActivateAction", "none"}}; // (no career has opened the door)
    auto& mission = catalog.missions.emplace_back();
    mission.id = "tele_test"; mission.title = "ID_STADIUM"; mission.family = "teleports"; mission.district = "DIST_University";
    mission.start.emplace();
    missions::Volume volume;
    volume.id = 9; volume.supported = true; volume.center = {0.f, 0.f, 0.f}; volume.half = {2.f, 2.f, 2.f}; volume.axes = {{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}}};
    mission.volumes = {volume};
    mission.teleport.emplace();
    mission.teleport->volume = 9; mission.teleport->title_id = "ID_STADIUM";
    auto tutorial = mission; // PCU Training has two on one spot
    tutorial.id = "tele_world_to_prog_park"; tutorial.title = "ID_TUTORIAL";
    catalog.missions.push_back(std::move(tutorial));
    auto lift = catalog.missions.front(); // one that stays in its world (the Skate School's "Back to the top")
    lift.id = "tele_sksc_01"; lift.title = "ID_TOP"; lift.teleport->stream = "dist_university"; lift.teleport->volume = lift.volumes[0].id = 10;
    lift.volumes[0].center = {900.f, 0.f, 0.f};
    catalog.missions.push_back(std::move(lift));
    Host host(std::move(catalog), {}, "", "DIST_University", false, true);
    host.set_doors(doors);
    host.set_park_teleports({{{1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 500.f, 0.f, 0.f, 1.f}, {1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 600.f, 0.f, 0.f, 1.f}}});
    std::uint64_t tick = 0;
    const auto prompt = [&](missions::Point point) { // what the sign-up HUD says there
        host.step(point, ++tick);
        assets::MissionEntryModel model;
        host.fill(model);
        return model.view == View::nearby ? model.title : std::string();
    };
    const auto press = [&](bool paused = false) { host.input(0, false, false, paused); return host.input(XINPUT_GAMEPAD_DPAD_UP, false, false, paused); };
    const missions::Point street{50.f, 0.f, 50.f}, hall{100.f, 10.f, 50.f}, stadium{0.f, 1.f, 0.f}, pair{501.f, 1.f, 0.f};

    check(prompt(street).empty() && !press() && !host.door_exit(), "no prompt and no D-pad up away from a door");
    check(prompt(hall) == "ID_ENTER" && host.door_exit() && (*host.door_exit())[12] == 200.f, "the door's prompt in its box, and where it leads");
    check(!press(true) && !host.take_door(), "not in a menu");
    const bool opened = press();
    const auto* taken = host.take_door();
    check(opened && taken && taken->id == "hall" && taken->question == "ID_ENTER_HALL?" && !host.take_door(), "D-pad up hands the door over, once");
    check(!host.input(XINPUT_GAMEPAD_DPAD_UP, false, false, false), "a held D-pad opens nothing again");
    check(prompt(stadium) == "ID_STADIUM" && press() && host.take_teleport_request() == "tele_test", "Skate 3's own doors are open in Free Play");
    check(host.door_shown("hall") && host.door_shown("tele_test") && !host.door_shown("nothing"), "their signs");
    check(!host.door_shown("tele_world_to_prog_park"), "PCU Training's tutorial door is shut, as a finished career leaves it");
    // (a box that hangs over the ground, as the Mega Compound's first: his upper body is in it)
    check(prompt({0.f, -3.f, 0.f}) == "ID_STADIUM" && prompt({100.f, 6.5f, 50.f}) == "ID_ENTER" && prompt({0.f, -4.5f, 0.f}).empty(), "a box his feet do not reach");
    check(prompt(pair) == "ID_COMMON_TELEPORT" && press() && host.take_park_teleport() && host.take_teleport_matrix().value_or(std::array<float, 16>{})[12] == 600.f, "a park's teleporter");

    host.set_online_game(true);
    check(prompt(stadium).empty() && !press() && !host.door_shown("tele_test"), "online: a door to another world is shut");
    check(prompt(hall) == "ID_ENTER" && host.door_shown("hall") && prompt({900.f, 1.f, 0.f}) == "ID_TOP" && host.door_shown("tele_sksc_01"), "online: one that stays in the world is open");
    host.set_online_game(false);
    host.set_doors_open(false); // a round, a spectated player, a played demo
    check(prompt(hall).empty() && !press() && !host.take_door() && !host.door_shown("hall") && prompt(pair).empty(), "shut while something else has the player");

    if (const auto data = assets::find_skate1_data()) {
        std::set<std::string> ids, places;
        const auto small = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
        for (const auto& l : assets::skate1_world_locations(*data)) places.insert(small(l.name));
        for (const auto& d : assets::skate1_doors(*data)) {
            ids.insert(d.id);
            check(d.sign.empty() ? d.id == "xgames_downelevator" : places.contains(small(d.sign)), "where the sign of Skate 1's " + d.id + " stands is in BAM.loc");
            check(d.volume && d.exits.size() == 1 && !d.prompt.empty() && !d.title.empty() && !d.question.empty(), "Skate 1's " + d.id);
        }
        check(ids == std::set<std::string>{"plan_b_entrance", "plan_b_exit", "xgames_entrance", "xgames_exit", "xgames_upelevator", "xgames_downelevator", "matrix_upelevator", "matrix_downelevator",
                                           "dannyway_ambulance", "dannyway_taxi"}, "Skate 1's ten doors");
    } else std::cout << "no Skate 1 data: its doors are not checked\n";
    if (const auto data = assets::find_skate2_data()) {
        std::set<std::string> ids;
        for (const auto& d : missions::skate2_doors(missions::Skate2Database(*data / "db" / "db.big"))) {
            ids.insert(d.id);
            check(d.volume && d.exits.size() == (d.id == "c_3b_01_teleport_stadium_ramps" ? 4u : 1u) && !d.prompt.empty() && !d.question.empty() && !d.sign.empty(), "Skate 2's " + d.id);
        }
        ids.erase("dlc_maloof_teleport_ramp"); // (a DLC pack's)
        check(ids == std::set<std::string>{"teleport_dyrdek_apartment", "c_3b_02_teleport_stadium_out", "c_3b_01_teleport_stadium_in", "c_3b_01_teleport_stadium_ramps", "m_08_01_teleport_trainingfacility_out",
                                           "m_08_01_teleport_trainingfacility_in"}, "Skate 2's six doors");
    } else std::cout << "no Skate 2 data: its doors are not checked\n";

    std::cout << (failures ? "old city doors: FAILED\n" : "old city doors ok\n");
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << '\n';
    return 1;
}
