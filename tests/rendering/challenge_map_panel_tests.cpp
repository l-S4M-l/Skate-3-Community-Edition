// ==== challenge map panel ==== the Challenge Map details panel of a location row and TU3's FE text layout (research/CHALLENGE_MAP_PANEL.md):
// CIC.GetImage names the fe_locations record's photo (read from the retail db.big), image_renderer loads it from the retail
// big/fedynamic.big at run time, the description shows every laid-out line under the photo, and maxscroll is the line count.
// ==== place maps ==== then the map picture of the highlighted row (82649FF8; section 7): SetScreenState(34) only when it changes, before
// the cursor's 110, and what challengemap.apt shows for a place of its own, a skate park, the city and a picture that is not there.
#include "../../viewer/examples/pause_menu_host.hpp"
#include <cmath>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <tuple>
using namespace skate3;
namespace {
void check(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); }
std::string narrow(const std::u16string& s) { std::string o; for (auto c : s) o.push_back(c < 0x80 ? static_cast<char>(c) : '?'); return o; }
bool ends_with(const std::u16string& s, std::u16string_view tail) { return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0; }
} // namespace

int main(int argc, char** argv) { try { // [<game data folder>], else where the game looks for it
    viewer::host::PauseMenuOptions options; options.mission_entries = true;
    const auto db_big = argc > 1 ? std::filesystem::path(argv[1]) / "big" / "db.big" : assets::find_cas_game_file("big/db.big");
    check(!db_big.empty(), "retail big/db.big not found");
    options.game_big_dir = db_big.parent_path();
    auto host = viewer::host::PauseMenuHost::load(options);
    check(bool(host), "original front-end resources missing");
    auto* map = host->mission_map_screen(); check(map != nullptr, "challenge map screen missing");
    check(bool(map->location_image), "host gave the map no location image resolver");

    // RECOVERED 82648108: fe_locations image field 786A2D24F475342B, inherited from `default`.
    check(map->location_image("fe:dist_university_campusentrance") == "fe\\source\\images\\locations\\campus_entrance", "Campus Entrance image name");
    check(map->location_image("fe:dist_industrial_tankership") == "fe\\source\\images\\locations\\tanker", "Tanker Ship image name");
    check(map->location_image("fe:dist_downtown_cubetower") == "fe\\source\\images\\locations\\kube", "Kube Tower image name");
    check(map->location_image("park:dist_megapark_full").empty() && map->location_image("film_univ_05").empty(), "only fe_locations rows have an image");

    // Locations > University District > Campus Entrance / Tanker Ship (the description ids as the catalog localizes them).
    auto& model = host->mission_map_model();
    assets::ChallengeMapModel::Item district; district.text = u"ID_MAP_FILTER_LOCATION_UNIVERSITY"; district.helper = u"ID_MAP_HELPER_LOCATION_UNIVERSITY";
    const std::pair<const char*, const char16_t*> rows[] = {{"fe:dist_university_campusentrance", u"ID_MAP_LOCATION_DESC_UNIV_CAMPUSENTRANCE"},
                                                            {"fe:dist_industrial_tankership", u"ID_MAP_LOCATION_DESC_INDUSTRIAL_TANKER"},
                                                            {"fe:dist_downtown_cubetower", u"ID_MAP_LOCATION_DESC_DT_KUBETOWER"}};
    for (const auto& [id, description] : rows) {
        assets::ChallengeMapModel::Item row; row.mission_id = id; row.text = u"Location"; row.description = description; row.map_icon = "teleport";
        district.children.push_back(row);
    }
    model.super_categories = {u"ID_MAP_FILTER_LOCATION"}; model.listings.assign(1, {}); model.listings[0].items = {district};
    model.items = model.listings[0].items; model.selected = 0;
    host->prepare_map_images();
    map->open();
    const auto tick = [&] { for (int i = 0; i < 90; ++i) map->update(1. / 60.); };
    tick(); check(map->ready(), "map intro incomplete");

    // The district row keeps its helper (map_filter); its text wraps like the user's retail Locations capture (2026-10-28):
    // "...Institution of / Higher learning! Plazas, rails, / backyard pools, and Megapark / gnarliness."
    auto* helper = map->player()->root().find("mcStuffPanel.mFrame.mInfo.descriptionText");
    check(helper && helper->visible(), "district helper hidden");
    const auto helper_lines = helper->text_lines();
    for (const auto& l : helper_lines) std::cout << "HELPER | " << narrow(l) << '\n';
    check(helper_lines.size() == 4 && ends_with(helper_lines[0], u" of") && ends_with(helper_lines[1], u" rails,") &&
          ends_with(helper_lines[2], u" Megapark") && helper_lines[3] == u"gnarliness.", "district helper breaks differ from the retail capture");
    check(helper->text_max_scroll() == 4, "maxscroll is not the line count (82CA14D0 +112 -> mnMaxScroll)");

    const auto helper_state = [&](std::size_t from) { // the last helper-box state sent: 55 shows it, 52 (HideInfoComponent) hides it
        std::string last;
        for (std::size_t e = from; e < map->events().size(); ++e)
            if (map->events()[e] == "ScreenManager.SetScreenState 55" || map->events()[e] == "ScreenManager.SetScreenState 52") last = map->events()[e];
        return last;
    };
    auto from = map->events().size();
    map->input(assets::FeInput::select); tick(); check(model.sub_listing && model.items.size() == 3, "district did not open");
    // A location row has no helper (HasHelper 826485A0: map_filter / map_commands only), so the box is hidden.
    check(helper_state(from).ends_with(" 52"), "location row shows a helper box");
    from = map->events().size(); map->input(assets::FeInput::down); tick(); map->input(assets::FeInput::up); tick();
    check(helper_state(from).ends_with(" 52"), "moving between location rows shows a helper box");

    for (std::size_t r = 0; r < 3; ++r) {
        if (r) { map->input(assets::FeInput::back); tick(); map->input(assets::FeInput::down); tick(); }
        check(model.selected == static_cast<int>(r), "row " + std::to_string(r) + " not highlighted");
        const auto events_before = map->events().size();
        map->input(assets::FeInput::select); tick(); check(map->showing_details(), "location details did not open");
        auto* info = map->player()->root().find("mcChallengeInfo");
        auto* image = info ? info->find("mRenderImage0") : nullptr;
        auto* description = info ? info->find("mDescription") : nullptr;
        auto* text = description ? description->child("labelText") : nullptr;
        check(image && image->visible(), "location photo clip hidden (CIC.IsImageEnabled)");
        check(text && description->visible(), "location description hidden");
        const auto name = map->location_image(rows[r].first);
        bool loaded = false, missing = false;
        for (std::size_t e = events_before; e < map->events().size(); ++e) {
            const auto& ev = map->events()[e];
            if (ev.starts_with("Game.ImageRenderer_Load ") && ev.ends_with(" " + name)) loaded = true;
            if (ev == "image not available: " + name) missing = true;
        }
        check(loaded && !missing, "photo " + name + " not read from the retail archives");
        // challenge_info UpdatePositions (0x5E8F..0x5F68): the description sits 10 below the photo, the next section
        // 26 * maxscroll + 10 below the description.
        check(std::fabs(description->y() - (image->y() + image->height() + 10.f)) < .01f, "description not placed under the photo");
        const auto lines = text->text_lines();
        std::cout << "LOCATION " << rows[r].first << " photo " << name << " " << image->width() << "x" << image->height() << " lines " << lines.size() << '\n';
        for (const auto& l : lines) std::cout << "  | " << narrow(l) << '\n';
        check(lines.size() > 1 && text->text_max_scroll() == lines.size(), "description maxscroll is not its line count");
        // Every line is drawn (82CA2118 has no height clip): the description's glyph quads cover all of its lines, not only the
        // first one the one-line-high field box holds.
        std::vector<render::UiVertex> with_text, without_text; std::vector<render::UiBatch> batches;
        map->render(with_text, batches);
        const auto saved = text->text(); text->set_text("#"); batches.clear(); map->render(without_text, batches); text->set_text(saved);
        std::size_t glyphs = 0; for (const auto& l : lines) for (auto c : l) glyphs += c != u' ';
        const auto quads = (with_text.size() - without_text.size()) / 6;
        check(with_text.size() > without_text.size() && quads >= glyphs, "description draws " + std::to_string(quads) + " glyph quads for " + std::to_string(glyphs) + " glyphs");
    }
    // ==== place maps ====
    map->close(); tick(); check(!map->is_open(), "the map did not close");
    const auto place = [](const char16_t* text, std::string texture, bool park) {
        assets::ChallengeMapModel::Item row; row.mission_id = park ? "park:place" : "place"; row.text = text; row.map_icon = "teleport";
        row.map.texture = std::move(texture); row.map.is_skatepark = park;
        if (!park) row.map.offset = std::array<float, 2>{10.f, 20.f};
        return row;
    };
    assets::ChallengeMapModel::Item places; places.text = u"Places";
    places.children = {place(u"City", "", false), place(u"School", "map_skateschool", false), place(u"Park", "map_skatepark_stadium_full", true),
                       place(u"Gone", "map_not_there", false)};
    model.super_categories = {u"ID_MAP_FILTER_LOCATION", u"Other"}; model.listings.assign(2, {}); model.super_category = 0;
    model.listings[0].items = {places}; model.listings[1].items = {place(u"Row", "", false)};
    model.items = model.listings[0].items; model.selected = 0;
    enum class Shown { city, own, park };
    bool told = false; // the movie's first 34 hides mMapImage; before it the clip is up with nothing loaded (as in TU3: 82649FF8 sends none for the city map)
    // `sends`: whether the step changes the picture; `names`: the picture the movie loads ("" = none)
    const auto step = [&](const std::string& what, const std::function<void()>& act, bool sends, const std::string& name, Shown shown, bool cursor, std::size_t icons) {
        const auto from_event = map->events().size();
        act(); tick();
        std::size_t sent = 0; bool before_cursor = true, cursor_sent = false; std::string loaded;
        for (std::size_t e = from_event; e < map->events().size(); ++e) {
            const auto& ev = map->events()[e];
            if (ev == "ScreenManager.SetScreenState 34") { ++sent; before_cursor = before_cursor && !cursor_sent; }
            if (ev == "ScreenManager.SetScreenState 110") cursor_sent = true;
            if (const auto at = ev.find("fe\\source\\images\\map\\"); ev.starts_with("Game.ImageRenderer_Load ") && at != std::string::npos && !ev.ends_with("map1024")) loaded = ev.substr(at + 21);
        }
        told = told || sent;
        check(sent == (sends ? 1u : 0u) && before_cursor, what + ": SetScreenState(34) sent " + std::to_string(sent) + " times");
        check(loaded == name, what + ": the movie loads \"" + loaded + "\"");
        const auto visible = [&](const char* clip) { const auto* c = map->player()->root().find(clip); return c && c->visible(); };
        check(visible("mDefaultMapImage") == (shown != Shown::own) && visible("mMapImage") == (shown == Shown::own || !told) && visible("mSkatepark") == (shown == Shown::park),
              what + ": the wrong map clips are up");
        check(model.cursor_visible == cursor, what + ": the cursor");
        check(map->map_icons(789.5f, 359.04f).size() == icons, what + ": the icons");
    };
    using Fe = assets::FeInput;
    // (the icons need the map component's place, known once the map has been drawn)
    const auto draw = [&] { std::vector<render::UiVertex> v; std::vector<render::UiBatch> b; map->render(v, b); };
    step("opened", [&] { map->open(); tick(); draw(); }, false, "", Shown::city, false, 0);
    step("the list opened", [&] { map->input(Fe::select); }, false, "", Shown::city, true, 1);
    step("School", [&] { map->input(Fe::down); }, true, "map_skateschool", Shown::own, true, 1);
    step("School's details", [&] { map->input(Fe::select); }, false, "", Shown::own, true, 1);
    step("School's details closed", [&] { map->input(Fe::back); }, false, "", Shown::own, true, 1);
    step("Park", [&] { map->input(Fe::down); }, true, "map_skatepark_stadium_full", Shown::park, false, 0);
    step("Park's details", [&] { map->input(Fe::select); }, true, "", Shown::city, false, 0); // (8264A0C4: an opened skate.Park row has no world)
    step("Park's details closed", [&] { map->input(Fe::back); }, true, "map_skatepark_stadium_full", Shown::park, false, 0);
    step("a picture that is not there", [&] { map->input(Fe::down); }, true, "", Shown::city, false, 0);
    step("Park again", [&] { map->input(Fe::up); }, true, "map_skatepark_stadium_full", Shown::park, false, 0);
    step("School again", [&] { map->input(Fe::up); }, true, "map_skateschool", Shown::own, true, 1);
    step("another tab", [&] { map->input(Fe::tab_next); }, true, "", Shown::city, true, 1);
    map->close(); tick();
    model.super_category = 0; model.items = model.listings[0].items; model.selected = 0; model.open_child = 0; model.open_child_selected = 1;
    step("opened inside a list", [&] { map->open(); tick(); draw(); }, true, "map_skateschool", Shown::own, true, 1); // (Party Play: back on the last pick)
    // ==== old city maps ==== the player's Skate 2, Skate 1 and Skate It (SKATE2_DATA, SKATE1_DATA, SKATE_IT_DATA): their map and marker as the menu
    // itself reads them, and the list's dark panel, whose edge at x = 632 would be a line in the bright ones: the same screen drawn as over the city
    const auto panel_hidden = [&] {
        const auto drawn = [&] { std::vector<render::UiVertex> v; std::vector<render::UiBatch> b; map->render(v, b); return v.size(); };
        const auto over_this = drawn();
        const auto shown = std::exchange(model.map_texture, std::string());
        const auto over_the_city = drawn();
        model.map_texture = shown;
        return over_this < over_the_city;
    };
    const auto* ring = map->map_icons(789.5f, 359.04f).at(0).texture; // (what a marker that does not read becomes)
    for (const auto& [there, game, picture, marker] : {std::tuple{assets::skate2_world_available(), "Skate 2", "skate2\\map512", "skate2:mini_landmark"},
                                                       std::tuple{assets::find_skate1_data().has_value(), "Skate 1", "skate1\\mainmap", "skate1:mini_icon_trainstation"},
                                                       std::tuple{assets::find_skate_it_data().has_value(), "Skate It", "skateit\\city", ""},
                                                       std::tuple{assets::find_skate_it_data().has_value(), "Skate It", "skateit\\world", ""}}) {
        if (!there) { std::cout << "SKIPPED no " << game << " data: its map and marker as the menu reads them\n"; continue; }
        map->close(); tick();
        auto row = place(u"Old", picture, false); row.map_icon = marker;
        model.items = model.listings[0].items = {row}; model.selected = 0;
        step(game, [&] { map->open(); tick(); draw(); }, true, picture, Shown::own, true, *marker ? 1 : 0);
        check(panel_hidden() != std::string_view(picture).starts_with("skate2"), std::string(game) + ": the list's panel");
        if (!*marker) continue; // (Skate It's cut-outs are the markers)
        const auto* icon = map->map_icons(789.5f, 359.04f).at(0).texture;
        check(icon && icon != ring && icon->width == 32, std::string(game) + ": its marker");
    }
    // ==== online ==== a wrapped row's later line: the highlight passes it without the city map in between; a listing of nothing but such
    // lines ("No sessions right now ...") has the city map
    const auto line = [&] { auto l = place(u"its second line", "", false); l.mission_id.clear(); l.map = {}; l.selectable = false; l.continuation = true; return l; };
    map->close(); tick();
    model.super_category = 0;
    model.listings[0].items = {place(u"Wrapped", "map_skatepark_stadium_full", true), line(), place(u"The same park", "map_skatepark_stadium_full", true), place(u"School", "map_skateschool", false), line()};
    model.listings[1].items = {line(), line()};
    model.items = model.listings[0].items; model.selected = 0;
    step("a wrapped row", [&] { map->open(); tick(); draw(); }, true, "map_skatepark_stadium_full", Shown::park, false, 0);
    step("past its second line", [&] { map->input(Fe::down); }, false, "", Shown::park, false, 0);
    step("past it going up", [&] { map->input(Fe::up); }, false, "", Shown::park, false, 0);
    step("past it again", [&] { map->input(Fe::down); }, false, "", Shown::park, false, 0);
    step("to another place", [&] { map->input(Fe::down); }, true, "map_skateschool", Shown::own, true, 1);
    step("the last row's second line", [&] { map->input(Fe::down); }, false, "", Shown::own, true, 1);
    check(model.selected == 3, "the highlight came back to the last row");
    step("a tab without rows", [&] { map->input(Fe::tab_next); }, true, "", Shown::city, false, 0);
    step("down in it", [&] { map->input(Fe::down); }, false, "", Shown::city, false, 0);
    std::cout << "PASS: location photos from fedynamic.big; description under the photo with every line; maxscroll = lines; helper only on category rows; each place's own map\n";
    return 0;
} catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; } }
