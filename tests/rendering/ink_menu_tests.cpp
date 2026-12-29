// SPDX-License-Identifier: GPL-3.0-only
// ==== face / hand tattoos ==== Edit Skater's Face Tattoo and Hand Tattoo screens pressed through button by button, with the real movie, no
// window and no skater built (each frame reports the newest one as shown):
//  - a place takes the hat, glasses and a head mask, or the top and the gloves, off and every way out puts them back on: B, X, the session pulling the player out in
//    the middle of adjusting, a screen opened anew over it; hat and top keep their graphics, a watch beside the gloves and a prop beside the mask stay on;
//  - the sticks move the tattoo of this place and no other, inside its reach, painted again every 2nd tick, and no input waits for it;
//  - at most sixteen; a dropped picture is a tattoo; a deleted one takes its tattoos along;
//  - a woman's screens, and a gender switch: each keeps their own;  a teammate has no such rows;  the arm tattoos work as they did;
//  - a leg tattoo gives the pants back in the colour picked for them, whichever way out.
// Writes only to its temporary folder.
#include "../../viewer/examples/pause_menu_host.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/cas_surface_tattoo.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
using namespace skate3;
using namespace skate3::assets::cac;
namespace fs = std::filesystem;
using assets::FeInput;
static void check(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); std::cout << "ok  " << message << std::endl; }

static assets::SkateTexture square(int red) {
    assets::SkateTexture picture;
    picture.width = picture.height = 32;
    for (int k = 0; k < 32 * 32; ++k) for (const int v : {red, 90, 60, 255}) picture.rgba.push_back(static_cast<std::uint8_t>(v));
    return picture;
}
// three pairs of gloves (wrist items with a mesh of their own; nothing is built here, so the mesh is only a name) and a band without one
static void write_pack(const fs::path& packs) {
    const auto pack = packs / "gloves";
    fs::create_directories(pack / "mod");
    std::string items;
    for (const auto& [name, model, mesh] : {std::tuple{"glove_a", "wristband", true}, {"glove_b", "wristband", true}, {"band", "wristband", false},
                                            {"glove_her", "bracelet_female", true}}) {
        const std::string n = name;
        if (mesh) std::ofstream(pack / "mod" / (n + ".glb"), std::ios::binary) << "glTF";
        if (!assets::write_png_file(pack / "mod" / (n + ".png"), square(40))) throw std::runtime_error("no picture written");
        items += (items.empty() ? "" : ",") + (R"({"id":")" + n + R"(","name":")" + n + R"(","model":")" + model + R"(","image_file":")" + n + R"(.png")") +
                 (mesh ? R"(,"mesh_file":")" + n + R"(.glb")" : std::string()) + "}";
    }
    std::ofstream(pack / "info.json", std::ios::binary) << R"({"id":"gloves","name":"Gloves","type":"cosmetics_texture","cosmetic_data":[)" + items + "]}";
}

int main() try {
    const auto tmp = fs::temp_directory_path() / "skate3-ink-menu-tests", started = fs::current_path();
    fs::remove_all(tmp);
    write_pack(tmp / "packs");
    fs::create_directories(tmp / "run" / "custom-graphics");
    fs::current_path(tmp / "run"); // (the player's own pictures are read beside the working folder)
    if (!assets::write_png_file("custom-graphics/mine.png", square(200))) throw std::runtime_error("no picture written");
    assets::set_custom_cosmetics_dir(tmp / "packs");

    viewer::host::PauseMenuOptions o;
    o.game_big_dir = assets::find_cas_game_file("big/db.big").parent_path();
    o.mute_audio = true;
    auto host = viewer::host::PauseMenuHost::load(o);
    check(host && host->create_skater(), "front end loaded, with Edit Skater");
    auto& screen = *host->create_skater();
    auto& cas = viewer::host::PauseMenuHost::cas_session();
    cas.profile = nullptr;
    cas.record_path = tmp / "cas" / "record.txt";
    check(cas.ensure_loaded(), "the part database");
    assets::set_local_cas_graphics_enabled(true);

    // MenuId and option numbers of assets/src/create_skater.cpp
    constexpr int legs = 5, categories = 6, arm_adjust = 7, leg_adjust = 8, list = 11, main_menu = 15, body_mods = 17, custom_logos = 37, face = 42, hand = 43, adjust = 44;
    constexpr int upper_row = 19, lower_row = 20, left_arm = 29, left_leg = 31, gender_row = 56, face_row = 136, hand_row = 137, first_face = 138, first_hand = 143;
    constexpr std::uint64_t head_camera = 0x379CADECE541E342ull, standing = 0xAD454A0ECD0E2EDFull;
    using Tattoo = Record::Tattoo;
    using Placement = std::array<float, 4>;
    auto& r = cas.record;
    auto& fe = cas.fe;
    const auto run = [&](int n) { for (int i = 0; i < n; ++i) { cas.shown_revision = cas.revision; host->update_for_test(1.0 / 60.0); } };
    const auto press = [&](FeInput key, int frames = 40) { host->input(key); run(frames); };
    const auto menu = [&] { return fe.stack.empty() ? -1 : fe.stack.back(); };
    const auto on = [&](int index, FeInput before, FeInput after) { // the highlight to an entry of the open menu
        for (int i = 0; i < 20 && fe.menus[static_cast<std::size_t>(menu())].current != index; ++i)
            press(fe.menus[static_cast<std::size_t>(menu())].current > index ? before : after, 14);
        check(fe.menus[static_cast<std::size_t>(menu())].current == index, "menu " + std::to_string(menu()) + ": on entry " + std::to_string(index));
    };
    const auto row = [&](int option) { // to a row, and A
        const auto& rows = fe.menus[static_cast<std::size_t>(menu())].options;
        on(static_cast<int>(std::find(rows.begin(), rows.end(), option) - rows.begin()), FeInput::up, FeInput::down);
        press(FeInput::select);
    };
    const auto tile = [&](int index) { on(index, FeInput::left, FeInput::right); }; // to a tattoo of the list (0: Remove Tattoo)
    const auto sticks = [&](float left_y, float right_x, float right_y, float shoulders) { host->cas_analog(0, 0, 0, 0, left_y, right_x, right_y, shoulders); };
    const auto turn = [&](float left, float right, int ticks) { for (int i = 0; i < ticks; ++i) host->cas_analog(0, 0, left, right); };
    const auto open = [&] { host->open_cas(false); run(90); press(FeInput::select, 60); check(menu() == body_mods, "Edit Skater > Body Mods"); };
    const auto retail = [&](int slot) { // a part of the game's for the skater's gender
        for (const int i : cas.parts.by_slot[static_cast<std::size_t>(slot)]) {
            const auto& p = cas.parts.parts[static_cast<std::size_t>(i)];
            const auto g = cas.parts.gender(p);
            if (p.source == assets::CosmeticSource::skate3 && !p.marquee && !assets::custom_cosmetic_by_material(p.material) &&
                g != (r.male ? PartDb::female : PartDb::male) && (slot != hat || p.flag(is_logoable)))
                return i;
        }
        throw std::runtime_error(std::string("no ") + slot_name(slot));
    };
    const auto pack = [&](const std::string& name) {
        for (const int i : cas.parts.by_slot[wrist_item])
            if (const auto* c = assets::custom_cosmetic_by_material(cas.parts.parts[static_cast<std::size_t>(i)].material); c && c->name == name) return i;
        throw std::runtime_error("no pack item " + name);
    };
    const auto start = [](int zone, int location) { return Placement{0.f, assets::cas_ink_spots(zone)[static_cast<std::size_t>(location)].scale, 0.f, 0.f}; };

    const auto as_written = [](const std::vector<Tattoo>& read, const std::vector<Tattoo>& worn) { // (the file has six digits of a number)
        return std::equal(read.begin(), read.end(), worn.begin(), worn.end(), [](const Tattoo& a, Tattoo b) {
            for (std::size_t k = 0; k < 4; ++k) if (std::abs(a.placement[k] - b.placement[k]) < 2e-5f) b.placement[k] = a.placement[k];
            return a == b;
        });
    };

    cas.new_player(true);
    const int cap = r.installed[hat] = retail(hat), shades = r.installed[glasses] = retail(glasses);
    r.set_stamp(0, "logo_test", "00000000deadbeef");
    r.locations[4] = 0;
    r.placements[4] = {0.f, 5.f, .1f, .2f};
    const int top = r.installed[outer_torso];
    r.set_stamp(1, "shirt_test", "00000000deadbee1");
    r.locations[0] = 1;
    r.placements[0] = {.1f, 6.f, .2f, .3f};
    const std::vector<int> wrists{retail(wrist_item), pack("glove_a"), pack("band"), pack("glove_b")};
    r.set_worn(wrist_item, wrists);
    int mask = -1, prop = -1; // the Deerman's balaclava (a prop over the whole head) and another prop
    for (const int i : cas.parts.by_slot[equipment]) (cas.parts.parts[static_cast<std::size_t>(i)].head_mask ? mask : prop) = i;
    check(mask >= 0 && prop >= 0, "a prop over the whole head, and another");
    const std::vector<int> props{prop, mask};
    r.set_worn(equipment, props);
    const auto dressed = [&] {
        return r.installed[hat] == cap && r.installed[glasses] == shades && r.worn(wrist_item) == wrists && r.worn(equipment) == props && fe.ink_zone == 0 && r.stamp(0) &&
               r.stamp(0)->path == "logo_test" && r.placements[4] == Placement{0.f, 5.f, .1f, .2f} && r.installed[outer_torso] == top && !r.topless && !fe.shirt_hidden &&
               r.stamp(1) && r.stamp(1)->path == "shirt_test" && r.locations[0] == 1 && r.placements[0] == Placement{.1f, 6.f, .2f, .3f};
    };

    { // ---- the face
        open();
        const auto rows = fe.menus[body_mods].options;
        const auto at = std::find(rows.begin(), rows.end(), lower_row);
        check(rows.end() - at >= 3 && at[1] == face_row && at[2] == hand_row, "Face Tattoo and Hand Tattoo after Lower Body Tattoo");
        row(face_row);
        check(menu() == face && fe.menus[face].options.size() == assets::cas_ink_spots(assets::ink_zone_face).size() && cas.camera_key == head_camera, "a row for each place, the head's camera");
        row(first_face + 2); // the right cheek
        check(menu() == categories && fe.ink_zone == 5 && fe.ink_location == 2 && cas.camera_key == head_camera && cas.rotation == 0.f, "a place: the categories, and the host knows the place");
        const auto bare = [&] { return r.installed[hat] == -1 && r.installed[glasses] == -1 && r.worn(equipment) == std::vector<int>{prop} && r.worn(wrist_item) == wrists; };
        check(bare(), "the hat, the glasses and the mask are off, the other prop and the gloves on");
        press(FeInput::select);
        check(menu() == list && cas.camera_key == head_camera, "a category: the list, the camera stays on the place");
        press(FeInput::option);
        tile(1);
        press(FeInput::option);
        check(menu() == list && r.tattoos.empty(), "X on Remove Tattoo or on one that is not worn does nothing");
        press(FeInput::select);
        check(menu() == adjust && r.tattoos.size() == 1 && r.tattoos[0].zone == 5 && r.tattoos[0].location == 2 && r.tattoos[0].placement == start(5, 2),
              "A: worn there, where the place starts, and its adjust screen");
        check(!r.stamp(3) && !r.stamp(4) && r.locations[1] == -1 && r.locations[2] == -1, "nothing of it in what the save holds");

        // the sticks (run() is not called meanwhile: nothing reports a skater as shown)
        const auto& p = r.tattoos[0].placement;
        const auto from = cas.revision, swaps = cas.swap_revision;
        std::uint64_t most = 0;
        for (int i = 0; i < 5; ++i) { const auto was = cas.revision; sticks(0, 1.f, 0, 0); most = std::max(most, cas.revision - was); }
        check(cas.revision - from == 2 && most == 1 && cas.swap_revision == swaps && !cas.swapping(), "five ticks: painted again twice, and no input waits for it");
        check(std::abs(p[2] - .003f) < 1e-6f && p[3] == 0.f, "right stick right: 0.6 mm to the right a tick");
        for (int i = 0; i < 6; ++i) sticks(0, 0, 0, 0);
        check(cas.revision - from == 3, "let go: the last tick is painted, once");
        for (int i = 0; i < 2; ++i) sticks(1.f, 0, 1.f, 1.f);
        check(p[3] > .0011f && p[1] < start(5, 2)[1] && std::abs(p[0] - .02f) < 1e-6f, "right stick up: up; left stick up: larger; LB: turns");
        for (int i = 0; i < 1000; ++i) sticks(0, 1.f, 1.f, 0);
        check(std::hypot(p[2], p[3]) <= assets::cas_ink_spots(5)[2].reach * 1.0001f, "it stays inside the place's reach");
        sticks(0, 0, 0, 0);
        const auto still = cas.revision;
        for (int i = 0; i < 10; ++i) sticks(0, 0, 0, 0);
        check(cas.revision == still, "there with the sticks at rest: nothing is painted again");
        press(FeInput::legend);
        check(p == start(5, 2), "Y: where the place starts");

        press(FeInput::option);
        check(menu() == adjust && r.installed[hat] == cap && r.installed[glasses] == shades && r.worn(equipment) == props, "X: the hat, the glasses and the mask back on");
        press(FeInput::option);
        check(bare(), "X again: off");
        press(FeInput::select);
        check(menu() == list, "A: the list");
        press(FeInput::option);
        check(menu() == adjust, "X on the one worn: its adjust screen");
        for (int i = 0; i < 3; ++i) press(FeInput::back); // the list, the categories, the places
        check(menu() == face && dressed() && cas.camera_key == head_camera && cas.body_key == standing, "B out of the place: everything back on, the hat with its graphic");
    }
    { // ---- the same picture at a second place: the sticks move the one of the place that is open, whatever happens to the record's list
        row(first_face);
        press(FeInput::select);
        tile(1);
        press(FeInput::select);
        check(r.tattoos.size() == 2 && r.tattoos[1].location == 0 && r.tattoos[1].path == r.tattoos[0].path, "the same picture on the forehead too");
        std::swap(r.tattoos[0], r.tattoos[1]);
        for (int i = 0; i < 2; ++i) sticks(0, 1.f, 0, 0);
        check(r.tattoos[0].placement[2] > 0.f && r.tattoos[1].placement == start(5, 2), "only the forehead's moves, its place in the list changed or not");
        r.tattoos.erase(r.tattoos.begin());
        sticks(0, 1.f, 0, 0);
        press(FeInput::legend);
        check(r.tattoos.size() == 1 && r.tattoos[0].placement == start(5, 2), "gone from the list: nothing else moves");
        press(FeInput::select);

        press(FeInput::select);
        press(FeInput::select);
        press(FeInput::select);
        check(menu() == list && r.tattoos.size() == 1 && r.tattoos[0].location == 2, "A on one, A keeps it, A on it again: off, still in the list");
        for (const int t : {1, 2}) { tile(t); press(FeInput::select); press(FeInput::select); }
        check(r.tattoos.size() == 3, "two at one place");
        tile(0);
        press(FeInput::select);
        check(menu() == list && r.tattoos.size() == 1 && r.tattoos[0].location == 2, "Remove Tattoo: all at this place, none of another");

        while (r.tattoos.size() < assets::cas_ink_most) r.tattoos.push_back({6, 0, {0.f, 4.f, 0.f, 0.f}, "t" + std::to_string(r.tattoos.size()), "00000000deadbeef"});
        tile(1);
        press(FeInput::select);
        check(r.tattoos.size() == assets::cas_ink_most && menu() == list && screen.popup && screen.popup->text == "#You already wear 16 face and hand tattoos. Take one off first.", "a seventeenth: the game says no");
        press(FeInput::select, 60);
        check(!screen.popup, "A closes that");
        r.tattoos.resize(1);

        screen.local_graphic_imported("local-png:mine.png"); // (what a PNG dropped into the window ends in)
        run(40);
        check(menu() == list && fe.menus[list].current == 1 && fe.ink_zone == 5 && fe.ink_location == 0, "a picture dropped here: the Custom Tattoos, on it, at the same place");
        if (screen.popup) press(FeInput::select, 60); // ("Added mine.png")
        press(FeInput::select);
        check(menu() == adjust && r.tattoos.size() == 2 && r.tattoos[1] == Tattoo{5, 0, start(5, 0), "local-png:mine.png", "01678c4862139059"}, "A puts it on"); // (kCacInvalidPart: no part of the game's)
        press(FeInput::option);
        press(FeInput::back);
        check(menu() == list && r.tattoos.size() == 1 && r.tattoos[0].location == 2 && r.installed[hat] == cap, "B: it is off again, the hat X put back on stays on");
        press(FeInput::select);
        press(FeInput::select);
        for (int i = 0; i < 5 && menu() != body_mods; ++i) press(FeInput::back);
        check(menu() == body_mods && dressed(), "back in Body Mods with everything on");
    }
    int skin = -1; // his bare torso
    { // ---- the hands, and the session moving away in the middle of it
        row(hand_row);
        check(menu() == hand && fe.menus[hand].options.size() == assets::cas_ink_spots(assets::ink_zone_hand).size() && cas.camera_key == standing, "Hand Tattoo: a row for each place");
        row(first_hand + 3);
        const auto bare = [&] {
            return r.topless && r.installed[outer_torso] != top && r.worn(wrist_item) == std::vector<int>{wrists[0], wrists[2]} && r.installed[hat] == cap && r.worn(equipment) == props;
        };
        skin = r.installed[outer_torso];
        check(fe.ink_zone == 6 && fe.ink_location == 3 && bare(), "the right knuckles: the top and both pairs of gloves off; the watch, the band, the hat and the mask stay on");
        press(FeInput::back);
        check(menu() == hand && dressed(), "B: the top and the gloves back on, in their order, the top with its graphic");
        press(FeInput::select);
        press(FeInput::select);
        tile(1);
        press(FeInput::select);
        check(menu() == adjust && r.tattoos.size() == 3 && r.tattoos[2].zone == 6 && r.tattoos[2].location == 3, "a tattoo on them");
        press(FeInput::option);
        check(menu() == adjust && r.installed[outer_torso] == top && !r.topless && r.worn(wrist_item) == wrists, "X: the top and the gloves back on, together");
        press(FeInput::option);
        check(bare(), "X again: off, together");
        turn(1.f, 0, 80);
        check(cas.rotation > .5f && cas.rotation < 1.f, "LT stops before his leg comes between the right hand and the camera");
        turn(0, 1.f, 80);
        check(cas.rotation < -2.5f && cas.rotation > -3.2f, "RT goes round to the palm");
        sticks(0, 1.f, 0, 0); // (a tick not painted yet)
        const auto worn = r.tattoos;
        screen.finish_now();
        check(!cas.active && dressed(), "pulled out while adjusting: everything back on");
        Record kept;
        check(kept.load(cas.record_path, cas.parts) && kept.installed[hat] == cap && kept.installed[glasses] == shades && kept.worn(wrist_item) == wrists &&
                  kept.worn(equipment) == props && kept.stamp(0) && as_written(kept.tattoos, worn) && kept.installed[outer_torso] == top && !kept.topless && kept.stamp(1),
              "and in the saved record, with the three tattoos");
    }
    { // ---- the top and the gloves in step for one who came in without some of it
        const Record was = r;
        for (const bool gloves : {false, true}) {
            r = was;
            const std::vector<int> came_with = gloves ? std::vector<int>{wrists[1]} : std::vector<int>{};
            r.set_worn(wrist_item, came_with);
            r.installed[outer_torso] = skin;
            r.topless = true;
            open();
            row(hand_row);
            row(first_hand);
            press(FeInput::select);
            tile(1);
            press(FeInput::select);
            check(menu() == adjust && r.topless && r.worn(wrist_item).empty() && !fe.shirt_hidden, "the left hand");
            const auto revision = cas.revision;
            press(FeInput::option);
            check(r.worn(wrist_item) == came_with && r.topless && r.installed[outer_torso] == skin && (gloves || cas.revision == revision), gloves ? "X: the gloves on, still no top" : "nothing to put on: X does nothing");
            press(FeInput::option);
            check(r.worn(wrist_item).empty() && r.topless, "X again");
            turn(1.f, 0, 80);
            check(cas.rotation > 3.f, "the left hand turns all the way round");
            for (int i = 0; i < 5 && menu() != body_mods; ++i) press(FeInput::back);
            check(r.worn(wrist_item) == came_with && r.topless && r.installed[outer_torso] == skin, "out again as they came in");
        }
        r = was;
        open();
        row(hand_row);
        row(first_hand + 1);
        check(fe.shirt_hidden && r.topless, "the right hand: the top off");
        open();
        check(dressed(), "a screen opened anew over it: everything back on");
    }
    { // ---- the arm tattoos are as they were
        open();
        row(upper_row);
        const int shirt = r.installed[outer_torso];
        row(left_arm);
        check(menu() == categories && fe.ink_zone == 0 && fe.tattoo_location == 2 && fe.shirt_hidden && r.topless && r.installed[hat] == cap, "Upper Body Tattoo > Left arm: the shirt off");
        press(FeInput::select);
        check(cas.camera_key == 0x732BFDDF02869F89ull, "the list's own camera");
        tile(1);
        press(FeInput::select);
        check(menu() == arm_adjust && r.stamp(3) && r.locations[1] == 2 && r.tattoos.size() == 3 && cas.camera_key == 0xBB4783E9DB0E4647ull, "the zone's own tattoo, its adjust screen and camera");
        const auto was = r.placements[1];
        const auto revision = cas.revision;
        sticks(1.f, 1.f, 0, 1.f);
        check(std::abs(r.placements[1][0] - was[0] - .01f) < 1e-6f && std::abs(r.placements[1][2] - was[2] + .005f) < 1e-6f && r.placements[1][1] < was[1] && cas.revision == revision,
              "the sticks move it live, without a rebuild");
        const auto first = r.stamp(3)->path;
        press(FeInput::select);
        tile(2);
        press(FeInput::select);
        check(r.tattoos.size() == 4 && r.tattoos[3].zone == 1 && r.tattoos[3].path == first && r.stamp(3)->path != first, "a second one takes the zone's slot, the first joins the others");
        open(); // the screen torn down over it and opened anew
        check(!fe.shirt_hidden && r.installed[outer_torso] == shirt && !r.topless, "a screen opened anew: the shirt back on");

        // a picture worn on the arm and on the face is deleted (X in Custom Logos): both go, the arm keeps its other tattoo
        r.set_stamp(3, "local-png:mine.png", "01678c4862139059");
        fe.stack = {main_menu, 1, 12, custom_logos};
        host->open_cas(true); // (as the host opens it over a reloaded set: on the menus it was on)
        run(60);
        check(menu() == custom_logos && fe.local_graphics.size() == 1, "Custom Logos, on the picture");
        press(FeInput::option);
        check(screen.popup.has_value(), "X asks");
        press(FeInput::select, 60);
        check(fs::is_empty("custom-graphics") && std::none_of(r.tattoos.begin(), r.tattoos.end(), [](const Tattoo& t) { return t.path == "local-png:mine.png"; }) &&
                  r.tattoos.size() == 2 && r.stamp(3) && r.stamp(3)->path == first && r.locations[1] == 2,
              "Yes: the face's is gone, the arm's other tattoo has the zone's slot");
    }
    { // ---- a leg tattoo: the white shorts in their own colours, then the pants in the colour picked for them
        const Record was = r;
        for (const int i : cas.parts.by_slot[pants])
            if (const auto& p = cas.parts.parts[static_cast<std::size_t>(i)]; p.source == assets::CosmeticSource::skate3 && p.flag(is_colourizable) && cas.parts.gender(p) != PartDb::female)
                r.installed[pants] = i;
        const int jeans = r.installed[pants];
        r.colours[9] = "#204080";
        r.colours[12] = "#3A7F21";
        const auto colours = r.colours;
        const auto shorts = [&] { return fe.pants_swapped && r.installed[pants] != jeans && r.colours[12].empty(); };
        const auto back_on = [&] { return !fe.pants_swapped && r.installed[pants] == jeans && r.colours == colours; };
        const auto leg = [&] {
            open();
            row(lower_row);
            row(left_leg);
            check(menu() == categories && shorts(), "Lower Body Tattoo > Left leg: the white shorts, not in the pants' colour");
        };
        leg();
        press(FeInput::back);
        check(menu() == legs && back_on(), "B: the pants back on in their colour");
        press(FeInput::select);
        press(FeInput::select);
        tile(1);
        press(FeInput::select);
        check(menu() == leg_adjust && shorts() && r.stamp(4), "a tattoo on the leg");
        press(FeInput::option);
        check(menu() == leg_adjust && back_on(), "X: the pants in their colour");
        press(FeInput::option);
        check(shorts(), "X again: the shorts");
        press(FeInput::select);
        for (int i = 0; i < 5 && menu() != body_mods; ++i) press(FeInput::back);
        check(menu() == body_mods && back_on(), "A, and out: the pants in their colour");
        leg();
        open();
        check(back_on(), "a screen opened anew over it: the pants in their colour");
        leg();
        screen.finish_now();
        Record kept;
        check(back_on() && kept.load(cas.record_path, cas.parts) && kept.installed[pants] == jeans && kept.colours == colours && kept.stamp(4), "pulled out: the pants in their colour, in the saved record too");
        r = was;
    }
    { // ---- the gender switch: each keeps their own; a woman's screens
        const auto his = r.tattoos;
        const auto switch_gender = [&] {
            const bool male = r.male;
            row(gender_row);
            check(screen.popup.has_value(), "Gender asks");
            press(FeInput::select, 60);
            check(r.male != male && menu() == body_mods, male ? "she is on" : "he is on");
        };
        open();
        switch_gender();
        check(r.tattoos.empty(), "a new woman wears none of his tattoos");
        const int beanie = r.installed[hat] = retail(hat), glove = r.installed[wrist_item] = pack("glove_her"), her_top = r.installed[outer_torso];
        for (const auto& [option, place, zone, location] : {std::tuple{face_row, first_face + 4, 5, 4}, {hand_row, first_hand, 6, 0}}) {
            row(option);
            row(place);
            check(r.installed[hat] == (zone == 5 ? -1 : beanie) && r.installed[wrist_item] == (zone == 6 ? -1 : glove) && r.topless == (zone == 6), zone == 5 ? "her hat off" : "her top and gloves off");
            press(FeInput::select);
            tile(1);
            press(FeInput::select);
            check(menu() == adjust && r.tattoos.back().zone == zone && r.tattoos.back().location == location && r.tattoos.back().placement == start(zone, location), "a tattoo of hers");
            press(FeInput::select);
            for (int i = 0; i < 5 && menu() != body_mods; ++i) press(FeInput::back);
            check(r.installed[hat] == beanie && r.installed[wrist_item] == glove && r.installed[outer_torso] == her_top && !r.topless, "her hat, top and gloves on");
        }
        const auto hers = r.tattoos;
        check(hers.size() == 2, "her two tattoos");
        switch_gender();
        check(r.tattoos == his && dressed(), "his own again");
        switch_gender();
        check(r.tattoos == hers, "and hers");
        screen.finish_now();
        Record kept;
        check(kept.load(cas.closet_file(true), cas.parts) && kept.male && as_written(kept.tattoos, his), "his are kept with his outfit");
        check(kept.load(cas.record_path, cas.parts) && !kept.male && as_written(kept.tattoos, hers), "hers are the skater's");
    }
    { // ---- a teammate: the save alone keeps them, and it has no place for these
        cas.cac_slot = 1;
        open();
        const auto& rows = fe.menus[body_mods].options;
        check(std::find(rows.begin(), rows.end(), lower_row) != rows.end() && std::find(rows.begin(), rows.end(), face_row) == rows.end() && std::find(rows.begin(), rows.end(), hand_row) == rows.end(),
              "a teammate has no Face Tattoo and Hand Tattoo");
    }
    host.reset();
    fs::current_path(started);
    fs::remove_all(tmp);
    std::cout << "face / hand tattoo menus: all checks passed\n";
    return 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
