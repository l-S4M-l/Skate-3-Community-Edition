// SPDX-License-Identifier: GPL-3.0-only
// ==== custom challenges ==== challenge_packs.hpp: a pack's challenges.json (what is read, what is left out and why), the folders a game
// reads packs from, ids two packs share, a spot as a locator, and the Smokey's Challenges pack the build makes (its 97 Session Spots).
// Usage: skate3_challenge_packs_tests [assets/mods/smokeys-challenges]   (exit 0 when every check holds; prints "ALL PASSED")
#include "challenge_packs_online.hpp" // (and challenge_packs_party.hpp: a pack's challenge as the host's game)
#include "challenge_maker.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>

namespace cp = skate3::viewer::challenge_packs;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}
bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }
void write(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}
const char* kDoc = R"({"format": 1, "groups": [
  {"title": "Street", "challenges": [
    {"id": "car_park", "title": "Car Park 1-Up", "type": "1up", "world": "DIST_University", "time_limit": 15,
     "start": {"position": [276.369, 49.831, 50.964], "heading": 90}, "wait": {"position": [267.3, 49.35, 57.49], "heading": -90}},
    {"id": "no_wait", "title": "No Wait", "world": "SanVanelona", "start": {"position": [1, 2, 3]}},
    {"id": "Bad Id", "title": "Bad Id", "world": "DIST_University", "start": {"position": [0, 0, 0]}},
    {"id": "car_park", "title": "Twice", "world": "DIST_University", "start": {"position": [0, 0, 0]}},
    {"id": "no_world", "title": "No World", "start": {"position": [0, 0, 0]}},
    {"id": "no_start", "title": "No Start", "world": "DIST_University"},
    {"id": "race", "title": "Race", "type": "race", "world": "DIST_University", "start": {"position": [0, 0, 0]}},
    {"id": "spot", "title": "Spot", "type": "spot_battle", "world": "DIST_DownTown", "time_limit": 9000, "start": {"position": [0, 0, 0]},
     "area": "anywhere"},
    {"id": "boxed", "type": "skate", "world": "DIST_DownTown", "area": [4, 3, 5], "start": {"position": [0, 0, 0]}},
    {"id": "bad_area", "type": "spot_battle", "world": "DIST_DownTown", "area": "huge", "start": {"position": [0, 0, 0]}}
  ]},
  {"challenges": [{"id": "untitled_group", "world": "DIST_University", "start": {"position": [0, 0, 0]}}]}
]})";
} // namespace

int main(int argc, char** argv) {
    _putenv_s("SKATE_IT_DATA", ""); // the packs here are the folders' alone (load adds Skate It's score attacks when the disc is set)
    { // ---- the format ----
        std::vector<std::string> problems;
        const auto list = cp::parse(kDoc, "Pack", problems);
        std::map<std::string, const cp::Challenge*> by;
        for (const auto& c : list) by[c.id] = &c;
        check(list.size() == 5 && by.count("cc_car_park") && by.count("cc_no_wait") && by.count("cc_spot") && by.count("cc_boxed") &&
                  by.count("cc_untitled_group"),
              "the five playable entries are read, their ids prefixed cc_");
        check(problems.size() == 6,
              "six entries are left out, each with a reason (bad id, id twice, no world, no start, not a Party Play type, an area it cannot read)");
        const auto& cpk = *by["cc_car_park"];
        check(cpk.type == 32 && cpk.title == "Car Park 1-Up" && cpk.world == "DIST_University" && cpk.group == "Pack: Street" &&
                  cpk.time_limit && *cpk.time_limit == 15.0 && near(cpk.start.position[0], 276.369f) && near(cpk.start.heading, 90.f) &&
                  near(cpk.wait.heading, -90.f),
              "a 1-Up: type 32, its title, world, group header \"<pack>: <group>\", turn time, start and waiting spots");
        const auto& nw = *by["cc_no_wait"];
        check(nw.type == 32 && !nw.time_limit && near(nw.wait.position[2], 3.f) && nw.wait.position == nw.start.position,
              "no type = a 1-Up; no turn time = the retail one; no waiting spot = the start");
        check(by["cc_spot"]->type == 53 && !by["cc_spot"]->session && by["cc_spot"]->time_limit && *by["cc_spot"]->time_limit == 99.0 * 60.0 + 59.0,
              "spot_battle is a Spot Battle (53, not a session); a turn time is held to 99:59");
        std::vector<std::string> none;
        const auto session = cp::parse(R"({"format": 1, "groups": [{"challenges": [{"id": "s", "type": "session_spot", "world": "DIST_DownTown",
            "time_limit": 30, "start": {"position": [0, 0, 0]}}]}]})", "P", none);
        check(session.size() == 1 && none.empty() && session[0].type == 53 && session[0].session && cp::type_of("session_spot") == 53,
              "session_spot is a Session Spot: type 53 with its session flag (CumulativeScoring in Party Play)");
        check(by["cc_spot"]->area_half == cp::kAnywhere && by["cc_boxed"]->area_half == std::array<float, 3>{4.f, 3.f, 5.f} &&
                  by["cc_car_park"]->area_half == std::array<float, 3>{8.f, 6.f, 8.f},
              "area: \"anywhere\" is wider than any world, [x, y, z] its half sizes, none the 16 x 12 x 16 m box");
        check(by["cc_untitled_group"]->group == "Pack" && by["cc_untitled_group"]->title == "untitled_group",
              "a group without a title is listed under the pack's name; a challenge without a title by its id");
        std::vector<std::string> odd;
        const auto rounds = cp::parse(R"({"format": 1, "groups": [{"challenges": [
            {"id": "three", "world": "DIST_DownTown", "description": "Words.", "picture": "three.jpg",
             "starts": [{"position": [1, 0, 0], "heading": 10}, {"position": [2, 0, 0], "heading": 20}, {"position": [3, 0, 0], "heading": 30}]},
            {"id": "broken", "world": "DIST_DownTown", "start": {"position": [0, 0, 0]}, "starts": [{"position": [1, 0]}]},
            {"id": "battle", "type": "spot_battle", "world": "DIST_DownTown", "start": {"position": [0, 0, 0]}, "starts": "x"}]}]})", "P", odd);
        check(rounds.size() == 2 && odd.size() == 1 && rounds[0].starts.size() == 3 && near(rounds[0].starts[2].position[0], 3.f) &&
                  near(rounds[0].starts[1].heading, 20.f) && near(rounds[0].start.position[0], 1.f) && rounds[0].wait.position == rounds[0].start.position &&
                  rounds[0].description == "Words." && rounds[0].picture == "three.jpg" && rounds[1].starts.empty() && by["cc_car_park"]->starts.empty(),
              "starts: a 1-Up's round starts in order, the first its start; one that is not a list of positions leaves the entry out; only a 1-Up's");
        std::vector<std::string> bad;
        check(cp::parse("{\"format\": 2, \"groups\": []}", "P", bad).empty() && bad.size() == 1 && cp::parse("not json", "P", bad).empty() && bad.size() == 2,
              "another format, or a file that is not JSON, gives nothing and says why");
        check(cp::type_of("one_up") == 32 && cp::type_of("skate") == 4 && cp::type_of("hall_of_meat") == 33 && cp::type_of("own_the_spot") == 53 &&
                  cp::list_of(32) == 3 && cp::list_of(53) == 0 && cp::list_of(4) == 1 && cp::list_of(33) == 2 && cp::list_of(5) == -1,
              "the types and the Party Play lists they go in (Spot Battle 0, S.K.A.T.E. 1, Hall of Meat 2, 1-Up 3)");
    }
    { // ---- a 1-Up's round starts in the game it runs on ----
        namespace pp = ::party_play;
        std::vector<std::string> none;
        auto list = cp::parse(R"({"format": 1, "groups": [{"challenges": [{"id": "r", "world": "DIST_DownTown", "time_limit": 20,
            "starts": [{"position": [1, 0, 0]}, {"position": [2, 0, 0]}, {"position": [3, 0, 0]}], "wait": {"position": [9, 0, 0]}}]}]})", "P", none);
        struct Retail final : pp::sm::ChallengeDataProvider { // a retail record with five rounds of its own
            std::optional<pp::V> field(std::string_view name) const override {
                if (name != "StartLocationRotation" && name != "WaitLocationRotation") return std::nullopt;
                auto v = pp::V::table();
                for (int k = 0; k < 5; ++k) v.items.push_back(pp::V::table().set("Locator", pp::V::string(std::string(name) + std::to_string(k))));
                return v.set("Count", pp::V::number(5));
            }
        };
        const auto game = cp::custom_of(list.at(0));
        const auto self = pp::Host::custom_data(std::make_shared<Retail>(), game);
        const auto second = pp::tweaks::with_round(self, 32, 2); // Better Party Play's Round 2
        skate3::assets::MissionSpatialIndex index;
        pp::Host::place_custom(game, *second, "", index);
        const auto at = [&](const pp::sm::ChallengeDataProvider& data, const char* field, std::size_t k) {
            return index.locations.at(data.field(field)->items.at(k).get("Locator")->s).rows[3][0];
        };
        check(pp::tweaks::round_count(*self) == 3 && self->field("StartLocationRotation")->get("Count")->n == 3 && near(at(*self, "StartLocationRotation", 0), 1.f) &&
                  near(at(*self, "StartLocationRotation", 2), 3.f) && self->field("WaitLocationRotation")->items.size() == 1 &&
                  near(at(*self, "WaitLocationRotation", 0), 9.f) && pp::tweaks::round_count(*second) == 1 && near(at(*second, "StartLocationRotation", 0), 2.f),
              "three starts are three rounds, each at its own spot, with one waiting spot, whatever the retail game has; a chosen round is at its spot");
        cp::Pack pack;
        const auto with = cp::online_rules(pack, list[0]);
        list[0].starts.clear();
        check(with.find("/starts=1.000,0.000,0.000,0.00;2.000") != std::string::npos && cp::online_rules(pack, list[0]).find("/starts") == std::string::npos,
              "the online key holds the round starts; a pack without them keeps the key it had");
    }
    { // ---- a spot as a locator ----
        const auto r = cp::rows_of({{1.f, 2.f, 3.f}, 90.f});
        check(near(r[2][0], 1.f) && near(r[2][2], 0.f) && near(r[0][0], 0.f) && near(r[0][2], -1.f) && near(r[1][1], 1.f) && near(r[3][2], 3.f),
              "heading 90: forward +x, right -z, up +y, at its position");
    }
    { // ---- the folders ----
        const auto root = std::filesystem::temp_directory_path() / "skate3_challenge_packs_test";
        std::filesystem::remove_all(root);
        write(root / "a_first" / "info.json", R"({"id": "first", "name": "First", "version": "1.0.0", "type": "challenges"})");
        write(root / "a_first" / "mod" / "challenges.json", R"({"format": 1, "groups": [{"title": "G", "challenges": [
            {"id": "shared", "world": "DIST_University", "start": {"position": [0, 0, 0]}},
            {"id": "mine", "world": "DIST_University", "start": {"position": [0, 0, 0]}}]}]})");
        write(root / "b_second" / "info.json", R"({"id": "second", "name": "Second", "type": "challenges"})");
        write(root / "b_second" / "mod" / "challenges.json", R"({"format": 1, "groups": [{"title": "G", "challenges": [
            {"id": "shared", "world": "DIST_University", "start": {"position": [0, 0, 0]}}]}]})");
        write(root / "e_pictures" / "info.json", R"({"id": "pictures", "type": "challenges"})");
        write(root / "e_pictures" / "mod" / "in.jpg", "x");
        write(root / "e_pictures" / "out.jpg", "x");
        write(root / "e_pictures" / "mod" / "challenges.json", R"({"format": 1, "groups": [{"challenges": [
            {"id": "in", "world": "DIST_University", "picture": "in.jpg", "start": {"position": [0, 0, 0]}},
            {"id": "out", "world": "DIST_University", "picture": "../out.jpg", "start": {"position": [0, 0, 0]}}]}],
            "worlds": [{"world": "DIST_Test", "helper": "H", "description": "D", "picture": "gone.jpg"}, {"helper": "no world"}]})");
        write(root / "c_weather" / "info.json", R"({"id": "weather", "type": "weather"})");
        write(root / "d_empty" / "info.json", R"({"id": "empty", "type": "challenges"})");
        const auto packs = cp::load({root}, false);
        check(packs.size() == 4 && packs[3].challenges.size() == 2 && std::filesystem::equivalent(packs[3].challenges[0].picture, root / "e_pictures" / "mod" / "in.jpg") &&
                  packs[3].challenges[1].picture.empty() && packs[3].worlds.size() == 1 && packs[3].worlds[0].world == "DIST_Test" &&
                  packs[3].worlds[0].helper == "H" && packs[3].worlds[0].description == "D" && packs[3].worlds[0].picture.empty() && packs[3].problems.size() == 2,
              "pictures: a file of the pack's mod folder; one outside it, or not there, is dropped and says so; a world's own text");
        check(packs.size() == 4 && packs[0].name == "First" && packs[0].challenges.size() == 2 && packs[1].name == "Second" &&
                  packs[1].challenges.empty() && packs[1].problems.size() == 1 && packs[2].challenges.empty() && packs[2].problems.size() == 1,
              "every challenges pack of the folder, by name: an id an earlier pack has is left out; a pack without challenges.json says so; "
              "other kinds of pack are not read");
        const auto exe = std::filesystem::path("C:/game");
        const auto r = cp::roots({}, exe);
        check(r.size() == 2 && r[0] == exe / "challenges" && r[1] == std::filesystem::path("local") / "challenges" &&
                  cp::roots({root}, exe) == std::vector<std::filesystem::path>{root},
              "the folders: --challenges-dir's, else challenges beside the exe and local\\challenges");
        std::filesystem::remove_all(root);
    }
    { // ---- the Challenge Maker's own pack (challenge_maker.hpp): save, read back, edit, delete ----
        namespace mk = skate3::viewer::challenge_maker;
        const auto root = std::filesystem::temp_directory_path() / "skate3_challenge_maker_test";
        std::filesystem::remove_all(root);
        const auto dir = mk::folder({root});
        std::string why;
        skate3::modding::ModChallenge one;
        check(mk::save(dir, one, why).empty() && !why.empty() && mk::list(dir).empty(), "no name or start: not saved, and why");
        one.title = "Rail Spot!";
        one.world = "DIST_University";
        one.start = std::array<float, 4>{1.f, 2.f, 3.f, 45.f};
        one.time_limit = 30.0;
        const auto id1 = mk::save(dir, one, why);
        auto many = one;
        many.title = "Rail Spot";
        many.type = "manual_spot";
        many.spot = std::array<float, 4>{5.f, 2.f, 3.f, 0.f};
        many.area_half = {16.f, 8.f, 16.f};
        const auto id2 = mk::save(dir, many, why);
        auto revert = one;
        revert.title = "Gap";
        revert.type = "spot_battle";
        revert.anywhere = true;
        mk::save(dir, revert, why);
        auto all = mk::list(dir);
        check(id1 == "my_rail_spot" && id2 == "my_rail_spot_2" && all.size() == 3 && all[0].type == "1up" && all[0].start && near((*all[0].start)[3], 45.f) &&
                  all[0].time_limit == 30.0 && all[1].type == "manual_spot" && all[1].spot && near((*all[1].spot)[0], 5.f) &&
                  all[1].area_half == std::array<float, 3>{16.f, 8.f, 16.f} && all[2].type == "spot_battle" && all[2].anywhere,
              "saved challenges read back: ids from their names (unique), type, start, spot, size, turn time");
        const auto packs = cp::load({root}, false);
        check(packs.size() == 1 && packs[0].name == "My Challenges" && packs[0].challenges.size() == 3 && packs[0].challenges[1].type == 53 &&
                  packs[0].challenges[1].manual && !packs[0].challenges[1].session && packs[0].challenges[0].type == 32 && cp::type_of("manual_spot") == 53,
              "the maker's folder is a challenges pack every game reads (manual_spot: a Spot Battle whose manuals keep the line)");
        all[0].title = "Renamed";
        check(mk::save(dir, all[0], why) == id1 && mk::list(dir).size() == 3 && mk::list(dir)[0].title == "Renamed", "an edited one keeps its id and place");
        check(mk::remove(dir, id2) && mk::list(dir).size() == 2 && !mk::remove(dir, id2), "delete removes only that one");
        auto seats = one;
        seats.id.clear();
        seats.title = "Seats";
        seats.type = "skate";
        seats.waits = {std::array<float, 4>{10.f, 0.f, 0.f, 0.f}, std::nullopt, std::array<float, 4>{12.f, 0.f, 0.f, 90.f}, std::nullopt};
        const auto id3 = mk::save(dir, seats, why);
        const auto with_seats = cp::load({root}, false);
        const cp::Challenge* read3 = nullptr;
        for (const auto& c : with_seats[0].challenges) if (c.id == "cc_" + id3) read3 = &c;
        const auto back = mk::list(dir).back();
        check(read3 && read3->type == 4 && read3->waits.size() == 2 && near(read3->wait.position[0], 10.f) && near(read3->waits[1].heading, 90.f) &&
                  back.type == "skate" && back.waits[0] && back.waits[1] && near((*back.waits[1])[0], 12.f) && !back.waits[2] &&
                  with_seats[0].challenges[0].waits.empty(),
              "waiting spots by seat: the placed ones in order as \"waits\" (\"wait\" = the first); one or none writes no \"waits\"");
        std::string pack_why;
        const auto sce = mk::pack_sce(dir, "Rail Spots!", pack_why);
        std::ifstream in(sce, std::ios::binary);
        const std::string zip((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        check(sce.filename() == "Rail Spots!.sce" && zip.starts_with("PK\x03\x04") && zip.find("thumb.png") != std::string::npos &&
                  zip.find("\x89PNG") != std::string::npos && zip.find("mod/challenges.json") != std::string::npos &&
                  zip.find("rail_spots_seats") != std::string::npos && zip.find("\"my_") == std::string::npos && zip.find("PK\x05\x06") != std::string::npos,
              "Pack as .sce: a ZIP of info.json, thumb.png and mod/challenges.json beside the packs' folder, ids named after the pack");
        std::filesystem::remove(sce);
        const auto two = mk::pack_sce(dir, "Two", pack_why, {id1, id3});
        std::ifstream two_in(two, std::ios::binary);
        const std::string two_zip((std::istreambuf_iterator<char>(two_in)), std::istreambuf_iterator<char>());
        two_in.close();
        check(two_zip.find("\"two_rail_spot\"") != std::string::npos && two_zip.find("\"two_seats\"") != std::string::npos &&
                  two_zip.find("two_rail_spot_2") == std::string::npos && two_zip.find("two_gap") == std::string::npos,
              "Pack as .sce with ids: only the chosen ones");
        std::filesystem::remove(two);
        { // a pack with what the editor does not show: round starts, a description, a picture, a world's text
            const auto rich = root / "rich" / mk::kFolder;
            write(rich / "info.json", R"({"id": "my-challenges", "name": "My Challenges", "type": "challenges"})");
            write(rich / "mod" / "art" / "one.jpg", "JPEGDATA");
            write(rich / "mod" / "challenges.json", R"({"format": 1, "groups": [{"challenges": [
                {"id": "my_three", "title": "Three", "world": "DIST_University", "description": "Words.", "picture": "art/one.jpg",
                 "start": {"position": [1, 0, 0]}, "starts": [{"position": [1, 0, 0]}, {"position": [2, 0, 0], "heading": 20}, {"position": [3, 0, 0]}]},
                {"id": "my_plain", "title": "Plain", "world": "DIST_University", "start": {"position": [0, 0, 0]}}]}],
                "worlds": [{"world": "DIST_University", "helper": "H", "picture": "art/one.jpg"}]})");
            auto kept = mk::list(rich);
            kept[0].title = "Three!";
            kept[0].start = std::array<float, 4>{7.f, 0.f, 0.f, 0.f};
            const bool saved = mk::save(rich, kept[0], why) == "my_three" && mk::remove(rich, "my_plain");
            const auto after = cp::load({root / "rich"}, false).at(0);
            const auto& t = after.challenges.at(0);
            check(saved && after.challenges.size() == 1 && t.title == "Three!" && t.starts.size() == 3 && near(t.start.position[0], 7.f) &&
                      near(t.starts[0].position[0], 7.f) && near(t.starts[1].position[0], 2.f) && near(t.starts[1].heading, 20.f) && t.description == "Words." &&
                      std::filesystem::exists(t.picture) && after.worlds.size() == 1 && after.worlds[0].helper == "H" && !after.worlds[0].picture.empty() && after.problems.empty(),
                  "a save keeps round starts (the first follows the placed start), description, picture and the worlds' text");
            const auto rich_sce = mk::pack_sce(rich, "Rich", pack_why);
            std::ifstream rich_in(rich_sce, std::ios::binary);
            const std::string rich_zip((std::istreambuf_iterator<char>(rich_in)), std::istreambuf_iterator<char>());
            rich_in.close();
            check(rich_zip.find("mod/art/one.jpgJPEGDATA") != std::string::npos && rich_zip.find("\"starts\"") != std::string::npos && rich_zip.find("\"worlds\"") != std::string::npos,
                  "Pack as .sce takes them along, the picture's file too");
            std::filesystem::remove(rich_sce);
        }
        check(mk::pack_sce(dir, "X", pack_why, {"my_nothing"}).empty() && !pack_why.empty(), "none of the ids saved: no .sce, and why");
        check(mk::pack_sce(mk::folder({root / "none"}), "X", pack_why).empty() && !pack_why.empty(), "nothing saved: no .sce, and why");
        std::filesystem::remove_all(root);
    }
    if (argc > 1) { // ---- the Smokey's Challenges pack ----
        std::string problem;
        const auto pack = cp::read(argv[1], problem);
        std::size_t s2 = 0, gone = 0;
        if (pack)
            for (const auto& c : pack->challenges) {
                if (c.world == "SanVanelona" || (c.world.starts_with("DLC_") && c.world != "DLC_DW_MegaCompund")) ++s2;
                if (c.group.find("Round Loader") != std::string::npos || c.group.find("Skate It") != std::string::npos ||
                    c.group.find("Official") != std::string::npos || c.title.ends_with("1-Up"))
                    ++gone;
            }
        check(pack && problem.empty() && pack->name == "Smokey's Challenges" && pack->challenges.size() == 97 && pack->problems.empty() &&
                  std::all_of(pack->challenges.begin(), pack->challenges.end(),
                              [](const cp::Challenge& c) { return c.type == 53 && c.session && c.time_limit && c.area_half == cp::kAnywhere; }),
              "Smokey's Challenges: 97 Session Spots, each with its turn time, scored anywhere, nothing left out");
        check(s2 == 53 && gone == 0, "53 of them in Skate 2's worlds (San Vanelona and its DLC packs); no Round Loader round, no Skate It map, no "
                                     "Skate 2 Official spot, no \"1-Up\" title");
    }
    std::printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
    return failures ? 1 : 0;
}
