// ==== Leaderboards ==== SKATE.RECORDS' list as the page shows it (viewer/examples/records_page.hpp): spots with their boards, the best
// run of each, the player's own row, and the moves between them; the page stays inside the screen.
#include "records_page.hpp"

#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace skate3;
namespace host = skate3::viewer::host;
using skate3::viewer::host::CeListKit;
using skate3::viewer::host::RecordGame;
using skate3::viewer::host::RecordsPage;
using skate3::viewer::host::parse_record_game;
using skate3::viewer::host::record_date;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}

int main() {
    check(record_date("2025-01-28") == "28 Jan 2025" && record_date("2025-12-03T10:00:00Z") == "3 Dec 2025", "dates");
    check(record_date("").empty() && record_date("2025-13-01").empty() && record_date("yesterday!").empty(), "what is no date");

    // the site's shape (GET /api/game?id=skate-3): a spot's categories are maps of their own, its runs in no order
    std::string maps = R"J({"id":1,"category":"Overall","type":"Revert","name":"Clocktower"},{"id":2,"category":"Vert","type":"Revert","name":"Clocktower"},
        {"id":4,"category":"Classic (3 tricking)","type":"Revert","name":"Clocktower"},{"id":5,"category":"Flat 5 Popping","type":"Revert","name":"Clocktower"},
        {"id":3,"category":"Overall","type":"1-UP","name":"Aletown 1-Up (Round 1)"})J";
    for (int i = 0; i < 20; ++i) maps += ",{\"id\":" + std::to_string(100 + i) + ",\"category\":\"Overall\",\"type\":\"Revert\",\"name\":\"Spot " + std::to_string(i) + "\"}";
    const std::string text = "{\"game\":{\"id\":\"skate-3\"},\"maps\":[" + maps + R"(],"runs":[
        {"id":1,"score":900,"rank":2,"physics":"skate-3","map_id":1,"player":"Mia","date":null},
        {"id":2,"score":1234567,"rank":1,"physics":"skate-3","map_id":1,"player":"Bob\u0007","date":"2025-01-28","demo":true},
        {"id":3,"score":10,"rank":null,"physics":"skate-3","map_id":1,"player":"Bob","date":null},
        {"id":4,"score":50,"rank":1,"physics":"skate-2","map_id":1,"player":"Zoe","date":null},
        {"id":5,"score":77,"rank":1,"physics":"skate-3","map_id":2,"player":"Mia","date":null},
        {"id":6,"score":5,"rank":1,"physics":"skate-3","map_id":999,"player":"Nobody","date":null}]})";
    const auto game = std::make_shared<const RecordGame>(parse_record_game(text));
    check(game->spots.size() == 22 && game->spots[0].boards.size() == 4, "a spot's categories are its boards");
    const auto& runs = game->spots[0].boards[0].runs.at("skate-3");
    check(runs.size() == 2 && runs[0].player == "Bob" && runs[0].score == 1234567 && runs[0].date == "28 Jan 2025" && runs[1].player == "Mia",
          "runs by rank; a player's older run and a run on no map left out");
    check(runs[0].id == 2 && runs[0].demo && !runs[1].demo, "a run's number, and whether it has a demo");
    for (const char* bad : {"", "<html>", "[]", "{\"error\":\"No such game.\"}", "{\"maps\":{},\"runs\":[]}"}) {
        bool threw = false;
        try { (void)parse_record_game(bad); } catch (const std::exception&) { threw = true; }
        check(threw, std::string("not a list: ") + bad);
    }

    // a font of printable ASCII, every character half its height wide
    assets::AptFontBinding font;
    font.metrics.line_height = 20.f;
    font.metrics.ascent = 15.f;
    for (int c = 0x20; c < 0x7f; ++c) {
        font.metrics.glyphs[c] = assets::AptGlyph{8.f, 12.f, 0.f, 0.f, 10.f, 0.f, -12.f};
        font.metrics.character_map[static_cast<std::uint16_t>(c)] = c;
    }
    font.atlas = {1u, 64u, 64u};
    std::vector<render::UiVertex> v;
    std::vector<render::UiBatch> b;
    CeListKit kit(v, b, font, 960.f); // (4:3, the narrowest)
    RecordsPage page;
    page.player = [] { return std::string("MIA"); };
    const auto draw = [&](const std::string& what) {
        v.clear(); b.clear();
        page.render(kit, {}, [](std::string_view) { return std::optional<assets::AptTextureBinding>{}; });
        for (const auto& vertex : v)
            if (vertex.position[0] < -1.001f || vertex.position[0] > 1.001f || vertex.position[1] < -1.001f || vertex.position[1] > 1.001f) { check(false, what + ": inside the screen"); break; }
    };
    const auto rows = [&] { int n = 0; for (const auto& p : page.parts()) n += p.path.starts_with("Item") && p.path.ends_with(".mText"); return n; };

    page.show(nullptr, "Loading ...");
    draw("loading");
    check(page.describe() == "Skate 3 | Loading ..." && !page.select() && !page.move(1) && !page.turn(1) && rows() == 0, "nothing to pick while it loads");
    page.show(game, "");
    draw("the list");
    check(page.describe() == "Skate 3 | Spot Battles | Skate 3 Physics | Clocktower 1/21 | #1 Bob 1,234,567", "the list opens on the first spot: " + page.describe());
    check(rows() == RecordsPage::kRows, "ten rows");
    check(page.move(-1) == false && page.move(100) && !page.move(1), "the ends stop");
    draw("the list's end");
    check(page.describe().find("Spot 19 21/21") != std::string::npos, "the last spot");
    check(page.move(-100) && page.next_physics() && page.describe().ends_with("Skate 2 Physics | Clocktower 1/21 | #1 Zoe 50"), "the other physics: " + page.describe());
    check(page.next_physics(), "and back");

    // a board: its categories on the tabs, left / right to the next spot
    check(page.select() && !page.select(), "a board opens once");
    draw("a board");
    check(page.describe() == "Skate 3 | Spot Battles | Skate 3 Physics | Clocktower 1/21 | Overall | 2 runs at 1 | #1 Bob 1,234,567", "the board: " + page.describe());
    // ==== demos ==== A on a run that has one is the host's; one without has no prompt
    int picked = 0;
    check(page.lit_run() && page.lit_run()->id == 2, "the lit run");
    page.demo = [](const host::RecordSpot&, const host::RecordRun& r) { return r.demo ? RecordsPage::Demo{"DEMO", "Download Demo"} : RecordsPage::Demo{}; };
    page.pick_demo = [&](const host::RecordSpot& spot, const host::RecordRun& r) { picked = spot.name == "Clocktower" ? r.id : -1; };
    page.note = "Demo saved";
    draw("a board with a demo");
    check(page.describe().ends_with("| A Download Demo | Demo saved"), "its prompt and the news: " + page.describe());
    check(page.select() && picked == 2 && page.move(1) && !page.select() && page.describe().find("Download") == std::string::npos && page.move(-1), "A is the demo's on that run only");
    page.demo = {};
    page.note.clear();
    check(rows() == 2 && page.move(1) && !page.move(1), "its rows");
    check(page.step_tab(1) && page.describe().find("Vert | 1 runs at 1") != std::string::npos, "the next category");
    check(page.step_tab(1) && page.describe().find("| Classic (3 tricking) |") != std::string::npos && page.next_physics() &&
              page.describe().find("Skate 2 Physics | Clocktower 1/21 | Classic (3 tricking) |") != std::string::npos && page.step_tab(-1) && page.describe().find("| Vert |") != std::string::npos && page.next_physics(),
          "a Skate 3 spot has every board on every physics: " + page.describe());
    draw("four tabs");
    check(page.turn(1) && page.describe().find("Spot 0 2/21 | Overall | 0 runs") != std::string::npos, "the next spot has no Vert board: its first: " + page.describe());
    draw("an empty board");
    check(!page.step_tab(1), "one category, no tabs");
    check(page.turn(-1) && page.describe().find("Clocktower 1/21") != std::string::npos, "back to the first");
    // the five-minute refresh keeps the board open; a shorter list does not leave the cursor outside it
    page.show(std::make_shared<const RecordGame>(*game), "");
    check(page.describe().find("Clocktower 1/21 | Overall") != std::string::npos, "a refreshed list keeps its place");
    page.show(std::make_shared<const RecordGame>(), "");
    draw("an empty list");
    check(page.describe().ends_with("nothing") && !page.back(), "an empty list closes the board");
    page.show(game, "");
    check(page.turn(1) && page.describe().find("1-Up | Skate 3 Physics | Aletown 1-Up (Round 1) 1/1") != std::string::npos, "the next kind of spot: " + page.describe());
    check(page.select() && page.back() && !page.back(), "B: the list, then out");

    // another game asks for its own list
    check(page.step_tab(-1) && std::string(page.game()) == "skate-it" && page.describe() == "Skate It | ", "LB wraps to the last game: " + page.describe());
    draw("no answer yet");
    check(page.step_tab(-1) && page.step_tab(-1) && std::string(page.game()) == "skate-2", "Skate 2");
    page.show(game, "");
    check(page.select() && page.describe().find("Skate 2 Physics | Clocktower 1/21 | Overall |") != std::string::npos && !page.step_tab(1), "a Skate 2 spot has Overall only on Skate 2 physics: " + page.describe());
    check(page.next_physics() && page.step_tab(1) && page.describe().find("Skate 3 Physics | Clocktower 1/21 | Vert |") != std::string::npos && page.next_physics() &&
              page.describe().find("| Overall |") != std::string::npos, "and every board on Skate 3 physics: " + page.describe());

    std::cout << (failures ? "records_page FAILED\n" : "records_page ok\n");
    return failures ? 1 : 0;
}
