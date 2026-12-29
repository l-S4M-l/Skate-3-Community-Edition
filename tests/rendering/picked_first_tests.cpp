// SPDX-License-Identifier: GPL-3.0-only
// ==== picked first ==== Edit Skater's grids pressed through with the real movie, no window and no skater built (each frame reports the newest
// one as shown). A grid opens with what is on before the rest, after its remove entry: every one of a multi-select list, an item worn in
// another of its wear styles, the tattoo of the place, the graphic on the item. A in a grid moves nothing; opened again it is sorted anew.
// Writes only to its temporary folder.
#include "../../viewer/examples/pause_menu_host.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include <iostream>
using namespace skate3;
using namespace skate3::assets::cac;
namespace fs = std::filesystem;
using assets::FeInput;
static void check(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); std::cout << "ok  " << message << std::endl; }

int main() try {
    const auto tmp = fs::temp_directory_path() / "skate3-picked-first-tests", started = fs::current_path();
    fs::remove_all(tmp);
    fs::create_directories(tmp / "custom-graphics");
    fs::current_path(tmp); // (the player's own pictures are read beside the working folder)
    assets::SkateTexture square;
    square.width = square.height = 32;
    square.rgba.assign(32 * 32 * 4, 200);
    for (const char* name : {"a.png", "b.png"})
        if (!assets::write_png_file(fs::path("custom-graphics") / name, square)) throw std::runtime_error("no picture written");

    viewer::host::PauseMenuOptions o;
    o.game_big_dir = assets::find_cas_game_file("big/db.big").parent_path();
    o.mute_audio = true;
    auto host = viewer::host::PauseMenuHost::load(o);
    check(host && host->create_skater(), "front end loaded, with Edit Skater");
    auto& cas = viewer::host::PauseMenuHost::cas_session();
    cas.profile = nullptr;
    cas.record_path = tmp / "cas" / "record.txt";
    check(cas.ensure_loaded(), "the part database");
    assets::set_local_cas_graphics_enabled(true);
    cas.new_player(true);

    // MenuId and option numbers of assets/src/create_skater.cpp
    constexpr int grid = 10, tattoo_grid = 11, brand_grid = 13, edit_clothing = 30, logo_grid = 37, remove = -2;
    constexpr int body_mods = 0, merchandise = 1, accessories = 2, hats = 4, rings = 44, props = 123, upper_tattoo = 19, left_arm = 29, add_graphic = 103, brands = 101, logos = 115, custom_texture = 133, belts = 121;
    auto& db = cas.parts;
    auto& r = cas.record;
    auto& fe = cas.fe;
    const auto run = [&](int n) { for (int i = 0; i < n; ++i) { cas.shown_revision = cas.revision; host->update_for_test(1.0 / 60.0); } };
    const auto press = [&](FeInput key, int frames = 40) { host->input(key); run(frames); };
    const auto menu = [&] { return fe.stack.empty() ? -1 : fe.stack.back(); };
    const auto current = [&] { return fe.menus[static_cast<std::size_t>(menu())].current; };
    const auto on = [&](int index, FeInput before, FeInput after) { // the highlight to an entry of the open menu
        for (int i = 0; i < 20 && current() != index; ++i) press(current() > index ? before : after, 14);
        check(current() == index, "menu " + std::to_string(menu()) + ": on entry " + std::to_string(index));
    };
    const auto tile = [&](int index) { on(index, FeInput::left, FeInput::right); };
    const auto open = [&](std::initializer_list<int> rows) { // Edit Skater opened anew, then down through these rows
        host->open_cas(false);
        run(90);
        for (const int option : rows) {
            const auto& list = fe.menus[static_cast<std::size_t>(menu())].options;
            on(static_cast<int>(std::find(list.begin(), list.end(), option) - list.begin()), FeInput::up, FeInput::down);
            press(FeInput::select);
        }
    };
    const auto another_style = [&](int entry) { // a wear style of a grid's entry that is not the one listed, -1: it has none
        const auto& p = db.parts[static_cast<std::size_t>(entry)];
        for (const int i : db.by_slot[static_cast<std::size_t>(p.slot)]) {
            const auto& c = db.parts[static_cast<std::size_t>(i)];
            if (i != entry && db.wear_style_group(p) != missing16 && db.wear_style_group(c) == db.wear_style_group(p) && c.fields[gender] == p.fields[gender] &&
                !c.flag(is_used_in_game) && db.dlc_owned(c))
                return i;
        }
        return -1;
    };

    { // ---- props: several at once, no remove entry
        open({merchandise, accessories, props});
        const auto plain = fe.parts; // (none on: the grid's own order)
        check(menu() == grid && plain.size() >= 6 && r.worn(equipment).empty(), "Props, none on");
        const int a = plain[plain.size() - 3], b = plain.back();
        r.set_worn(equipment, {b, a});
        open({merchandise, accessories, props});
        auto want = plain;
        std::erase_if(want, [&](int i) { return i == a || i == b; });
        want.insert(want.begin(), {a, b});
        check(fe.parts == want && current() == 0, "two on: both first, the others after them as they were");
        tile(2);
        press(FeInput::select);
        check(r.worn(equipment) == std::vector<int>{b, a, want[2]} && fe.parts == want && current() == 2, "A on a third: on, and nothing moves");
        tile(0);
        press(FeInput::select);
        check(r.worn(equipment) == std::vector<int>{b, want[2]} && fe.parts == want && current() == 0, "A on the first: off, and nothing moves");
        press(FeInput::back);
        press(FeInput::select);
        auto again = plain;
        std::erase_if(again, [&](int i) { return i == b || i == want[2]; });
        again.insert(again.begin(), {want[2], b});
        check(menu() == grid && fe.parts == again, "opened again: the two that are on now");
    }
    { // ---- X on a prop (user's log, 2026-12-28: no way out but closing the game): Custom Texture is its only row, and A only opens that
        open({merchandise, accessories, props});
        const auto camera = cas.camera_key, body = cas.body_key;
        press(FeInput::option);
        check(menu() == edit_clothing && fe.menus[edit_clothing].options == std::vector<int>{custom_texture}, "X on a prop: Edit Clothing, with Custom Texture alone");
        press(FeInput::select);
        check(menu() == logo_grid, "A: the pictures");
        press(FeInput::back);
        check(menu() == edit_clothing, "B: Edit Clothing again");
        press(FeInput::back);
        check(menu() == grid && cas.camera_key == camera && cas.body_key == body, "B: the Props grid again, seen as before");
    }
    { // ---- rings: the remove entry stays the first
        open({merchandise, accessories, rings});
        const auto plain = fe.parts;
        check(menu() == grid && plain.size() >= 5 && plain[0] == remove, "Rings, none on");
        const std::vector<int> two(plain.end() - 2, plain.end());
        r.set_worn(accessory, two);
        open({merchandise, accessories, rings});
        check(fe.parts[0] == remove && std::equal(two.begin(), two.end(), fe.parts.begin() + 1), "Remove, then the two that are on");
    }
    for (const int list : {rings, belts}) { // ---- Edit Clothing from a list with a camera of its own (the rings' raises the hand): B and A both give it back
        open({merchandise, accessories, list});
        if (fe.parts.size() < 2) { std::cout << "skipped: no belts without Skate 1's data\n"; continue; }
        tile(1);
        const auto camera = cas.camera_key, body = cas.body_key;
        for (const auto leave : {FeInput::back, FeInput::select}) {
            press(FeInput::option);
            check(menu() == edit_clothing, "X on list " + std::to_string(list) + ": Edit Clothing");
            press(leave);
            check(menu() == grid && camera != 0xAD454A0ECD0E2EDFull && cas.camera_key == camera && cas.body_key == body, "the list again, seen as before");
        }
    }
    const auto styled = [&] { // the last entry of the open grid that has another wear style
        const auto at = std::find_if(fe.parts.rbegin(), fe.parts.rend(), [&](int i) { return i >= 0 && another_style(i) >= 0; });
        if (at == fe.parts.rend() || fe.parts.rend() - at < 5) throw std::runtime_error("no item with two wear styles far down the grid");
        return *at;
    };
    { // ---- a top in another wear style than the one its grid lists
        for (const int option : {5, 6, 7, 8, 9}) { // T-Shirts .. Sweaters: the one that lists such a top
            open({merchandise, option});
            if (std::any_of(fe.parts.begin(), fe.parts.end(), [&](int i) { return i >= 0 && another_style(i) >= 0; })) {
                const int entry = styled(), worn = r.installed[outer_torso] = another_style(entry);
                open({merchandise, option});
                check(fe.parts[0] == remove && fe.parts[1] == entry && current() == 1, "a top in another style: its entry first after Remove, the grid opens on it");
                run(60);
                check(r.installed[outer_torso] == worn && cas.preview == -1, "and shows it as it is worn");
                break;
            }
        }
        check(another_style(r.installed[outer_torso]) >= 0, "a top with two wear styles was found");
    }
    { // ---- a hat in another wear style, then the graphics on it
        open({merchandise, hats});
        const int entry = styled();
        r.installed[hat] = another_style(entry);
        open({merchandise, hats});
        check(fe.parts[0] == remove && fe.parts[1] == entry, "a hat in another style: its entry first after Remove");

        const auto logoable = std::find_if(fe.parts.begin(), fe.parts.end(), [&](int i) { return i >= 0 && db.parts[static_cast<std::size_t>(i)].flag(is_logoable); });
        check(logoable != fe.parts.end(), "a hat that takes a graphic");
        const int cap = r.installed[hat] = *logoable;
        const auto graphics = [&](int kind) {
            open({merchandise, hats});
            tile(1);
            press(FeInput::select);
            check(menu() == edit_clothing && r.installed[hat] == cap, "the hat's Edit Clothing");
            for (const int option : {add_graphic, kind}) {
                const auto& list = fe.menus[static_cast<std::size_t>(menu())].options;
                on(static_cast<int>(std::find(list.begin(), list.end(), option) - list.begin()), FeInput::up, FeInput::down);
                press(FeInput::select);
            }
        };
        r.remove_stamp(0);
        graphics(brands);
        const auto plain = fe.stamps;
        check(menu() == brand_grid && plain.size() >= 4, "Brand Graphics, none on");
        const auto& last = db.parts[static_cast<std::size_t>(plain.back())];
        r.set_stamp(0, db.text(last, material_variant_name), last.material);
        graphics(brands);
        check(fe.stamps[0] == plain.back() && fe.stamps[1] == plain[0], "the graphic on the hat first");
        r.set_stamp(0, "local-png:b.png", "01678c4862139059");
        graphics(logos);
        check(menu() == logo_grid && fe.local_graphics == std::vector<std::string>{"local-png:b.png", "local-png:a.png"}, "Custom Logos: the picture on the hat first");

        // ---- several graphics on it (user 2026-12-26: "put multi logo on everything like you can with tatoos"): A on / off, X Adjust
        constexpr int hat_adjust = 36, texture_adjust = 41, custom_textures = 135, remove_textures = 134;
        const auto others = [&] { return std::count_if(r.tattoos.begin(), r.tattoos.end(), [](const auto& t) { return t.zone == 4; }); };
        const auto shown = r.placements[4];
        tile(1);
        press(FeInput::select);
        check(menu() == hat_adjust && r.stamp(0)->path == "local-png:a.png" && others() == 1 && r.tattoos.back().path == "local-png:b.png" && r.tattoos.back().placement == shown,
              "A on another: it goes on beside the first, which stays where it was");
        host->cas_analog(0, 0, 0, 0, 0, 1.f, 0, 0);
        const auto second = r.placements[4];
        press(FeInput::select);
        check(menu() == logo_grid && current() == 1, "A keeps it: the list again");
        tile(0);
        press(FeInput::option);
        check(menu() == hat_adjust && r.stamp(0)->path == "local-png:b.png" && r.placements[4] == shown && others() == 1 && r.tattoos.back().placement == second, "X on one that is on: that one is adjusted");
        press(FeInput::select);
        press(FeInput::select);
        check(menu() == logo_grid && r.stamp(0)->path == "local-png:a.png" && r.placements[4] == second && others() == 0, "A on one that is on: off, the other stays");
        press(FeInput::option);
        check(host->create_skater()->popup.has_value(), "X on one that is off: Delete asks");
        press(FeInput::down); // No (the game's popups have no B)
        press(FeInput::select);
        check(!host->create_skater()->popup.has_value() && menu() == logo_grid && fe.local_graphics.size() == 2, "No: both pictures stay");

        // ---- B cancels (user 2026-12-28: "allow the user to backout of a logo adding on a item by pressing B")
        const auto graphics_now = [&] { return std::tuple(r.stamps, r.locations, r.placements, r.tattoos, r.colours); };
        const auto move = [&] { for (int i = 0; i < 4; ++i) { cas.shown_revision = cas.revision; host->cas_analog(0, 0, 0, 0, 0, 1.f, 0, 0); } };
        const auto before = graphics_now();
        press(FeInput::select);
        move();
        check(menu() == hat_adjust && r.stamp(0)->path == "local-png:b.png" && others() == 1, "A puts it on over the other, and it is moved");
        press(FeInput::back);
        check(menu() == logo_grid && current() == 0 && graphics_now() == before, "B: it is off again, the other as it was");
        tile(1);
        press(FeInput::option);
        move();
        check(menu() == hat_adjust && r.placements[4] != second, "X on the one that is on: it is moved");
        press(FeInput::back);
        check(menu() == logo_grid && current() == 1 && graphics_now() == before, "B: back where it was");

        // ---- and the player's pictures on an item, whatever it is
        const auto pictures = [&] {
            std::string out;
            for (const auto& t : assets::parse_item_textures(r.colours[item_texture_slot])) out += t.picture.substr(10, 1);
            return out;
        };
        const auto row = [&](int option) {
            const auto& list = fe.menus[static_cast<std::size_t>(menu())].options;
            check(std::find(list.begin(), list.end(), option) != list.end(), "row " + std::to_string(option));
            on(static_cast<int>(std::find(list.begin(), list.end(), option) - list.begin()), FeInput::up, FeInput::down);
            press(FeInput::select);
        };
        open({merchandise, hats});
        tile(1);
        press(FeInput::select);
        row(custom_texture);
        check(menu() == logo_grid && fe.local_graphics.size() == 2, "Custom Texture: the pictures");
        const auto first = fe.local_graphics[0].substr(10, 1), next = fe.local_graphics[1].substr(10, 1);
        press(FeInput::select);
        check(menu() == texture_adjust && pictures() == first, "one goes on");
        press(FeInput::back);
        check(menu() == logo_grid && pictures().empty(), "B: it is off again");
        press(FeInput::select);
        press(FeInput::select);
        tile(1);
        press(FeInput::select);
        check(menu() == texture_adjust && pictures() == first + next, "a second one over it");
        press(FeInput::select);
        check(menu() == logo_grid && pictures() == first + next, "A: the list again, both on");
        tile(0);
        const auto two = graphics_now();
        press(FeInput::option);
        move();
        check(menu() == texture_adjust && pictures() == next + first, "X on the first: it is adjusted, on top");
        press(FeInput::back);
        check(menu() == logo_grid && graphics_now() == two, "B: under the other again, where it was");
        press(FeInput::option);
        press(FeInput::select);
        press(FeInput::select);
        check(menu() == logo_grid && pictures() == next, "A on it: off, the other stays");
        press(FeInput::back);
        row(custom_textures);
        check(menu() == logo_grid && fe.local_graphics[0].substr(10, 1) == next, "Custom Textures: the one on it first");
        press(FeInput::back);
        row(remove_textures);
        check(pictures().empty(), "Remove Custom Textures: the item as it was");
        for (const char* file : {"local-png:a.png", "local-png:b.png"}) host->create_skater()->local_graphic_imported(file); // (what files dropped into the window end in)
        run(40);
        check(menu() == texture_adjust && pictures() == "ab", "two files dropped on Edit Clothing: both on, the last one is adjusted");
        press(FeInput::back);
        check(menu() == edit_clothing && pictures().empty(), "B: both off, back in Edit Clothing");

        // ---- and the griptape
        constexpr int skateboards = 3, griptape = 126, grip_graphic = 128, grip_adjust = 39;
        open({merchandise, skateboards, griptape});
        row(grip_graphic);
        row(logos);
        const auto bare = graphics_now();
        press(FeInput::select);
        check(menu() == grip_adjust && !r.colours[grip_graphic_slot].empty(), "a picture on the griptape");
        press(FeInput::back);
        check(menu() == logo_grid && graphics_now() == bare, "B: it is off again");
        press(FeInput::select);
        press(FeInput::select);
        const auto kept = graphics_now();
        press(FeInput::option);
        move();
        check(menu() == grip_adjust && graphics_now() != kept, "X on it: it is moved");
        press(FeInput::back);
        check(menu() == logo_grid && graphics_now() == kept, "B: back where it was");
    }
    { // ---- a tattoo
        open({body_mods, upper_tattoo, left_arm});
        press(FeInput::select);
        const auto plain = fe.stamps;
        check(menu() == tattoo_grid && plain.size() >= 4 && plain[0] == remove, "a category of tattoos, none on");
        tile(2);
        press(FeInput::select);
        press(FeInput::select);
        check(menu() == tattoo_grid && fe.stamps == plain && current() == 2 && r.stamp(3), "one put on and adjusted: back on it, nothing moved");
        press(FeInput::back);
        press(FeInput::select);
        check(menu() == tattoo_grid && fe.stamps[0] == remove && fe.stamps[1] == plain[2] && fe.stamps[2] == plain[1], "opened again: Remove, then the one that is on");
        const auto own = r.stamp(3)->path;
        const auto others = r.tattoos.size();
        tile(2);
        press(FeInput::select);
        check(r.stamp(3)->path != own && r.tattoos.size() == others + 1, "a second one");
        press(FeInput::back);
        check(menu() == tattoo_grid && r.stamp(3)->path == own && r.tattoos.size() == others, "B: it is off again");
    }
    host.reset();
    fs::current_path(started);
    fs::remove_all(tmp);
    std::cout << "picked first: all checks passed\n";
    return 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
