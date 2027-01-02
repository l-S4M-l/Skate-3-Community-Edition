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
using skate3::viewer::host::split_round;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}

int main() {
    check(record_date("2025-01-28") == "28 Jan 2025" && record_date("2025-12-03T10:00:00Z") == "3 Dec 2025", "dates");
    check(record_date("").empty() && record_date("2025-13-01").empty() && record_date("yesterday!").empty(), "what is no date");
    check(split_round("Aletown 1-Up (Round 2)") == std::pair<std::string_view, std::string_view>("Aletown 1-Up", "Round 2"), "a 1-Up's round");
    check(split_round("True 3rd Round").first == "True 3rd Round" && split_round("True 3rd Round").second.empty() && split_round("").first.empty(), "a spot without one");

    // the site's shape (GET /api/game?id=skate-3): a spot's categories are maps of their own, its runs in no order
    std::string maps = R"J({"id":1,"category":"Overall","type":"Revert","name":"Clocktower"},{"id":2,"category":"Vert","type":"Revert","name":"Clocktower"},
        {"id":4,"category":"Classic (3 tricking)","type":"Revert","name":"Clocktower"},{"id":5,"category":"Flat 5 Popping","type":"Revert","name":"Clocktower"},
        {"id":12,"category":"Old School","type":"Revert","name":"Clocktower"},
        {"id":3,"category":"Overall","type":"1-UP","name":"Aletown 1-Up (Round 1)"},{"id":6,"category":"Overall","type":"1-UP","name":"Aletown 1-Up (Round 3)"},
        {"id":10,"category":"Overall","type":"1-UP","name":"Library 1-Up (Round 1)"},{"id":7,"category":"Overall","type":"1-UP","name":"Aletown 1-Up (Round 2)"},
        {"id":11,"category":"Overall","type":"1-UP","name":"Library 1-Up (Round 2)"},{"id":9,"category":"Vert","type":"1-UP","name":"Aletown 1-Up (Round 3)"},
        {"id":8,"category":"Vert","type":"1-UP","name":"Aletown 1-Up (Round 2)"})J";
    for (int i = 0; i < 20; ++i) maps += ",{\"id\":" + std::to_string(100 + i) + ",\"category\":\"Overall\",\"type\":\"Revert\",\"name\":\"Spot " + std::to_string(i) + "\"}";
    maps += R"J(,{"id":15,"game_id":"other","category":"Overall","type":"Bully","name":"Boxing Ring"},{"id":16,"game_id":"other","category":"5 Popping","type":"Bully","name":"Boxing Ring"})J";
    maps += R"J(,{"id":13,"category":"Revert","type":"Manual","name":"Rock Blocks"},{"id":14,"category":"Manual","type":"Manual","name":"Rock Blocks"})J";
    const std::string text = "{\"game\":{\"id\":\"skate-3\"},\"maps\":[" + maps + R"(],"runs":[
        {"id":1,"score":900,"rank":2,"physics":"skate-3","map_id":1,"player":"Mia","date":null},
        {"id":2,"score":1234567,"rank":1,"physics":"skate-3","map_id":1,"player":"Bob\u0007","date":"2025-01-28","demo":true},
        {"id":3,"score":10,"rank":null,"physics":"skate-3","map_id":1,"player":"Bob","date":null},
        {"id":4,"score":50,"rank":1,"physics":"skate-2","map_id":1,"player":"Zoe","date":null},
        {"id":12,"score":640,"rank":1,"physics":"skate-3-normal","map_id":1,"player":"Kim","date":null},
        {"id":13,"score":70,"rank":1,"physics":"skate-2","map_id":12,"player":"Ole","date":null},
        {"id":5,"score":77,"rank":1,"physics":"skate-3","map_id":2,"player":"Mia","date":null},
        {"id":2,"score":1234567,"rank":1,"physics":"skate-3","map_id":4,"player":"Bob","date":"2025-01-28","demo":true},
        {"id":8,"score":1234567,"rank":1,"physics":"skate-3","map_id":5,"player":"Bob","date":"2025-01-28"},
        {"id":9,"score":900,"rank":2,"physics":"skate-3","map_id":5,"player":"Mia","date":null},
        {"id":7,"score":300,"rank":1,"physics":"skate-3","map_id":7,"player":"Ann","date":null},
        {"id":6,"score":5,"rank":1,"physics":"skate-3","map_id":999,"player":"Nobody","date":null}]})";
    const auto game = std::make_shared<const RecordGame>(parse_record_game(text));
    check(game->spots.size() == 28 && game->spots[0].boards.size() == 5, "a spot's categories are its boards");
    const auto& runs = game->spots[0].boards[0].runs.at("skate-3");
    check(runs.size() == 2 && runs[0].player == "Bob" && runs[0].score == 1234567 && runs[0].date == "28 Jan 2025" && runs[1].player == "Mia",
          "runs by rank; a player's older run and a run on no map left out");
    check(runs[0].id == 2 && runs[0].demo && !runs[1].demo, "a run's number, and whether it has a demo");
    check(runs[0].from == "Classic (3 tricking) and Flat 5 Popping" && runs[1].from.empty() && game->spots[0].boards[2].runs.at("skate-3")[0].from.empty(),
          "the 1st in Overall names the other boards it is on: " + runs[0].from);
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
    check(page.describe() == "Skate 3 | Spot Battles | Skate 3 Easy | Clocktower 1/21 | #1 Bob 1,234,567", "the list opens on the first spot: " + page.describe());
    check(rows() == RecordsPage::kRows, "ten rows");
    check(page.move(-1) == false && page.move(100) && !page.move(1), "the ends stop");
    draw("the list's end");
    check(page.describe().find("Spot 19 21/21") != std::string::npos, "the last spot");
    // ==== physics ==== X: Skate 3's three difficulties, also one without a run, then the others the game has runs on
    check(page.move(-100) && page.next_physics() && page.describe().ends_with("Skate 3 Normal | Clocktower 1/21 | #1 Kim 640"), "Normal: " + page.describe());
    check(page.next_physics() && page.describe().ends_with("Skate 3 Hardcore | Clocktower 1/21"), "Hardcore: " + page.describe());
    draw("no run on Hardcore");
    check(page.next_physics() && page.describe().ends_with("Skate 2 Physics | Clocktower 1/21 | #1 Zoe 50"), "the other physics: " + page.describe());
    check(page.next_physics(), "and back");

    // a board: its categories on the tabs, left / right to the next spot
    check(page.select() && !page.select(), "a board opens once");
    draw("a board");
    check(page.describe() == "Skate 3 | Spot Battles | Skate 3 Easy | Clocktower 1/21 | Overall | 2 runs at 1 | #1 Bob 1,234,567", "the board: " + page.describe());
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
    draw("five tabs");
    // ==== the site's boards ==== (2026-12-29) Normal and Hardcore have Overall only
    check(page.next_physics() && page.describe().ends_with("Skate 3 Normal | Clocktower 1/21 | Overall | 1 runs at 1 | #1 Kim 640") && !page.step_tab(1), "Normal has Overall only: " + page.describe());
    draw("one board");
    check(page.next_physics() && page.describe().ends_with("Skate 3 Hardcore | Clocktower 1/21 | Overall | 0 runs at 1") && !page.step_tab(1), "Hardcore too: " + page.describe());
    check(page.next_physics() && page.step_tab(2) && page.describe().find("Skate 2 Physics | Clocktower 1/21 | Classic (3 tricking) |") != std::string::npos && page.next_physics() && page.step_tab(-1) &&
              page.describe().find("Skate 3 Easy | Clocktower 1/21 | Vert |") != std::string::npos,
          "a Skate 3 spot has the others on Easy and the older games' physics: " + page.describe());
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
    check(!page.next_round(), "a spot battle has no rounds");
    check(page.turn(-1) && page.select() && page.next_physics() && page.step_tab(1) && page.describe().find("Skate 3 Normal | Rock Blocks 1/1 | Manual |") != std::string::npos, "a spot without an Overall keeps its boards on Normal: " + page.describe());
    check(page.next_physics() && page.next_physics() && page.next_physics() && page.back() && page.turn(1), "back to the spot battles");
    check(page.turn(-1) && page.turn(-1) && page.select() && page.step_tab(1) && page.describe().find("Skate 3 Easy | Boxing Ring 1/1 | 5 Popping |") != std::string::npos, "a community map has its others on Easy: " + page.describe());
    check(page.next_physics() && page.next_physics() && page.next_physics() && page.describe().find("Skate 2 Physics | Boxing Ring 1/1 | Overall |") != std::string::npos && !page.step_tab(1), "and Overall only on the older games' physics: " + page.describe());
    check(page.next_physics() && page.back() && page.turn(1) && page.turn(1), "back to the spot battles again");
    check(page.turn(1) && page.describe().find("1-Up | Skate 3 Easy | Aletown 1-Up (Round 1) 1/2") != std::string::npos, "the next kind of spot: " + page.describe());
    draw("the 1-Ups");
    check(rows() == 2, "a 1-Up is one row");
    check(page.select() && page.back() && !page.back(), "B: the list, then out");
    // ==== rounds ==== Y in the list: that round's records; on a board: the same board of the next round, a round without it its first
    check(page.next_round() && page.describe().ends_with("Aletown 1-Up (Round 2) 1/2 | #1 Ann 300"), "the list's round: " + page.describe());
    check(page.select() && page.step_tab(1) && page.next_round() && page.describe().find("Aletown 1-Up (Round 3) 1/2 | Vert |") != std::string::npos, "Y keeps the board: " + page.describe());
    draw("a 1-Up's board");
    check(page.next_round() && page.describe().find("Aletown 1-Up (Round 1) 1/2 | Overall |") != std::string::npos, "and goes round: " + page.describe());
    check(page.next_round() && page.turn(1) && page.describe().find("Library 1-Up (Round 2) 2/2 |") != std::string::npos, "the next 1-Up, same round: " + page.describe());
    check(page.turn(1) && page.next_round() && page.turn(1) && page.describe().find("Library 1-Up (Round 1) 2/2 |") != std::string::npos, "one without that round: its first: " + page.describe());
    check(page.back() && page.next_round() && page.next_round() && page.describe().ends_with("| nothing"), "the list goes through as many as any has: " + page.describe());
    draw("a round one 1-Up does not have");
    check(rows() == 2 && page.select() && page.describe().find("Library 1-Up (Round 1) 2/2 | Overall") != std::string::npos && page.back(), "opened, it is at its first: " + page.describe());

    // another game asks for its own list
    check(page.step_tab(-1) && std::string(page.game()) == "skate-it" && page.describe() == "Skate It | ", "LB wraps to the last game: " + page.describe());
    draw("no answer yet");
    check(page.step_tab(-1) && page.step_tab(-1) && std::string(page.game()) == "skate-2", "Skate 2");
    page.show(game, "");
    check(page.select() && page.step_tab(1) && page.describe().ends_with("Skate 2 Physics | Clocktower 1/21 | Old School | 1 runs at 1 | #1 Ole 70") && page.step_tab(1) && page.describe().find("| Overall |") != std::string::npos,
          "a Skate 2 spot has Overall and Old School on Skate 2 physics: " + page.describe());
    check(page.next_physics() && page.step_tab(-1) && page.describe().find("Skate 3 Easy | Clocktower 1/21 | Flat 5 Popping |") != std::string::npos, "the others on Easy, without Old School: " + page.describe());
    check(page.next_physics() && page.describe().find("Skate 3 Normal | Clocktower 1/21 | Overall |") != std::string::npos && !page.step_tab(1) && page.next_physics() && !page.step_tab(1) && page.next_physics(),
          "Overall only on Normal and Hardcore: " + page.describe());
    check(page.back() && page.step_tab(1) && std::string(page.game()) == "skate-1" && !page.next_physics(), "a game with runs on its own physics only has no X");

    std::cout << (failures ? "records_page FAILED\n" : "records_page ok\n");
    return failures ? 1 : 0;
}
