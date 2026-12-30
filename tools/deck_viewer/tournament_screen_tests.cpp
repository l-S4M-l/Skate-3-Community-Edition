// ==== tournament ==== the bracket screen (tournament_screen.hpp) driven by the pad and the mouse over a bracket of four: what it asks
// the server for, and whom a commentator watches.
#include "tournament_screen.hpp"

#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace skate3;
namespace tn = skate3::online::tournament;
using Screen = viewer::TournamentScreen;
using Action = Screen::Action;
using Kind = Screen::Spot::Kind;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}

// Ann, Bob, Cat and Dan play, Eve comments, Flo watches (user ids 101..106).
static tn::State four() {
    tn::State s;
    const char* names[] = {"Ann", "Bob", "Cat", "Dan", "Eve", "Flo"};
    for (std::uint8_t i = 0; i < 6; ++i) s.people.push_back({i, 101u + i, i < 4 ? tn::Role::Player : i == 4 ? tn::Role::Commentator : tn::Role::Watcher, names[i]});
    s.seeds = {0, 1, 2, 3};
    const auto match = [&](std::uint8_t group, std::uint8_t a = tn::PENDING, std::uint8_t b = tn::PENDING) { s.matches.push_back({group, {a, b}}); };
    match(0, 0, 1);
    match(0, 2, 3);
    match(tn::LOSERS);
    match(1);
    match(tn::LOSERS + 1);
    match(tn::GRAND_FINAL);
    match(tn::GRAND_FINAL);
    return s;
}

int main() {
    assets::AptFontBinding font; // every character 10 units wide at size 20
    font.metrics.line_height = 20.f;
    font.metrics.ascent = 15.f;
    for (int c = 0x20; c < 0x7f; ++c) {
        font.metrics.glyphs[c] = assets::AptGlyph{8.f, 12.f, 0.f, 0.f, 10.f, 0.f, -12.f};
        font.metrics.character_map[static_cast<std::uint16_t>(c)] = c;
    }
    font.atlas = {1u, 64u, 64u};
    std::vector<render::UiVertex> v;
    std::vector<render::UiBatch> b;
    viewer::host::CeListKit kit(v, b, font, 1280.f);
    const viewer::host::PbOverlay::ButtonPicture no_picture = [](std::string_view) { return std::nullopt; };

    std::vector<online::Bytes> sent;
    Screen screen;
    screen.links.send = [&](online::Bytes command) { sent.push_back(std::move(command)); };
    screen.links.places = [] {
        return std::vector<Screen::Place>{{online::challenge::OWN_THE_SPOT, 7, "The Banks", "University"},
                                          {online::challenge::ONE_UP, 8, "Plaza", "Downtown"},
                                          {online::challenge::ONE_UP, 9, "Canal", "University"},
                                          {online::challenge::ONE_UP, 10, "Arches", "University"}};
    };
    screen.links.rounds = [](const tn::Setting& setting) { return setting.challenge_key == 9 ? 3 : 0; };
    const auto draw = [&] {
        v.clear();
        b.clear();
        screen.update(1.0 / 60.0);
        screen.render(kit, no_picture);
    };
    const auto centre = [&](Kind kind, int a) {
        for (const auto& spot : screen.spots())
            if (spot.kind == kind && spot.a == a) return std::array{.5f * (spot.box[0] + spot.box[2]), .5f * (spot.box[1] + spot.box[3])};
        check(false, "a spot of kind " + std::to_string(int(kind)) + " number " + std::to_string(a) + " on the screen");
        return std::array{0.f, 0.f};
    };
    const auto click = [&](std::array<float, 2> at) {
        screen.mouse(at, false, 0.f);
        screen.mouse(at, true, 0.f);
        screen.mouse(at, false, 0.f);
        draw();
    };
    const auto drag = [&](std::array<float, 2> from, std::array<float, 2> to) {
        screen.mouse(from, false, 0.f);
        screen.mouse(from, true, 0.f);
        screen.mouse(std::array{.5f * (from[0] + to[0]), .5f * (from[1] + to[1])}, true, 0.f);
        screen.mouse(to, true, 0.f);
        screen.mouse(to, false, 0.f);
        draw();
    };
    const auto asked = [&](const online::Bytes& what, const std::string& name) {
        check(sent.size() == 1 && sent.front() == what, name + " (" + std::to_string(sent.size()) + " sent)");
        sent.clear();
    };
    const auto set = [&](const tn::State& s, bool host, std::uint64_t me = 101) { screen.set(std::make_shared<const tn::State>(s), 12.0, me, host); };

    // ---- no tournament: nothing opens
    screen.open();
    check(!screen.is_open(), "no tournament: no bracket");

    // ---- the host arranges it
    set(four(), true);
    screen.open();
    draw();
    check(screen.is_open() && !v.empty() && screen.focus() == Screen::Spot{Kind::seat, 0}, "the bracket opens on the first seat");
    screen.input(Action::accept);
    check(screen.held() == std::uint8_t{0}, "A picks Ann up");
    draw();
    screen.input(Action::down);
    draw();
    check(screen.focus() == Screen::Spot{Kind::seat, 1}, "down goes to the seat under it");
    screen.input(Action::accept);
    asked(tn::swap(0, 1), "A puts her down on Bob's seat: they trade");
    check(!screen.held(), "nobody is held then");
    screen.input(Action::accept);
    screen.input(Action::back);
    check(!screen.held() && sent.empty() && screen.is_open(), "B lets a held name go, the bracket stays");
    draw();
    drag(centre(Kind::seat, 1), centre(Kind::seat, 2));
    asked(tn::swap(1, 2), "a name dragged onto a seat");
    drag(centre(Kind::seat, 3), centre(Kind::group, int(tn::Role::Commentator)));
    asked(tn::set_role(104, tn::Role::Commentator), "a player dragged onto the commentators");
    drag(centre(Kind::person, 5), centre(Kind::seat, 0));
    asked(tn::set_role(106, tn::Role::Player), "a watcher dragged onto a seat");
    drag(centre(Kind::seat, 1), {600.f, 640.f});
    check(sent.empty(), "a name dropped on nothing stays where it was");
    click(centre(Kind::seat, 1));
    check(screen.list_rows() == std::vector<std::string>{"Player", "Commentator", "Watcher"}, "a click on a player lists the roles");
    click(centre(Kind::row, 1));
    asked(tn::set_role(102, tn::Role::Commentator), "the role picked");
    click(centre(Kind::button, Screen::shuffle));
    asked(tn::shuffle(), "Shuffle");

    // ---- what a round plays
    click(centre(Kind::round, tn::LOSERS));
    check(screen.list_rows() == std::vector<std::string>{"Game and Place", "Best Of"}, "a round's settings");
    screen.input(Action::accept); // the game
    screen.input(Action::accept); // 1-Up
    check(screen.list_rows() == std::vector<std::string>{"Downtown", "University"}, "the maps with a 1-Up");
    screen.input(Action::down);
    screen.input(Action::accept);
    check(screen.list_rows() == std::vector<std::string>{"Arches", "Canal"}, "its places");
    screen.input(Action::down);
    screen.input(Action::accept);
    asked(tn::round(tn::LOSERS, {online::challenge::ONE_UP, 9, 1}), "the place picked");
    draw();
    click(centre(Kind::button, Screen::every_round));
    screen.input(Action::down);
    screen.input(Action::accept);
    screen.input(Action::down);
    screen.input(Action::accept);
    asked(tn::round(tn::EVERY_GROUP, {online::challenge::ONE_UP, 0, 3}), "every round best of three");

    // ---- a 1-Up's rounds: all of them, or one
    auto one_up = four();
    one_up.settings.fill({online::challenge::ONE_UP, 9, 3, 2});
    one_up.matches[0].setting = tn::Setting{online::challenge::ONE_UP, 9, 3, 1};
    set(one_up, true);
    draw();
    click(centre(Kind::button, Screen::every_round));
    check(screen.list_rows() == std::vector<std::string>{"Game and Place", "Best Of", "1-Up Rounds"}, "a 1-Up's settings have its rounds");
    screen.input(Action::down);
    screen.input(Action::down);
    screen.input(Action::accept);
    check(screen.list_rows() == std::vector<std::string>{"All Rounds", "Round 1 Only", "Round 2 Only", "Round 3 Only"}, "its rounds");
    screen.input(Action::down); // from round 2, the one it has
    screen.input(Action::accept);
    asked(tn::round(tn::EVERY_GROUP, {online::challenge::ONE_UP, 9, 3, 3}), "every round of it at round 3");
    draw();
    click(centre(Kind::round, 0));
    click(centre(Kind::row, 2));
    click(centre(Kind::row, 0));
    asked(tn::round(0, {online::challenge::ONE_UP, 9, 3, 0}), "all of its rounds again");
    draw();
    click(centre(Kind::match, 2));
    screen.input(Action::down);
    screen.input(Action::accept);
    screen.input(Action::accept);
    asked(tn::match(2, tn::Setting{online::challenge::ONE_UP, 9, 3, 2}), "a match's own best of keeps the round");

    // ---- the pad's own edges
    draw();
    screen.pad(0x1000, 0.f, 0.f, .016);
    check(!screen.held(), "a button held as the bracket opened is no press");
    screen.pad(0, 0.f, 0.f, .016);
    screen.pad(0x0010, 0.f, 0.f, .016);
    check(!screen.is_open(), "Start shuts it");

    // ---- a match on
    auto running = four();
    running.phase = tn::Phase::Running;
    running.stage = tn::Stage::Playing;
    running.current = 1;
    running.matches[0].winner = 0;
    running.matches[1].wins = {1, 0};
    running.settings.fill({online::challenge::ONE_UP, 9, 3});
    set(running, true);
    check(screen.headline()[0] == "Cat  1 - 0  Dan", "the score at the top: " + screen.headline()[0]);
    screen.open();
    draw();
    drag(centre(Kind::match, 1), centre(Kind::group, int(tn::Role::Watcher)));
    check(sent.empty(), "no one is moved once it runs");
    click(centre(Kind::match, 1));
    check(screen.list_rows() == std::vector<std::string>{"Game and Place", "Best Of", "1-Up Rounds", "Give it to Cat", "Give it to Dan"}, "the match on can be given to a player");
    click(centre(Kind::row, 4));
    asked(tn::award(1, 1), "given to Dan");
    click(centre(Kind::button, Screen::hold));
    asked(tn::hold(), "Hold");
    click(centre(Kind::button, Screen::reset));
    screen.input(Action::accept);
    check(sent.empty(), "Start Over asks first, on No");
    draw();
    click(centre(Kind::button, Screen::reset));
    screen.input(Action::down);
    screen.input(Action::accept);
    asked(tn::reset(), "Start Over");

    // ---- everyone else only looks
    set(four(), false, 102);
    draw();
    drag(centre(Kind::match, 0), centre(Kind::group, int(tn::Role::Commentator)));
    click(centre(Kind::match, 0));
    click(centre(Kind::person, 5));
    click(centre(Kind::round, 0));
    screen.input(Action::accept);
    check(sent.empty() && screen.list_rows().empty() && !screen.held(), "a guest changes nothing");
    screen.set(nullptr, 0.0, 102, false);
    check(!screen.is_open(), "the tournament gone, the bracket shuts");

    // ---- a commentator
    const std::set<std::uint64_t> all{101, 102, 103, 104};
    check(viewer::commentator_watch(running, all, 0, 0) == 103 && viewer::commentator_watch(running, all, 101, 0) == 103, "the match's own come up");
    check(viewer::commentator_watch(running, all, 103, 1) == 104 && viewer::commentator_watch(running, all, 104, 1) == 103 && viewer::commentator_watch(running, all, 103, -1) == 104,
          "RB and LB go between the two");
    check(viewer::commentator_watch(running, {101, 104}, 103, 0) == 103, "a player gone for a moment stays watched");
    check(viewer::commentator_watch(running, {101, 102}, 0, 0) == 101 && viewer::commentator_watch(four(), all, 101, -1) == 104, "nobody of the match to watch: anyone");
    check(viewer::commentator_watch(running, {}, 0, 1) == 0, "nobody at all");
    check(viewer::commentator_watch(running, all, 103, 0, 104) == 104 && viewer::commentator_watch(running, all, 104, 1, 104) == 103 && viewer::commentator_watch(running, all, 103, 0, 101) == 103,
          "the view goes along as the other's turn begins; a key comes first, and only the match counts");
    // ==== spectator ==== in a lobby
    check(viewer::watch_among({102, 104}, all, 0, 0) == 102 && viewer::watch_among({102, 104}, all, 101, 0) == 102 && viewer::watch_among({102, 104}, all, 102, 1) == 104,
          "a lobby's spectator watches those who play");
    check(viewer::watch_among({102, 104}, {101, 103}, 0, 1) == 0, "and nobody else while they are not there yet");

    if (failures) { std::cout << failures << " failure(s)\n"; return 1; }
    std::cout << "tournament screen: ok\n";
    return 0;
}
